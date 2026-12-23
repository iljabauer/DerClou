#include <genesis.h>
#include "audio.h"
#include "effects.h"
#include "ending.h"
#include "panel.h"
#include "streets.h"
#include "voice.h"
#include "ending_data.h"

enum { STARFORD = 66, ART = TILE_USER_INDEX, SPEECH = ART + 720, HUD = SPEECH };

_Static_assert((SPEECH + sizeof(speech_tiles) / 32 + FONT_LEN) * 32 <= 0xc000, "VRAM full");
_Static_assert((HUD + 40 * 10 + FONT_LEN) * 32 <= 0xc000, "VRAM full");
_Static_assert(sizeof(coming_tiles) <= 720 * 32 && sizeof(credit_tiles) <= 720 * 32, "Art overlaps panel");
_Static_assert(sizeof(coming_map) == 40 * 18 * 2 && sizeof(the_end_tiles) == 14 * 3 * 32, "Unexpected picture size");
_Static_assert(sizeof(speech_map) == 5 * 400 * 2 && sizeof(speech_seconds) == 5 * 2, "Expected five pages");

static u16 held;

static u16 tick(void)
{
    u16 buttons = nextFrame();
    u16 pressed = buttons & ~held;
    held = buttons;
    return pressed;
}

static void blank(void)
{
    streetStop();
    VDP_setEnable(FALSE);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
}

// Count fades inside the cue time. Queue only the current step, so even a
// first-frame skip can't leave a pending fade on the next scene or title.
static u16 show(u16 seconds, bool fadeIn, bool fadeOut)
{
    u16 colors[64], step[64];
    const u16 frames = seconds * (IS_PAL_SYSTEM ? 50 : 60);
    PAL_getColors(0, colors, 64);
    for (u16 i = 0; i < frames; ++i)
    {
        u16 level = 8;
        if (fadeIn && i < 8) level = i + 1;
        if (fadeOut && frames - i <= 8) level = frames - i - 1;
        if (level < 8 || (fadeIn && i == 7))
        {
            for (u16 j = 0; j < 64; ++j)
            {
                u16 c = colors[j];
                step[j] = ((((c & 0xe0e) * level) >> 3) & 0xe0e) |
                          ((((c & 0x0e0) * level) >> 3) & 0x0e0);
            }
            PAL_setColors(0, step, 64, DMA_QUEUE);
        }
        u16 pressed = tick() & (BUTTON_A | BUTTON_B | BUTTON_START);
        if (!i && fadeIn) VDP_setEnable(TRUE);
        if (pressed)
        {
            // Only page one can advance without a palette reload.
            if (!fadeOut && level < 8) PAL_setColors(0, colors, 64, CPU);
            return pressed;
        }
    }
    return 0;
}

static bool epilogue(int withSabien)
{
    streetDraw(STARFORD);
    VDP_loadTileData((const u32 *)speech_tiles, SPEECH, sizeof(speech_tiles) / 32, DMA);
    for (u16 page = 0; page < 3; ++page)
    {
        u16 cue = page == 2 ? 4 : page + (withSabien ? 2 : 0);
        if (page == 2)
        {
            blank();
            PAL_setPalette(PAL0, coming_palette, CPU);
            PAL_setPalette(PAL2, coming_palette + 16, CPU);
            VDP_loadTileData((const u32 *)coming_tiles, ART, sizeof(coming_tiles) / 32, DMA);
            VDP_setTileMapDataRectEx(BG_B, coming_map, ART, 0, 0, 40, 18, 40, CPU);
        }
        if (page != 1)
        {
            PAL_setPalette(PAL1, narrator_palette, CPU);
            PAL_setPalette(PAL3, speech_palette, CPU);
        }
        VDP_setTileMapDataRectEx(BG_A, speech_map + cue * 400, SPEECH, 0, 18,
                                 40, 10, 40, page == 1 ? DMA_QUEUE : CPU);
        if (page == 0) voicePlay(withSabien ? "ST_27_OLD_0" : "ST_28_OLD_0");
        if (page == 2) voicePlay("ST_29_OLD_0");
        u16 pressed = show(speech_seconds[cue], page != 1, page != 0);
        // The first two panels share a recording. An early skip loses sync.
        if (page || pressed) voiceStop();
        if (pressed & BUTTON_B) return FALSE;
        if (pressed & BUTTON_START) break;
    }
    return TRUE;
}

static bool roll(void)
{
    blank();
    panelStill(ROLL_HINT, HUD);
    VDP_loadTileData((const u32 *)credit_tiles, ART, sizeof(credit_tiles) / 32, DMA);
    VDP_setEnable(TRUE);

    // Stream two rows into the invisible part of the 64x32 plane. Scroll
    // another screen of empty lines after the final name to drain the ring.
    const u16 *row = credit_rows, *end = row + sizeof(credit_rows) / sizeof(*row);
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    u16 phase = 0, scroll = 0, empty = 14;
    while (empty)
    {
        u16 y = (28 + (scroll >> 3)) & 31;
        VDP_clearTileMapRect(BG_B, 0, y, 40, 2);
        if (row < end)
        {
            u16 width = *row++;
            if (width) VDP_setTileMapDataRectEx(BG_B, row, ART, (40 - width) / 2, y,
                                                width, 2, width, CPU);
            row += 2 * width;
        }
        else --empty;
        u16 target = scroll + 16;
        while (scroll < target)
        {
            phase += held & BUTTON_A ? 100 : 20;
            while (phase >= hz && scroll < target) { phase -= hz; ++scroll; }
            VDP_setVerticalScrollVSync(BG_B, scroll & 255);
            if (tick() & (BUTTON_B | BUTTON_START)) return FALSE;
        }
    }
    return TRUE;
}

static void endCard(void)
{
    blank();
    PAL_setPalette(PAL0, the_end_palette, CPU);
    VDP_loadTileData((const u32 *)the_end_tiles, ART, 14 * 3, DMA);
    VDP_fillTileMapRectInc(BG_B, ART, 13, 8, 14, 3);
    panelStill(END_CARD, HUD);
    show(7, TRUE, TRUE);
}

void playEnding(int withSabien)
{
    held = padRead();
    blank();
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_clearSprites();
    VDP_updateSprites(1, DMA);
    effectsStop();
    audioPlay(MUSIC_END);
    if (epilogue(withSabien) && roll()) endCard();
    blank();
}
