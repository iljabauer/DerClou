// Host panel/controller driver. Compile twice with -DIS_PAL_SYSTEM=0 and =1.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "panel.h"
#include "starford.h"

#ifndef IS_PAL_SYSTEM
#define IS_PAL_SYSTEM 0
#endif
enum { HZ = IS_PAL_SYSTEM ? 50 : 60, RESTART, TOO_EARLY, SYNC };
static int mode, frames, sent, finished;
static char panel[10][41];

void panelClear(void)
{
    for (int i = 0; i < 10; ++i) memset(panel[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    assert(y < 10 && x + strlen(s) <= 40);
    assert(color == GOLD || color == PAPER);
    while (*s)
    {
        assert(panel[y][x] == ' ' && (unsigned char)*s - 32u < PANEL_FONT_COUNT);
        panel[y][x++] = *s++;
    }
}

void panelShow(void)
{
    assert(strstr(panel[0], "Starford") && strstr(panel[1], "nur Synchronisation"));
}

unsigned short padRead(void) { return PAD_A; } // still down on entering from title

unsigned short nextFrame(void)
{
    assert(frames < 4500);
    if (mode == RESTART)
    {
        int f = frames++;
        if (f < HZ) { assert(strstr(panel[0], "00:00")); return f == 0 ? PAD_A : 0; }
        if (f == HZ)
        {
            assert(strstr(panel[0], "00:01") && strstr(panel[6], "Funk bereit"));
            return PAD_UP | PAD_A;
        }
        if (f < HZ * 6) { assert(strstr(panel[6], "Marc")); return PAD_A; }
        if (f == HZ * 6) { assert(strstr(panel[6], "Keine Antwort")); return PAD_START; }
        assert(strstr(panel[0], "00:00") && strstr(panel[6], "Funk bereit") && panel[2][1] == '>');
        finished = 1;
        return PAD_B;
    }

    if (strstr(panel[7], "Jetzt Ken"))
    {
        assert(!sent && frames == (2054 * HZ + 95) / 96);
        assert(strstr(panel[2], "Wartet auf Matt") && strstr(panel[5], "K.O."));
        ++sent;
        ++frames;
        return PAD_C | PAD_A;
    }
    ++frames;
    if (strstr(panel[7], "Jetzt Herbert") || (mode == TOO_EARLY && strstr(panel[7], "bis Ken")))
    {
        assert((sent == 1 || sent == 2) && strstr(panel[3], "Wartet auf Matt"));
        if (sent == 2 && mode == SYNC) assert(strstr(panel[2], "Wartet auf Herbert"));
        ++sent;
        return PAD_C | PAD_A | (sent == 2 ? PAD_DOWN : 0);
    }
    if (strstr(panel[7], "Funkplan synchron") || strstr(panel[7], "Signal verpasst"))
    {
        assert(sent == 3 && strstr(panel[1], "3/3"));
        if (mode == TOO_EARLY) assert(strstr(panel[7], "Signal verpasst"));
        else
        {
            assert(strstr(panel[7], "Funkplan synchron"));
            for (int y = 2; y <= 4; ++y) assert(strstr(panel[y], "Plan beendet"));
        }
        finished = 1;
        return PAD_B;
    }
    return PAD_C;
}

int main(void)
{
    for (mode = RESTART; mode <= SYNC; ++mode)
    {
        frames = sent = finished = 0;
        starfordPractice();
        assert(finished);
    }
    printf("Starford practice: %d Hz controls, restart, missed and successful cues passed\n", HZ);
    return 0;
}
