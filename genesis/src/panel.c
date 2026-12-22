#include <genesis.h>
#include "audio.h"
#include "panel.h"
#include "streets.h"
#include "panel_font.h"
#include "portrait.h"
#include "skin.h"

_Static_assert(sizeof(hud_tiles) == PANEL_FONT_COUNT * 32, "Wrong font size");
_Static_assert(PAD_UP == BUTTON_UP && PAD_DOWN == BUTTON_DOWN && PAD_LEFT == BUTTON_LEFT &&
               PAD_RIGHT == BUTTON_RIGHT && PAD_B == BUTTON_B && PAD_C == BUTTON_C &&
               PAD_A == BUTTON_A && PAD_START == BUTTON_START, "Joypad mapping changed");

static u16 panel[10 * 40];
static u16 font, rows;
static bool dialogue, styled, speechBank;
static const u16 paper[16] = {0, 0x222, 0xcee};
PanelBatch panelBatch;

// Borrow the last dozen HUD glyphs for the footer and restore them on
// returning to a plain panel. Only those tiles and the face swap in place.
enum { FOOT = 24, BORROW = 12, MENU_WIDTH = 32, BANK = 9 * SPEECH_WIDTH };
_Static_assert(8 * MENU_WIDTH <= BANK && 2 * MENU_WIDTH <= FACE_TILES + FOOT,
               "Menu does not fit the speech and portrait banks");
_Static_assert((TILE_USER_INDEX + 720 + PANEL_FONT_COUNT - BORROW + FACE_TILES + FOOT +
                2 * 9 * SPEECH_WIDTH + FONT_LEN) * 32 <= 0xc000, "Dialogue VRAM full");
_Static_assert((FACE_TILES + FOOT) * 32 <= sizeof(PanelBatch), "Dialogue DMA full");

void panelInit(u16 firstTile, u16 height)
{
    static const u16 gold[16] = {0, 0x222, 0x4ae};
    dialogue = FALSE;
    font = firstTile;
    rows = min(height, 10);
    PAL_setPalette(GOLD, gold, CPU);
    PAL_setPalette(PAPER, paper, CPU);
    VDP_loadTileData((const u32 *)hud_tiles, font, PANEL_FONT_COUNT, DMA);
}

