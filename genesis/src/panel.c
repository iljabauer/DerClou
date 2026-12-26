#include <genesis.h>
#include "audio.h"
#include "cues.h"
#include "panel.h"
#include "streets.h"
#include "panel_font.h"
#include "portrait.h"
#include "skin.h"

typedef struct {
    const u16 *tiles, *palette, *map;
    u16 x, y, width, height, count;
} CarArt;
#include "car_art.h"

_Static_assert(sizeof(hud_tiles) == PANEL_FONT_COUNT * 32, "Wrong font size");
_Static_assert(PAD_UP == BUTTON_UP && PAD_DOWN == BUTTON_DOWN && PAD_LEFT == BUTTON_LEFT &&
               PAD_RIGHT == BUTTON_RIGHT && PAD_B == BUTTON_B && PAD_C == BUTTON_C &&
               PAD_A == BUTTON_A && PAD_START == BUTTON_START &&
               PAD_X == BUTTON_X && PAD_Y == BUTTON_Y && PAD_Z == BUTTON_Z, "Joypad mapping changed");

static u16 panel[10 * 40];
static u16 font, rows;
static bool dialogue, styled, speechBank, hud;
static const Portrait *pendingInset;
static bool insetVisible;
static const CarArt *car;
static u16 paint;
static bool carVisible;
static const u16 goldPalette[16] = {0, 0x222, 0x4ae};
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
    pendingInset = 0;
    car = 0;
    carVisible = FALSE;
    insetVisible = hud = dialogue = FALSE;
    font = firstTile;
    rows = min(height, 10);
    PAL_setPalette(GOLD, goldPalette, CPU);
    PAL_setPalette(PAPER, paper, CPU);
    VDP_loadTileData((const u32 *)hud_tiles, font, PANEL_FONT_COUNT, DMA);
}

// Live panels: expand the same MENU.FNT masks once with display off. Only
// the map changes on subsequent frames, even when changing commands. Keep
// PAL1[3..9] and PAL3[3..15] available for the survey pins and room lighting.
enum { CAP = PANEL_FONT_COUNT, PAD = CAP+11, UP = PAD+2, DOWN, LEFT, RIGHT,
       LINE, EDGE, JEWEL, STUD, POINTER, END, EMPTY_BAR, FULL_BAR, BAR_END, MARK };
static const u32 ornaments[][8] = {
    {0x1111fff1,0x1111eee1,0x11eeeeee,0x11eee1ee,0x11eeeeee,0x1111eee1,0x1111eee1,INK},
    {INK,INK,0xee111111,0xee111111,0xee111111,INK,INK,INK},
    {0x1fffff11,0xeee1eee1,0xee111ee1,0xe11111e1,0xeee1eee1,0xeee1eee1,0x1eeeee11,INK},
    {0x1fffff11,0xeee1eee1,0xeee1eee1,0xe11111e1,0xee111ee1,0xeee1eee1,0x1eeeee11,INK},
    {0x1fffff11,0xeee1eee1,0xee11eee1,0xe11111e1,0xee11eee1,0xeee1eee1,0x1eeeee11,INK},
    {0x1fffff11,0xeee1eee1,0xeee11ee1,0xe11111e1,0xeee11ee1,0xeee1eee1,0x1eeeee11,INK},
    {INK,INK,INK,0xbbbbbbbb,INK,INK,INK,INK},
    {INK,INK,INK,0xaaaaaaaa,INK,INK,INK,INK},
    {INK,0x11121111,0x11222111,0xbb222bbb,0x11222111,0x11121111,INK,INK},
    {INK,0x11121111,0x11222111,0x12222211,0x11aaa111,0x111a1111,INK,INK},
    {0x11ffcccc,0xc222cccc,0xc22222cc,0xc2222222,0xc22222cc,0xcaaacccc,0xcaaccccc,0x11bbbbbb},
    {0xcccccc11,0xccccccc1,0xcccccccc,0xcccccccc,0xcccccccc,0xcccccccc,0xccccccc1,0xbbbbbb11},
    {INK,0xbbbbbbbb,INK,INK,INK,0xbbbbbbbb,INK,INK},
    {INK,0xaaaaaaaa,0xfffffff1,0x22222221,0xaaaaaaa1,0xbbbbbbbb,INK,INK},
    {INK,0x1111bbbb,0x111ba111,0x11ba2111,0x111ba111,0x1111bbbb,INK,INK},
    {0x11155111,0x11555511,0x15555551,0x11155111,0x11155111,0x11155111,0x11155111,INK},
    {0x11177111,0x11177111,0x11177111,0x11177111,INK,0x11177111,0x11177111,INK},
    {0x11166111,0x11666611,0x166ff661,0x166ff661,0x11666611,0x11166111,INK,INK},
    {INK,0x11111155,0x11111551,0x51115511,0x55155111,0x15551111,0x11511111,INK}
};
_Static_assert(sizeof(hud_buttons) == 11*32 && sizeof(ornaments) == (HUD_TILES-PAD)*32,
               "HUD ornaments");

