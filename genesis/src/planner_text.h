#ifndef CLOU_PLANNER_TEXT_H
#define CLOU_PLANNER_TEXT_H

#include "panel.h"
#include <stdint.h>

// Shared by the editor and the two live playback panels.
static inline void number(unsigned short x, unsigned short y, uint32_t value)
{
    char text[11];
    unsigned n = 10;
    text[n] = 0;
    do { text[--n] = (char)('0' + value % 10); value /= 10; } while (value);
    label(x, y, text + n, PAPER);
}

static inline unsigned short shortName(unsigned short x, unsigned short y, const char *s)
{
    char text[18];
    unsigned n = 0;
    while (n < 17 && s[n]) { text[n] = s[n]; ++n; }
    if (s[n]) text[n - 1] = '.';
    text[n] = 0;
    label(x, y, text, PAPER);
    return x + n;
}

#endif
