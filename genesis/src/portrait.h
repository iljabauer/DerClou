#ifndef CLOU_PORTRAIT_H
#define CLOU_PORTRAIT_H

typedef struct {
    const unsigned short *palette;
    const unsigned char *data;
} Portrait;

#include "portrait_data.h"

enum { FACE_TILES = 8 * 9, SPEECH_WIDTH = 29 };

static const Portrait *portraitFor(unsigned id)
{
    if (id >= sizeof portraits / sizeof *portraits || !portraits[id].data) return 0;
    return portraits + id;
}

static void portraitDecode(const Portrait *face, unsigned short *out)
{
    const unsigned char *p = face->data;
    for (unsigned short i = 0; i < FACE_TILES * 2; ++i)
    {
        unsigned char flags = *p++;
        for (unsigned short j = 0; j < 8; ++j, flags <<= 1)
        {
            if (flags & 128) *out++ = face_words[*p++];
            else
            {
                *out++ = (p[0] << 8) | p[1];
                p += 2;
            }
        }
    }
}

// Repack columns 1..38 into 228 pixels. The two trailing spaces pad the
// last group to four glyphs; only the first 29 tiles are displayed.
static inline void portraitLine(const unsigned char glyphs[40], unsigned int *out)
{
    for (unsigned short x = 0; x < 40; x += 4, out += 24)
    {
        const unsigned int *a = speech_font[glyphs[x]], *b = speech_font[glyphs[x+1]];
        const unsigned int *c = speech_font[glyphs[x+2]], *d = speech_font[glyphs[x+3]];
        for (unsigned short i = 0; i < 8; ++i)
        {
            out[i] = a[i] | (b[i] >> 24);
            out[8+i] = (b[i] << 8) | (c[i] >> 16);
            out[16+i] = (c[i] << 16) | (d[i] >> 8);
        }
    }
}

#endif