void hudInit(u16 firstTile, u16 height)
{
    static const u16 hardware[16] = {0,0x220,0x6ce,0,0,0xae4,0x2ce,0x44e,0,0,0x28c,0x248,0x226,0x22a,0xeca,0xcee};
    static const u16 tab[] = {0x226,0x6ce};
    hud = TRUE;
    pendingInset = 0;
    car = 0;
    carVisible = FALSE;
    insetVisible = dialogue = FALSE;
    font = firstTile;
    rows = height;
    PAL_setPalette(GOLD, hardware, CPU);
    PAL_setPalette(PAPER, skin_palette, CPU);
    if (rows == 10) PAL_setColors(16*PAL2+1, tab, 2, CPU); // radio over title (PAL0)
    for (u16 i = 0; i < PANEL_FONT_COUNT; i += 64)
    {
        u16 count = min(PANEL_FONT_COUNT-i, 64);
        u32 *out = panelBatch.lines;
        for (u16 j = 0; j < count; ++j)
        {
            for (u16 y = 0; y < 7; ++y)
                *out++ = hud_masks[speech_font[i+j][y]];
            *out++ = INK;
        }
        VDP_loadTileData(panelBatch.lines, font+i, count, DMA);
    }
    VDP_loadTileData((const u32 *)hud_buttons, font+CAP, PAD-CAP, DMA);
    VDP_loadTileData(ornaments[0], font+PAD, HUD_TILES-PAD, DMA);
}

static u16 ornament(u16 tile) { return TILE_ATTR_FULL(GOLD, 1, 0, 0, font+tile); }

void hudIcon(u16 x, u16 y, u16 mark)
{
    panel[40*y+x] = ornament(MARK+mark);
}

void hudTitle(u16 x, const char *text)
{
    while (*text && x < 39)
    {
        u8 c = *text++;
        if (c >= 'a' && c <= 'z') c -= 32;
        panel[x++] = ornament(c-32);
    }
}

void hudRule(u16 y)
{
    u16 *row = panel + y*40;
    for (u16 i = 1; i < 38; ++i) row[i] = ornament(i < 12 ? EDGE : LINE);
    row[38] = ornament(JEWEL);
}

void hudSelect(u16 y)
{
    u16 *row = panel + y*40;
    row[1] = ornament(POINTER);
    u16 ink = TILE_ATTR(rows == 10 ? PAL2 : PAL0, 1, 0, 0);
    for (u16 i = 2; i < 38; ++i) row[i] = (row[i] & TILE_INDEX_MASK) | ink;
    row[38] = ornament(END);
}

void hudProgress(u16 filled)
{
    u16 *row = panel + 3*40 + 2;
    row[0] = ornament(BAR_END);
    for (u16 i = 1; i <= 23; ++i) row[i] = ornament(i <= filled ? FULL_BAR : EMPTY_BAR);
    row[24] = ornament(BAR_END) | TILE_ATTR_HFLIP_MASK;
}

void panelClear(void)
{
    styled = FALSE;
    for (u16 i = 0; i < rows * 40; ++i) panel[i] = TILE_ATTR_FULL(PAPER, 1, 0, 0, font);
    if (hud) panel[0] = panel[39] = ornament(STUD);
}

