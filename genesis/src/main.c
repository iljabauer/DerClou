#include "investigate.h"
#include "narrative.h"
#include "london.h"
#include <genesis.h>
#include "art.h"
#include "audio.h"
#include "career.h"
#include "intro.h"
#include "ending.h"
#include "organize.h"
#include "panel.h"
#include "streets.h"
#include "starford.h"
#include "travel.h"
#include "title.h"

typedef enum { NONE, BRIGGS, MATT, OLD_MATT } Speaker;
typedef enum { TITLE_SCREEN, BAHNHOF, FAT_MANS } Location;
typedef struct
{
    const u16 *tiles;
    const u8 *map;
    u16 count;
    Speaker speaker;
} Page;

#include "dialogue.h"

enum
{
    BACKDROP = TILE_USER_INDEX,
    PORTRAIT = BACKDROP + 40 * 18,
    MATT_TILE = PORTRAIT + 8 * 9,
    PANEL_TILE = MATT_TILE + 8 * 9,
    PAGE_COUNT = sizeof(pages) / sizeof(pages[0]),
    NEW_GAME = 0, WATCH_INTRO, REPLAY_INTRO = PAGE_COUNT, KIOSK_JOB
};

static TitleUnlock unlock;
_Static_assert(UNLOCKED_MENU == WATCH_INTRO + 1 && ARRIVAL == 2 * UNLOCKED_MENU, "Title layout");

// SGDK's default 64x32 planes leave the first 0xC000 bytes for patterns.
_Static_assert((PANEL_TILE + 2 * PANEL_TILES + FONT_LEN) * 32 <= 0xC000, "VRAM full");
_Static_assert((PORTRAIT + 2 * MENU_TILES + FONT_LEN) * 32 <= 0xC000, "Menu VRAM full");
_Static_assert(sizeof(station_tiles) <= 720 * 32 && sizeof(scene_tiles) <= 720 * 32, "Scene too large");

static Location location(u16 page)
{
    return page < ARRIVAL ? TITLE_SCREEN : page < PUB ? BAHNHOF : FAT_MANS;
}

static void initScene(Location scene)
{
    VDP_setEnable(FALSE);
    PAL_setPalette(PAL3, ui_palette, CPU);
    if (scene == TITLE_SCREEN)
    {
        PAL_setPalette(PAL0, title_palette, CPU);
        VDP_loadTileData((const u32 *)title_tiles, BACKDROP, 40 * 18, DMA);
        VDP_fillTileMapRectInc(BG_B, BACKDROP, 0, 0, 40, 18);
        return;
    }
    bool station = scene == BAHNHOF;
    PAL_setColors(0, station ? station_palette : scene_palette, 32, CPU);
    VDP_loadTileData((const u32 *)(station ? station_tiles : scene_tiles), BACKDROP,
                     (station ? sizeof(station_tiles) : sizeof(scene_tiles)) / 32, DMA);
    VDP_loadTileData((const u32 *)(station ? old_matt_tiles : briggs_tiles), PORTRAIT, 8 * 9, DMA);
    VDP_loadTileData((const u32 *)matt_tiles, MATT_TILE, 8 * 9, DMA);
    VDP_setTileMapDataRectEx(BG_B, station ? station_map : scene_map, BACKDROP, 0, 0, 40, 18, 40, CPU);
}

static void animateStation(void)
{
    static const u8 sequence[] = {0, 1, 2, 3, 2, 1};
    static u16 phase, elapsed;
    elapsed += 3;
    u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    if (elapsed < hz) return;
    elapsed -= hz;
    const u16 *frame = station_map + 720 + sequence[phase] * 13 * 5;
    VDP_setTileMapDataRectEx(BG_B, frame, BACKDROP, 12, 9, 13, 5, 13, DMA_QUEUE);
    phase = (phase + 1) % sizeof(sequence);
}

