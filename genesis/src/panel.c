#include <genesis.h>
#include "audio.h"
#include "panel.h"
#include "streets.h"
#include "panel_font.h"
#include "portrait.h"

_Static_assert(sizeof(hud_tiles) == PANEL_FONT_COUNT * 32, "Wrong font size");
_Static_assert(PAD_UP == BUTTON_UP && PAD_DOWN == BUTTON_DOWN && PAD_LEFT == BUTTON_LEFT &&
               PAD_RIGHT == BUTTON_RIGHT && PAD_B == BUTTON_B && PAD_C == BUTTON_C &&
               PAD_A == BUTTON_A && PAD_START == BUTTON_START, "Joypad mapping changed");

static u16 panel[10 * 40];
static u16 font, rows;
PanelBatch panelBatch;

_Static_assert((TILE_USER_INDEX + 720 + PANEL_FONT_COUNT + FACE_TILES +
                2 * 9 * SPEECH_WIDTH + FONT_LEN) * 32 <= 0xc000, "Dialogue VRAM full");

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

void panelPortrait(u16 picture)
{
    static bool speechBank;
    const Portrait *face = portraitFor(picture);
    if (!face || rows != 10) return;
    const u16 base = font + PANEL_FONT_COUNT;
    u16 tile = base + FACE_TILES + speechBank * 9 * SPEECH_WIDTH;
    speechBank = !speechBank;

    // Keep the old page visible until the new text bank is ready. The last
    // row remains full-width for controls; the background owns PAL0 and PAL2.
    for (u16 first = 0; first < 9; first += 3)
    {
        for (u16 i = 0; i < 3; ++i)
        {
            u16 *row = panel + (first + i) * 40;
            u8 glyphs[40] = {0};
            u16 color = PAPER;
            for (u16 x = 1; x <= 38; ++x)
            {
                glyphs[x-1] = (row[x] & TILE_INDEX_MASK) - font;
                if ((row[x] & TILE_ATTR_PALETTE_MASK) == (GOLD << 13)) color = GOLD;
            }
            portraitLine(glyphs, panelBatch.lines + i * SPEECH_WIDTH * 8);
            for (u16 x = 0; x < SPEECH_WIDTH; ++x)
                row[10+x] = TILE_ATTR_FULL(color, 1, 0, 0, tile + i * SPEECH_WIDTH + x);
            row[9] = row[0];
        }
        VDP_loadTileData((const u32 *)panelBatch.lines, tile, 3 * SPEECH_WIDTH, DMA_QUEUE);
        SYS_doVBlankProcess();
        audioTick();
        tile += 3 * SPEECH_WIDTH;
    }
    portraitDecode(face, panelBatch.words);
    VDP_loadTileData((const u32 *)panelBatch.lines, base, FACE_TILES, DMA_QUEUE);
    PAL_setPalette(PAL1, face->palette, DMA_QUEUE);
    for (u16 i = 0; i < FACE_TILES; ++i)
        panel[(i / 8) * 40 + 1 + i % 8] = TILE_ATTR_FULL(PAL1, 1, 0, 0, base + i);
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