void panelClear(void)
{
    styled = FALSE;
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

static u16 readLine(char *text, const u16 *row, u16 x)
{
    u16 n = 0, start = x;
    for (; x <= 38; ++x)
    {
        char c = (row[x] & TILE_INDEX_MASK) - font + 32;
        text[x-start] = c;
        if (c != ' ') n = x-start+1;
    }
    text[n] = 0;
    return n;
}

static void controls(Strip s, s16 y, u16 hints)
{
    if (hints == HINT_REPLY || hints == HINT_TAXI)
    {
        stamp(s, 0, y-2, skin_arrows, 3, 10);
        bool reply = hints == HINT_REPLY;
        hint(s, 4, y, skin_confirm, 7, reply ? "Antworten" : "Fahren");
        hint(s, reply ? 21 : 19, y, skin_back, 2, reply ? "Abbruch" : "Doch nicht");
    }
    else if (hints == HINT_ANSWER)
    {
        hint(s, 0, y, skin_arrows, 3, " Wahl");
        hint(s, 7, y, skin_confirm, 7, "OK");
        hint(s, 17, y, skin_back, 2, "Zur" UE "ck");
    }
    else
    {
        hint(s, 0, y, skin_confirm, 7, "Weiter");
        if (hints == HINT_STORY) hint(s, 14, y, skin_back, 2, "Zur" UE "ck");
        if ((panel[9*40 + 36] & TILE_INDEX_MASK) != font)
            lettering(s, 21, y, "...", INK ^ GILT, FALSE);
    }
}

static bool gold(u16 cell) { return (cell & TILE_ATTR_PALETTE_MASK) == (GOLD << 13); }

static void caption(Strip s, char *text, s16 top, u16 limit)
{
    u16 title = 0;
    for (u16 i = 0; text[i]; ++i)
    {
        if (text[i] != ' ') title = i+1;
        if (text[i] >= 'a' && text[i] <= 'z') text[i] -= 32;
    }
    text[title] = 0;
    bool bold = title <= limit;
    lettering(s, 0, top == 9 ? 0 : 1, text, INK ^ GILT, bold);
    s16 y = top > 15 ? 12 : top < 12 ? top-2 : top-3;
    rule(s, y, s.width, BRONZE);
    rule(s, y, (title*(bold ? 7 : 6)+4)/8, BRASS);
    static const u32 jewel[] = {0x11131111,0x11333111,0x55333555,0x11333111,0x11131111};
    if (y >= 10 && (s.width == SPEECH_WIDTH || y >= 11)) stamp(s, s.width-1, y-2, jewel, 1, 5);
}

static void heading(Strip s, char *text, s16 top, bool travel)
{
    readLine(text, panel, 1);
    if (travel)
    {
        // travel.c: columns 30..32 hold cash, 34..38 the clock.
        text[32] = 0;
        lettering(s, s.width-8, 1, text+29, INK ^ IVORY, FALSE);
        lettering(s, s.width-4, 1, text+33, INK ^ GILT, FALSE);
        text[29] = 0;
    }
    caption(s, text, top, travel ? (s.width-8)*8/7 : 33);
}

static u16 hiddenBank(u16 base)
{
    speechBank = !speechBank;
    return base + FACE_TILES + FOOT + speechBank * BANK;
}

static void upload(u16 tile, u16 count)
{
    VDP_loadTileData(panelBatch.lines, tile, count, DMA_QUEUE);
    SYS_doVBlankProcess();
    audioTick();
}

void panelPortrait(u16 picture, u16 hints)
{
    const Portrait *face = portraitFor(picture);
    if (rows != 10) return;
    const u16 base = font + PANEL_FONT_COUNT - BORROW;
    u16 tile = hiddenBank(base);

    // Keep the original wrapping, continuation lines and button boundaries.
    char text[39];
    bool choice = hints != HINT_SPEAK && hints != HINT_STORY;
    u16 first = hints == HINT_ANSWER || hints == HINT_STORY ? 1 : 2, last = 8;
    while (last > first && !readLine(text, panel+40*last, 1)) --last;
    u16 count = last-first+1;
    static const u8 start[] = {0,16,16,16,16,15,12,11,9};
    static const u8 step[] = {0,11,11,11,11,9,9,8,8};
    static const u8 keys[] = {0,64,64,64,64,64,69,71,72};
    s16 top = start[count], pitch = step[count], footer = keys[count];
    if (choice && count <= 4)
    {
        pitch = count == 4 ? 12 : 16;
        top = count == 4 ? 14 : 40 - pitch * count / 2;
    }

    // Keep the old page visible until the new bank is ready. Draw only the
    // scanlines intersecting each strip, in the existing three audio ticks.
    for (s16 offset = 0; offset < 72; offset += 24)
    {
        Strip s = {panelBatch.lines, SPEECH_WIDTH, 24};
        for (u16 i = 0; i < 3*SPEECH_WIDTH*8; ++i) s.tiles[i] = INK;
        if (!offset) heading(s, text, top, first == 2);
        s16 y = top - offset;
        for (u16 i = first; i <= last; ++i, y += pitch)
        {
            if (y < -9 || y > 25) continue;
            const u16 *row = panel + i*40;
            bool selected = choice && gold(row[3]);
            if (selected) ribbon(s, y, gold(row[1]), i == last || !gold(row[43]), pitch >= 12);
            readLine(text, row, choice ? 3 : 1);
            lettering(s, choice ? 2 : 0, y, text, selected ? WINE ^ GILT : INK ^ IVORY, FALSE);
        }
        if (offset == 48 && footer < 72)
        {
            rule(s, footer-offset-4, SPEECH_WIDTH, BRONZE);
            controls(s, footer-offset, hints);
        }
        upload(tile + offset/8*SPEECH_WIDTH, 3 * SPEECH_WIDTH);
    }
    if (face) portraitDecode(face, panelBatch.words);
    u16 extra = footer > 64 ? FOOT : 0;
    if (extra)
    {
        Strip s = {panelBatch.lines + FACE_TILES*8, FOOT, 8};
        for (u16 i = 0; i < FOOT*8; ++i) s.tiles[i] = INK;
        controls(s, footer-72, hints);
    }
    if (face)
    {
        VDP_loadTileData(panelBatch.lines, base, FACE_TILES + extra, DMA_QUEUE);
        PAL_setPalette(PAL1, face->palette, DMA_QUEUE);
    }
    else if (extra) VDP_loadTileData(panelBatch.lines + FACE_TILES*8, base + FACE_TILES, extra, DMA_QUEUE);
    PAL_setPalette(PAL3, skin_palette, DMA_QUEUE);
    styled = TRUE;
    const u16 blank = TILE_ATTR_FULL(PAPER, 1, 0, 0, TILE_SYSTEM_INDEX+1);
    u16 left = face ? 10 : 5;
    for (u16 y = 0; y < 9; ++y)
    {
        if (face)
        {
            panel[y*40] = panel[y*40+9] = panel[y*40+39] = blank;
            for (u16 x = 0; x < 8; ++x)
                panel[y*40+1+x] = TILE_ATTR_FULL(PAL1, 1, 0, 0, base + y*8 + x);
        }
        else for (u16 x = 0; x < 40; ++x) panel[y*40+x] = blank;
        for (u16 x = 0; x < SPEECH_WIDTH; ++x)
            panel[y*40+left+x] = TILE_ATTR_FULL(PAPER, 1, 0, 0, tile++);
    }
    for (u16 x = 0; x < 40; ++x) panel[9*40+x] = blank;
    for (u16 x = 0; x < extra; ++x)
        panel[9*40+left+x] = TILE_ATTR_FULL(PAPER, 1, 0, 0, base + FACE_TILES + x);
}

// Gold title followed by the first non-gold field (balance or slot).
// Keep pagination between title and balance, out of the list's line budget.
static void menuHeading(Strip s, char *text, s16 top, u16 layout)
{
    if (layout == MENU_WALK) { heading(s, text, top, TRUE); return; }
    u16 n = readLine(text, panel, 1), end = 0;
    while (end < n && gold(panel[end+1])) ++end;
    u16 right = end;
    while (text[right] == ' ') ++right;
    if (layout == MENU_SLOT)
    {
        Strip tab = {s.tiles + 21*8, 11, 8};
        ribbon(tab, 1, TRUE, TRUE, FALSE);
        lettering(tab, 3, 1, text+right, WINE ^ GILT, FALSE);
    }
    else if (right < n)
        lettering(s, MENU_WIDTH - ((n-right)*6+7)/8, 1, text+right, INK ^ IVORY, FALSE);
    text[end] = 0;
    caption(s, text, top, 36);
    if (readLine(text, panel+40, 1)) lettering(s, 15, 1, text, INK ^ GILT, FALSE);
}

// Preserve the six-pixel column grid even for mixed-color amounts and
// percentages. Skip long runs of spaces, which otherwise dominate shop lists.
static void menuLine(Strip s, s16 y, u16 row, u16 cursor, bool roomy, char *text)
{
    const u16 *cells = panel + 40*row;
    bool selected = row == cursor;
    u32 paperInk = cursor && row >= 7 && !selected ? SILVER : IVORY;
    if (selected) ribbon(s, y, TRUE, TRUE, roomy);
    u16 x = selected ? 3 : 1;
    while (x <= 38)
    {
        if ((cells[x] & TILE_INDEX_MASK) == font) { ++x; continue; }
        bool gilt = gold(cells[x]);
        u16 start = x-1, n = start & 3;
        for (u16 j = 0; j < n; ++j) text[j] = ' ';
        do text[n++] = (cells[x++] & TILE_INDEX_MASK) - font + 32;
        while (x <= 38 && gold(cells[x]) == gilt && (cells[x] & TILE_INDEX_MASK) != font);
        text[n] = 0;
        lettering(s, 1 + start/4*3, y, text, (selected ? WINE : INK) ^ (gilt ? GILT : paperInk), FALSE);
    }
}

// Otherwise LTO emits one complete copy of the strip loop for each layout.
__attribute__((noipa, optimize("Os")))
void panelMenu(u16 layout, const char *keys)
{
    // The kiosk editor has only 48 pixels. Its slot preview uses the same
    // logical rows, controls and saved fields as a full-height slot page.
    const bool compact = rows == 6;
    char text[39];
    u16 lines[7], count = 0, selected = 0;
    for (u16 i = 2; i < rows-1; ++i)
    {
        if (!readLine(text, panel + 40*i, 1)) continue;
        lines[count++] = i;
        if (text[0] == '>') selected = i;
    }
    static const u8 start[] = {16,33,25,19,16,14,13,12};
    static const u8 step[] = {0,0,16,14,12,10,9,8};
    static const u8 keysY[] = {66,66,66,66,66,66,69,71};
    s16 top = compact ? 11 : start[count], pitch = compact ? 8 : step[count];
    s16 footer = compact ? 39 : keysY[count];
    const u16 base = font + PANEL_FONT_COUNT - BORROW;
    u16 tile = hiddenBank(base);
    // All but the last two rows go to the hidden bank. Swap those two in
    // place of the portrait (including the borrowed glyphs) with the map.
    for (u16 first = 0; first < rows; )
    {
        bool last = first == rows-2;
        u16 height = last ? 2 : min(3, rows-2-first);
        Strip s = {panelBatch.lines, MENU_WIDTH, height*8};
        for (u16 i = 0; i < height*MENU_WIDTH*8; ++i) s.tiles[i] = INK;
        if (!first) menuHeading(s, text, top, layout);
        s16 y = top - first*8;
        for (u16 i = 0; i < count; ++i, y += pitch)
        {
            if (y < -9 || y > s.height+1) continue;
            menuLine(s, y, lines[i], selected, pitch >= 12, text);
        }
        rule(s, footer-4-first*8, MENU_WIDTH, BRONZE);
        if (last)
        {
            legend(s, footer-first*8, keys, selected || layout == MENU_SLOT);
            VDP_loadTileData(panelBatch.lines, base, 2 * MENU_WIDTH, DMA_QUEUE);
        }
        else upload(tile + first*MENU_WIDTH, height*MENU_WIDTH);
        first += height;
    }
    PAL_setPalette(PAPER, skin_palette, DMA_QUEUE);
    styled = TRUE;
    const u16 blank = TILE_ATTR_FULL(PAPER, 1, 0, 0, TILE_SYSTEM_INDEX+1);
    for (u16 y = 0; y < rows; ++y)
    {
        if (y == rows-2) tile = base;
        for (u16 x = 0; x < 40; ++x)
            panel[40*y+x] = x < 4 || x >= 36 ? blank : TILE_ATTR_FULL(PAPER, 1, 0, 0, tile++);
    }
    panelShow();
}

void panelShow(void)
{
    if (dialogue && !styled)
    {
        PAL_setPalette(PAPER, paper, DMA_QUEUE);
        VDP_loadTileData((const u32 *)hud_tiles + (PANEL_FONT_COUNT-BORROW)*8,
                         font + PANEL_FONT_COUNT-BORROW, BORROW, DMA_QUEUE);
    }
    dialogue = styled;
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
