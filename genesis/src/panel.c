#include <genesis.h>
#include "audio.h"
#include "panel.h"
#include "streets.h"
#include "panel_font.h"

_Static_assert(sizeof(hud_tiles) == PANEL_FONT_COUNT * 32, "Wrong font size");
_Static_assert(PAD_UP == BUTTON_UP && PAD_DOWN == BUTTON_DOWN && PAD_LEFT == BUTTON_LEFT &&
               PAD_RIGHT == BUTTON_RIGHT && PAD_B == BUTTON_B && PAD_C == BUTTON_C &&
               PAD_A == BUTTON_A && PAD_START == BUTTON_START, "Joypad mapping changed");

static u16 panel[10 * 40];
static u16 font, rows;

void panelInit(u16 firstTile, u16 height)
{
    static const u16 gold[16] = {0, 0x222, 0x4ae};
    static const u16 paper[16] = {0, 0x222, 0xcee};
    font = firstTile;
    rows = min(height, 10);
    PAL_setPalette(GOLD, gold, CPU);
    PAL_setPalette(PAPER, paper, CPU);
    VDP_loadTileData((const u32 *)hud_tiles, font, PANEL_FONT_COUNT, DMA);
}

void panelClear(void)
{
    for (u16 i = 0; i < rows * 40; ++i) panel[i] = TILE_ATTR_FULL(PAPER, 1, 0, 0, font);
}

void label(u16 x, u16 y, const char *text, u16 color)
{
    if (y >= rows) return;
    while (*text && x < 40)
    {
        u16 glyph = (u8)*text++ - 32;
        if (glyph >= PANEL_FONT_COUNT) glyph = '?' - 32;
        panel[y * 40 + x++] = TILE_ATTR_FULL(color, 1, 0, 0, font + glyph);
    }
}

void panelShow(void)
{
    VDP_setTileMapDataRect(BG_A, panel, 0, 28 - rows, 40, rows, 40, DMA_QUEUE);
}

u16 padRead(void)
{
    return JOY_readJoypad(JOY_1);
}

u16 nextFrame(void)
{
    streetAnimate();
    SYS_doVBlankProcess();
    audioTick();
    return padRead();
}