static void drawPage(const Page *page, u16 bank, u16 rows, bool immediate)
{
    static u16 map[40 * 10];
    for (u16 i = 0; i < page->count; i += 96)
    {
        u16 count = min(96, page->count - i);
        u16 *out = panelBatch.words;
        for (u16 j = 0; j < count; ++j)
        {
            const u16 *pairs = panel_patterns + page->tiles[i + j] * 4;
            for (u16 k = 0; k < 4; ++k)
            {
                const u16 *src = panel_pairs + pairs[k] * 4;
                for (u16 n = 0; n < 4; ++n) *out++ = *src++;
            }
        }
        VDP_loadTileData(panelBatch.lines, bank + i, count, immediate ? DMA : DMA_QUEUE);
        if (!immediate)
        {
            SYS_doVBlankProcess();
            audioTick();
        }
    }
    // See convert_dialogue.pack_map. The first use of each local pattern
    // is implicit; runs of new and repeated cells need just one byte each.
    const u8 *src = page->map;
    const u16 base = TILE_ATTR_FULL(PAL3, 0, 0, 0, bank);
    u16 next = base;
    for (u16 i = 0; i < 40 * rows; )
    {
        u16 tag = *src++;
        if (tag < 128) map[i++] = base + tag;
        else if (tag == 255) map[i++] = base + 128 + *src++;
        else if (tag < 192)
            for (u16 n = tag-127; n; --n) map[i++] = next++;
        else
        {
            u16 last = map[i-1];
            for (u16 n = tag-191; n; --n) map[i++] = last;
        }
    }

    if (page->speaker != NONE)
    {
        bool matt = page->speaker == MATT;
        u16 tile = matt ? MATT_TILE : PORTRAIT;
        const u16 *palette = page->speaker == OLD_MATT ? old_matt_palette : briggs_palette;
        PAL_setPalette(PAL2, matt ? matt_palette : palette, DMA_QUEUE);
        for (u16 y = 0; y < 9; ++y)
            for (u16 x = 1; x <= 8; ++x)
                map[y * 40 + x] = TILE_ATTR_FULL(PAL2, 0, 0, 0, tile++);
    }
    VDP_setTileMapDataRect(BG_A, map, 0, 28 - rows, 40, rows, 40, immediate ? CPU : DMA_QUEUE);
}

void panelStill(u16 index, u16 firstTile)
{
    PAL_setPalette(PAL3, ui_palette, CPU);
    drawPage(&stills[index], firstTile, index == END_CARD ? 10 : 2, TRUE);
}

static void showPage(u16 index)
{
    if (index < ARRIVAL && unlockEnabled(&unlock)) index += UNLOCKED_MENU;
    const Page *page = &pages[index];
    // Stream into the hidden bank, then swap the map and portrait together.
    static bool second;
    u16 bank = page->speaker == NONE ? PORTRAIT + second * MENU_TILES : PANEL_TILE + second * PANEL_TILES;
    drawPage(page, bank, 10, FALSE);
    SYS_doVBlankProcess();
    audioTick();
    second = !second;
}

static u16 navigate(u16 page, u16 pressed)
{
    bool confirm = pressed & (BUTTON_A | BUTTON_START);
    bool move = pressed & (BUTTON_UP | BUTTON_DOWN);
    if (page < ARRIVAL)
    {
        if (pressed & BUTTON_UP) return page ? page - 1 : WATCH_INTRO;
        if (pressed & BUTTON_DOWN) return page == WATCH_INTRO ? NEW_GAME : page + 1;
        if (confirm) return page == NEW_GAME ? ARRIVAL : REPLAY_INTRO;
        return page;
    }
    bool choosing = page == CHOICE || page == CHOICE + 1;
    if (pressed & BUTTON_B)
    {
        if (page == ARRIVAL) return NEW_GAME;
        if (page == PUB) return STATION;
        if (page == STATION + 1) return STATION - 1;
        if (page == ACCEPT) return CHOICE;
        if (page == DECLINE) return CHOICE + 1;
        if (choosing) return CHOICE - 1;
        return page ? page - 1 : 0;
    }
    if (page == STATION || page == STATION + 1)
    {
        if (move) return page == STATION ? STATION + 1 : STATION;
        if (confirm) return page == STATION ? PUB : NEW_GAME;
        return page;
    }
    if (choosing && move)
        return page == CHOICE ? CHOICE + 1 : CHOICE;
    if (confirm)
    {
        if (choosing) return page == CHOICE ? ACCEPT : DECLINE;
        if (page + 1 == DECLINE) return KIOSK_JOB;
        if (page + 1 == PAGE_COUNT) return NEW_GAME;
        return page + 1;
    }
    return page;
}

