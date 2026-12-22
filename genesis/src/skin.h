#ifndef CLOU_SKIN_H
#define CLOU_SKIN_H

// Tile-order brushes for a horizontal strip of the panel. X and widths in
// tiles; Y in pixels relative to the strip (can be negative). No framebuffer.
typedef struct {
    u32 *tiles;
    s16 width, height;
} Strip;

// Palette 3, shared with convert_dialogue.py. Repeated nibbles let the VDP
// consume one 8-pixel span per word, including for masked text over a ribbon.
#define INK    0x11111111u
#define IVORY  0x22222222u
#define GILT   0x33333333u
#define BRASS  0x44444444u
#define BRONZE 0x55555555u
#define WINE   0x66666666u
#define RED    0x77777777u
#define SILVER 0xffffffffu

static u32 *scan(Strip s, s16 y)
{
    return s.tiles + (y >> 3) * s.width * 8 + (y & 7);
}

static void rule(Strip s, s16 y, u16 width, u32 color)
{
    if (y < 0 || y >= s.height) return;
    u32 *p = scan(s, y);
    while (width--) { *p = color; p += 8; }
}

static void stamp(Strip s, u16 x, s16 y, const u32 *src, u16 width, u16 height)
{
    if (x + width > s.width) return;
    for (u16 i = 0; i < height; ++i, ++y, src += width)
    {
        if (y < 0 || y >= s.height) continue;
        u32 *p = scan(s, y) + 8*x;
        for (u16 j = 0; j < width; ++j) p[8*j] = src[j];
    }
}

static void ribbon(Strip s, s16 y, bool first, bool last, bool roomy)
{
    static const u32 arrow[] = {
        0x66662266,0x66666666, 0x66663333,0x66666666, 0x66663333,0x33666666,
        0x66663333,0x33336666, 0x66663333,0x33666666, 0x66664444,0x66666666,
        0x66664466,0x66666666};
    s16 top = roomy ? -2 : -1, bottom = roomy ? 9 : 7;
    for (s16 i = top; i <= bottom; ++i)
    {
        if (y+i < 0 || y+i >= s.height) continue;
        u32 color = i == top && first ? RED : i == bottom && last ? BRONZE : WINE;
        rule(s, y+i, s.width, color);
        if (color != WINE)
        {
            u32 *p = scan(s, y+i);
            p[0] = (color >> 8) | 0x11000000;
            p[8*(s.width-1)] = (color << 8) | 0x11;
        }
    }
    if (first) stamp(s, 0, y, arrow, 2, 7);
}

// Repack four six-pixel glyphs to three tiles. Precompute the seven row
// addresses once per label, even if it straddles a tile or a DMA boundary.
static void lettering(Strip s, u16 x, s16 y, const char *text, u32 color, bool bold)
{
    if (y >= s.height || y <= -7) return;
    u16 first = y < 0 ? -y : 0, end = min(7, s.height - y);
    u32 *lines[7];
    for (u16 i = first; i < end; ++i) lines[i] = scan(s, y+i);
    if (!bold)
    {
        while (*text && x < s.width)
        {
            const u8 *a = speech_font[(u8)*text++ - 32];
            const u8 *b = *text ? speech_font[(u8)*text++ - 32] : speech_font[0];
            const u8 *c = *text ? speech_font[(u8)*text++ - 32] : speech_font[0];
            const u8 *d = *text ? speech_font[(u8)*text++ - 32] : speech_font[0];
            for (u16 i = first; i < end; ++i)
            {
                u32 *p = lines[i] + 8*x;
                u32 left = speech_masks[b[i]], right = speech_masks[c[i]];
                p[0] ^= (speech_masks[a[i]] | (left >> 24)) & color;
                if (x+1 < s.width) p[8] ^= ((left << 8) | (right >> 16)) & color;
                if (x+2 < s.width) p[16] ^= ((right << 16) | (speech_masks[d[i]] >> 8)) & color;
            }
            x += 3;
        }
        return;
    }
    // Headings have one extra pixel of tracking and a bronze edge.
    for (u16 shift = 0; *text && x < s.width; ++text)
    {
        if (*text != ' ')
        {
            const u8 *glyph = speech_font[(u8)*text - 32];
            for (u16 i = first; i < end; ++i)
            {
                u32 mask = speech_masks[glyph[i]];
                u32 bits = mask & color;
                bits |= (mask >> 4) & ~mask & (BRONZE ^ INK);
                u32 *dst = lines[i] + 8*x;
                *dst ^= bits >> shift;
                if (shift > 8 && x+1 < s.width) dst[8] ^= bits << (32 - shift);
            }
        }
        shift += 28;
        if (shift >= 32) { shift -= 32; ++x; }
    }
}

static void hint(Strip s, u16 x, s16 y, const u32 *key, u16 width, const char *action)
{
    stamp(s, x, y-2, key, width, 10);
    lettering(s, x+width+(key == skin_confirm), y, action, INK ^ IVORY, FALSE);
}

// Measure before placing commands. Use the full A/START cap where they
// share an action and there's room, otherwise show the three-button key.
static void legend(Strip s, s16 y, const char *keys, bool arrows)
{
    // At most four commands plus arrows in a 32-tile strip. Keep the text in one
    // buffer, terminating each action at the double-space separator.
    struct { const u32 *cap; const char *action; u16 tiles, span; } commands[5];
    char text[40];
    u16 width = 0, count = 0, pos = 0;
    bool combined = *keys == 'A';
    if (arrows)
    {
        commands[0].cap = skin_arrows;
        commands[0].action = "";
        commands[0].tiles = commands[0].span = width = 3;
        ++count;
    }
    while (*keys && count < (arrows ? 5 : 4) && pos < sizeof text)
    {
        char key = *keys;
        if (key == 'S') combined = FALSE;
        commands[count].cap = key == 'A' ? skin_accept : key == 'B' ? skin_back :
                              key == 'C' ? skin_action : key == '<' ? skin_horizontal : skin_start;
        u16 tiles = key == '<' ? 3 : key == 'S' ? 5 : 2;
        commands[count].tiles = tiles;
        while (*keys && *keys != ' ') ++keys;
        if (*keys) ++keys;
        u16 start = pos;
        commands[count].action = text+start;
        if (key == '<' && *keys && *keys != ' ' && pos < sizeof text-1) text[pos++] = ' ';
        while (*keys && pos < sizeof text-1 && (*keys != ' ' || (pos > start && keys[1] != ' ')))
            text[pos++] = *keys++;
        while (*keys == ' ') ++keys;
        u16 span = tiles + ((pos-start)*6+7)/8;
        text[pos++] = 0;
        commands[count++].span = span;
        width += span;
    }
    // Outside selection lists, only a lone A (continue) also accepts Start.
    if (combined && (arrows || count == 1) && width + count + 5 <= s.width)
    {
        u16 a = arrows ? 1 : 0;
        commands[a].cap = skin_confirm;
        commands[a].tiles = 7;
        commands[a].span += 6;
        width += 6;
    }
    u16 gap = width + count*2 - 2 <= s.width ? 2 : 1;
    for (u16 i = 0, x = 0; i < count; ++i)
    {
        hint(s, x, y, commands[i].cap, commands[i].tiles, commands[i].action);
        x += commands[i].span + gap;
    }
}

#endif
