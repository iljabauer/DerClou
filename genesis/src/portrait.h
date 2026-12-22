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

// Diagnostic SDL renderer (ink/paper). The cartridge uses the same masks
// to compose styled strips directly in its DMA buffer.
static inline void portraitLine(const unsigned char glyphs[40], unsigned int *out)
{
    for (unsigned i = 0; i < 30 * 8; ++i) out[i] = 0x11111111;
    for (unsigned x = 0; x < 40; ++x)
    {
        for (unsigned i = 0; i < 7; ++i)
        {
            unsigned bits = speech_masks[speech_font[glyphs[x]][i]] & 0x33333333;
            unsigned shift = (6 * x % 8) * 4;
            unsigned int *p = out + (6 * x / 8) * 8 + i;
            *p ^= bits >> shift;
            if (shift > 12) p[8] ^= bits << (32 - shift);
        }
    }
}

#endif