static void extras(void)
{
    u16 held = padRead(), cursor = 0;
    while (TRUE)
    {
        panelClear();
        label(1, 0, "DER CLOU! / EXTRAS", GOLD);
        label(3, 2, "Starford: Funk" UE "bung", cursor == 0 ? GOLD : PAPER);
        label(3, 3, "Abspann ansehen (Spoiler)", cursor == 1 ? GOLD : PAPER);
        label(3, 4, "Starford: Musterplan (Spoiler)", cursor == 2 ? GOLD : PAPER);
        label(1, 2 + cursor, ">", GOLD);
        panelMenu(MENU_NORMAL, "A W" AE "hlen  B Titel");
        u16 pressed;
        do
        {
            u16 buttons = nextFrame();
            VDP_setEnable(TRUE);
            pressed = buttons & ~held;
            held = buttons;
        } while (!pressed);
        if (pressed & BUTTON_B) return;
        if (pressed & BUTTON_UP) cursor = (cursor + 2) % 3;
        if (pressed & BUTTON_DOWN) cursor = (cursor + 1) % 3;
        if (pressed & (BUTTON_A | BUTTON_START))
        {
            if (cursor == 2) careerDemo();
            else if (cursor) playEnding(FALSE);
            else
            {
                audioPlay(MUSIC_FINAL);
                starfordPractice();
            }
            audioPlay(MUSIC_TITLE);
            return;
        }
    }
}

int main(bool hardReset)
{
    static GameState game;
    static Opening opening;
    u16 page = NEW_GAME;
    playIntro();
    initScene(TITLE_SCREEN);
    showPage(page);
    VDP_setEnable(TRUE);
    u16 held = padRead();
    while (TRUE)
    {
        u16 buttons = nextFrame();
        u16 pressed = buttons & ~held;
        bool unlocked = unlockEnabled(&unlock);
        if (page < ARRIVAL && ((pressed & BUTTON_C) ||
            (unlocked && (pressed & (BUTTON_LEFT | BUTTON_RIGHT)))))
        {
            VDP_setEnable(FALSE);
            if (unlocked && (pressed & BUTTON_LEFT))
            {
                investigate(0);
                audioPlay(MUSIC_TITLE);
            }
            else if (unlocked && (pressed & BUTTON_RIGHT))
            {
                hudInit(PORTRAIT, 10);
                extras();
            }
            else
            {
                hudInit(PORTRAIT, 10);
                VDP_setEnable(TRUE);
                unlockBegin(&unlock, pressed, buttons);
                if (careerPassword(&unlock))
                {
                    audioPlay(MUSIC_TITLE);
                    page = NEW_GAME;
                }
                else if (!unlocked && unlockEnabled(&unlock)) page = NEW_GAME;
            }
            initScene(TITLE_SCREEN);
            showPage(page);
            VDP_setEnable(TRUE);
            held = padRead();
            continue;
        }
        u16 next = navigate(page, pressed);
        held = buttons;
        if (next != page)
        {
            if (next == REPLAY_INTRO)
            {
                playIntro();
                next = NEW_GAME;
                initScene(TITLE_SCREEN);
            }
            else
            {
                if ((page < ARRIVAL && next >= ARRIVAL) || (page == PUB && next == STATION))
                    gameNew(&game);
                if (page == STATION && next == PUB)
                {
                    game.opening = &opening;
                    if (!travel(&game)) next = STATION;
                    streetStop();
                }
                if (page + 1 == PAGE_COUNT && next == NEW_GAME)
                    careerDecline(&game);
                if (next == KIOSK_JOB)
                {
                    // Finish tcDoneMeetBriggs before committing the job.
                    // B returns to Briggs's last page with the trip intact.
                    travelScene(LONDON_PUB);
                    if (narrativeRead("AFTER_MEETING_BRIGGS") < 0) next = page;
                    streetStop();
                }
                if (next == KIOSK_JOB)
                {
                    // Enter the room before planning. The two interrupts
                    // are included in the opening journey's time allowance.
                    travelScene(LONDON_ROOM);
                    if (gameAccept(&game) && narrativePlay(31457280UL, 0, 0, 0) &&
                        narrativePlay(46399488UL, 0, 0, 0) && organize(&game))
                    {
                        streetStop();
                        careerStart(&game);
                    }
                    streetStop();
                    next = NEW_GAME;
                }
                Location scene = location(next);
                if (scene != location(page) || next == page)
                {
                    initScene(scene);
                    audioPlay(scene == BAHNHOF ? MUSIC_STATION : scene == FAT_MANS ? MUSIC_PUB : MUSIC_TITLE);
                }
                audioClick(pressed & BUTTON_B, pressed & (BUTTON_UP | BUTTON_DOWN));
            }
            showPage(next);
            page = next;
            // A title reload can finish midway through the active lines.
            // Reveal the whole menu on the next vertical interrupt.
            if (next == NEW_GAME && !VDP_isEnable()) VDP_waitVInt();
            VDP_setEnable(TRUE);
            held = padRead();
        }
        if (location(page) == BAHNHOF) animateStation();
    }
}