void hudHint(u16 x, u16 y, const char *buttons, const char *text)
{
    u16 *row = panel + 40*y;
    while (*buttons)
    {
        char key = *buttons++;
        u16 tile, size;
        switch (key)
        {
            case 'A': case 'B': case 'C': tile = CAP + 2*(key-'A'); size = 2; break;
            case 'S': tile = CAP+6; size = 5; break;
            case '*': tile = PAD; size = 2; break;
            case '^': tile = UP; size = 1; break;
            case 'v': tile = DOWN; size = 1; break;
            case '<': tile = LEFT; size = 1; break;
            case '>': tile = RIGHT; size = 1; break;
            default: tile = key-32; size = 1; break;
        }
        while (size-- && x < 40) row[x++] = ornament(tile++);
    }
    label(x, y, text, PAPER);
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
    if (hints == HINT_FAST)
    {
        lettering(s, 0, y, "A Weiter  B Zur" UE "ck  C K" UE "rzen", INK ^ IVORY, FALSE);
        return;
    }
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
    bool choice = hints != HINT_SPEAK && hints != HINT_STORY && hints != HINT_FAST;
    u16 first = hints == HINT_ANSWER || hints == HINT_STORY || hints == HINT_FAST ? 1 : 2, last = 8;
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
        // Only prose can reach eight lines. Its last glyphs occupy rows
        // 65..71, including the two scanlines a full cap would overwrite.
        if (count == 8 && hints == HINT_FAST) controls(s, 1, hints);
        else if (count == 8)
        {
            stamp(s, 0, 1, skin_short_confirm, 7, 7);
            lettering(s, 8, 1, "Weiter", INK ^ IVORY, FALSE);
            stamp(s, 14, 1, skin_short_back, 2, 7);
            lettering(s, 16, 1, "Zur" UE "ck", INK ^ IVORY, FALSE);
        }
        else controls(s, footer-72, hints);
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

// Gold title followed by the first non-gold field.
// Keep pagination between title and balance, out of the list's line budget.
static void menuHeading(Strip s, char *text, s16 top, u16 layout)
{
    if (layout == MENU_WALK) { heading(s, text, top, TRUE); return; }
    u16 n = readLine(text, panel, 1), end = 0;
    while (end < n && gold(panel[end+1])) ++end;
    u16 right = end;
    while (text[right] == ' ') ++right;
    if (right < n)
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

// Styled menus read the labels from RAM and display only the strip banks.
// Borrow the unused start of the plain font, leaving the footer untouched.
_Static_assert(FACE_TILES <= PANEL_FONT_COUNT - BORROW, "Inset overlaps menu footer");
_Static_assert(FACE_TILES * 17 <= sizeof panelBatch.words / sizeof(u16), "Inset DMA full");
static void queueInset(const Portrait *face)
{
    u16 *map = panelBatch.words + FACE_TILES * 16;
    if (face) portraitDecode(face, panelBatch.words);
    for (u16 i = 0; i < FACE_TILES; ++i)
        map[i] = face ? TILE_ATTR_FULL(PAL1, 1, 0, 0, font + i) : 0;
    VDP_loadTileData(face ? panelBatch.lines : (const u32 *)hud_tiles, font, FACE_TILES, DMA_QUEUE);
    PAL_setPalette(PAL1, face ? face->palette : goldPalette, DMA_QUEUE);
    VDP_setTileMapDataRect(BG_A, map, 16, 4, 8, 9, 8, DMA_QUEUE);
    insetVisible = face != 0;
}

void panelInset(u16 picture)
{
    if (hud || rows != 10) return;
    pendingInset = portraitFor(picture);
    if (!pendingInset && insetVisible)
    {
        queueInset(0);
        nextFrame(); // Restore the glyphs and clear their old map together.
    }
}

// tcBuyCar overlays the vehicle on PARKING. The two detail pages share
// one visible text bank. All models except the Fiat truck fit in the
// other bank alone. Overflow uses the plain font and the unused 32 tiles
// between the menu footer and the first text bank.
enum { GLYPHS = PANEL_FONT_COUNT - BORROW, SPARE = FACE_TILES + FOOT - 2*MENU_WIDTH };
_Static_assert(BANK + GLYPHS + SPARE >= 375, "Car artwork exceeds menu VRAM");
_Static_assert(40 * 18 <= sizeof panelBatch.words / sizeof(u16), "Car map too large");

static u16 showCar(void)
{
    const u16 extra = font + GLYPHS + 2*MENU_WIDTH;
    const u16 hidden = extra + SPARE + (speechBank ? 0 : BANK);
    // Flush the footer before borrowing the hidden bank. The new page
    // is now interactive even if its car takes several frames to load.
    u16 previous = padRead(), held = nextFrame(), pressed = held & ~previous;
    for (u16 i = 0; i < car->count; )
    {
        u16 dest, limit;
        if (i < BANK) { dest = hidden + i; limit = BANK; }
        else if (i < BANK + GLYPHS) { dest = font + i - BANK; limit = BANK + GLYPHS; }
        else { dest = extra + i - BANK - GLYPHS; limit = BANK + GLYPHS + SPARE; }
        u16 count = min(96, min(car->count, limit) - i);
        VDP_loadTileData((const u32 *)(car->tiles + i*16), dest, count, DMA_QUEUE);
        u16 now = nextFrame();
        pressed |= now & ~held;
        held = now;
        i += count;
    }
    for (u16 i = 0; i < car->width * car->height; ++i)
    {
        u16 index = car->map[i];
        u16 tile = index < BANK ? hidden + index : index < BANK + GLYPHS ?
                   font + index - BANK : extra + index - BANK - GLYPHS;
        panelBatch.words[i] = TILE_ATTR_FULL(PAL1, 1, 0, 0, tile);
    }
    PAL_setPalette(PAL1, car->palette + paint * 16, DMA_QUEUE);
    VDP_setTileMapDataRect(BG_A, panelBatch.words, car->x, car->y, car->width,
                           car->height, car->width, DMA_QUEUE);
    carVisible = TRUE;
    return pressed;
}

void panelCar(u16 id, u16 color)
{
    if (hud || rows != 10) return;
    if (carVisible)
    {
        for (u16 i = 0; i < car->width * car->height; ++i) panelBatch.words[i] = 0;
        VDP_setTileMapDataRect(BG_A, panelBatch.words, car->x, car->y, car->width,
                               car->height, car->width, DMA_QUEUE);
        PAL_setPalette(PAL1, goldPalette, DMA_QUEUE);
        if (car->count > BANK) VDP_loadTileData((const u32 *)hud_tiles, font, GLYPHS, DMA_QUEUE);
        nextFrame();
        carVisible = FALSE;
    }
    car = 0;
    if (id && id <= sizeof carStock / sizeof *carStock && color < 10)
    {
        const u8 *variant = carVariants[carStock[id-1][0] + color];
        car = carArt + variant[0];
        paint = variant[1];
    }
}

// Otherwise LTO emits one complete copy of the strip loop for each layout.
__attribute__((noipa, optimize("Os")))
u16 panelMenu(u16 layout, const char *keys)
{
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
    s16 top = start[count], pitch = step[count];
    s16 footer = keysY[count];
    // Keep the resident gameplay patterns intact behind Extras.
    // Two eight-row banks plus the shared footer still fit above the title.
    _Static_assert((TILE_USER_INDEX + 720 + HUD_TILES + 18*MENU_WIDTH + FONT_LEN)*32 <= 0xc000,
                   "Menu VRAM full");
    u16 base = font + PANEL_FONT_COUNT - BORROW, tile;
    if (hud)
    {
        base = font + HUD_TILES;
        speechBank = !speechBank;
        tile = base + (2 + 8*speechBank)*MENU_WIDTH;
    }
    else if (carVisible) tile = base + FACE_TILES + FOOT + speechBank * BANK;
    else tile = hiddenBank(base);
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
            legend(s, footer-first*8, keys, selected);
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
    if (car && !carVisible) return showCar();
    if (pendingInset)
    {
        // Flush the footer and replace any live plain glyphs before reusing
        // panelBatch and the font tiles. The caller's nextFrame shows the inset.
        nextFrame();
        queueInset(pendingInset);
        pendingInset = 0;
    }
    return 0;
}

void panelShow(void)
{
    if (dialogue && !styled)
    {
        PAL_setPalette(PAPER, paper, DMA_QUEUE);
        VDP_loadTileData((const u32 *)hud_tiles + (PANEL_FONT_COUNT-BORROW)*8,
                         font + PANEL_FONT_COUNT-BORROW, BORROW, DMA_QUEUE);
    }
    dialogue = styled && !hud;
    VDP_setTileMapDataRect(BG_A, panel, 0, 28 - rows, 40, rows, 40, DMA_QUEUE);
}

// The window and SGDK font reservation are unused by game scenes. Use them
// to pause even mid-plan without overwriting the scene or its panel buffer.
void requirePad(int music)
{
    if (JOY_getJoypadType(JOY_1) == JOY_TYPE_PAD6) return;
    bool enabled = VDP_getEnable();
    u16 saved[2];
    VDP_setEnable(FALSE);
    PAL_getColors(16 * PAL3 + 1, saved, 2);
    PAL_setColors(16 * PAL3 + 1, paper + 1, 2, CPU);
    VDP_loadTileData((const u32 *)hud_tiles, TILE_FONT_INDEX, FONT_LEN, DMA);
    u16 base = TILE_ATTR_FULL(PAL3, 1, 0, 0, TILE_FONT_INDEX);
    VDP_fillTileMapRect(WINDOW, base, 0, 0, 40, 6);
    VDP_drawTextEx(WINDOW, "Bitte ein 6-Tasten-Pad an", TILE_ATTR(PAL3, 1, 0, 0), 7, 2, CPU);
    VDP_drawTextEx(WINDOW, "Anschluss 1 anschliessen.", TILE_ATTR(PAL3, 1, 0, 0), 7, 3, CPU);
    VDP_setWindowOnTop(6);
    VDP_setEnable(TRUE);
    JOY_setSupport(PORT_1, JOY_SUPPORT_6BTN);
    do
    {
        SYS_doVBlankProcess();
        if (music) audioTick();
    } while (JOY_getJoypadType(JOY_1) != JOY_TYPE_PAD6 || JOY_readJoypad(JOY_1));
    VDP_setEnable(enabled);
    VDP_setWindowOff();
    PAL_setColors(16 * PAL3 + 1, saved, 2, CPU);
}

u16 padRead(void)
{
    requirePad(TRUE);
    return JOY_readJoypad(JOY_1);
}

u16 nextFrame(void)
{
    streetAnimate();
    SYS_doVBlankProcess();
    cueTick();
    audioTick();
    return padRead();
}
