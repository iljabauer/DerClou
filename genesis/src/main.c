#include <genesis.h>
#include "art.h"
#include "audio.h"

typedef enum { NONE, BRIGGS, MATT } Speaker;
typedef struct
{
    const u16 *tiles;
    const u16 *map;
    u16 count;
    Speaker speaker;
} Page;

#include "dialogue.h"

enum
{
    PUB_TILE = TILE_USER_INDEX,
    BRIGGS_TILE = PUB_TILE + 40 * 18,
    MATT_TILE = BRIGGS_TILE + 8 * 9,
    PANEL_TILE = MATT_TILE + 8 * 9,
    PAGE_COUNT = sizeof(pages) / sizeof(pages[0])
};

// SGDK's default 64x32 planes leave the first 0xC000 bytes for patterns.
_Static_assert((PANEL_TILE + 2 * PANEL_TILES + FONT_LEN) * 32 <= 0xC000, "VRAM full");

static void initPub(void)
{
    VDP_setEnable(FALSE);
    PAL_setColors(0, scene_palette, 32, CPU);
    PAL_setPalette(PAL3, ui_palette, CPU);
    VDP_loadTileData((const u32 *)scene_tiles, PUB_TILE, 40 * 18, DMA);
    VDP_loadTileData((const u32 *)briggs_tiles, BRIGGS_TILE, 8 * 9, DMA);
    VDP_loadTileData((const u32 *)matt_tiles, MATT_TILE, 8 * 9, DMA);
    VDP_setTileMapDataRectEx(BG_B, scene_map, PUB_TILE, 0, 0, 40, 18, 40, CPU);
}

static void showPage(const Page *page)
{
    // Stream into the hidden bank, then swap the map and portrait together.
    static u16 bank = PANEL_TILE;
    static u16 map[40 * 10];
    for (u16 i = 0; i < page->count; i += 96)
    {
        u16 count = min(96, page->count - i);
        VDP_loadTileData((const u32 *)(page->tiles + i * 16), bank + i, count, DMA_QUEUE);
        SYS_doVBlankProcess();
        audioTick();
    }
    for (u16 i = 0; i < 40 * 10; ++i)
        map[i] = TILE_ATTR_FULL(PAL3, 0, 0, 0, bank + page->map[i]);

    if (page->speaker != NONE)
    {
        bool matt = page->speaker == MATT;
        u16 tile = matt ? MATT_TILE : BRIGGS_TILE;
        PAL_setPalette(PAL2, matt ? matt_palette : briggs_palette, DMA_QUEUE);
        for (u16 y = 0; y < 9; ++y)
            for (u16 x = 1; x <= 8; ++x)
                map[y * 40 + x] = TILE_ATTR_FULL(PAL2, 0, 0, 0, tile++);
    }
    VDP_setTileMapDataRect(BG_A, map, 0, 18, 40, 10, 40, DMA_QUEUE);
    SYS_doVBlankProcess();
    audioTick();
    bank = (bank == PANEL_TILE) ? PANEL_TILE + PANEL_TILES : PANEL_TILE;
}

static u16 navigate(u16 page, u16 pressed)
{
    bool choosing = page == CHOICE || page == CHOICE + 1;
    if (pressed & BUTTON_B)
    {
        if (page == ACCEPT) return CHOICE;
        if (page == DECLINE) return CHOICE + 1;
        if (choosing) return CHOICE - 1;
        return page ? page - 1 : 0;
    }
    if (choosing && (pressed & (BUTTON_UP | BUTTON_DOWN)))
        return page == CHOICE ? CHOICE + 1 : CHOICE;
    if (pressed & (BUTTON_A | BUTTON_START))
    {
        if (choosing) return page == CHOICE ? ACCEPT : DECLINE;
        if (page + 1 == DECLINE || page + 1 == PAGE_COUNT) return 0;
        return page + 1;
    }
    return page;
}

int main(bool hardReset)
{
    u16 page = 0;
    u16 held = 0;
    initPub();
    audioInit();
    showPage(&pages[page]);
    VDP_setEnable(TRUE);
    while (TRUE)
    {
        SYS_doVBlankProcess();
        audioTick();
        u16 buttons = JOY_readJoypad(JOY_1);
        u16 pressed = buttons & ~held;
        u16 next = navigate(page, pressed);
        held = buttons;
        if (next != page)
        {
            if (!page || !next) audioPlay(next != 0);
            audioClick(pressed & BUTTON_B, pressed & (BUTTON_UP | BUTTON_DOWN));
            page = next;
            showPage(&pages[page]);
        }
    }
}
