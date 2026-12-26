// Shared by the host panel drivers that consume narrative.c.
#include <assert.h>
#include "panel.h"
#include "portrait.h"

unsigned short shownPortrait;

void panelPortrait(unsigned short picture, unsigned short hints)
{
    assert(hints == HINT_ANSWER || hints == HINT_STORY || hints == HINT_FAST);
    if (!picture) return; // Unassigned dealer template, text only.
    const Portrait *face = portraitFor(picture);
    assert(face && face->palette[1] == 0x222 && face->palette[2] == 0x4ae);
    unsigned short tiles[FACE_TILES * 16];
    portraitDecode(face, tiles);
    unsigned ink = 0;
    for (unsigned i = 0; i < FACE_TILES * 16; ++i) ink |= tiles[i];
    assert(ink);
    shownPortrait = picture;
}
