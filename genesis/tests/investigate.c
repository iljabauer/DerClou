// Host VDP/input double. Compile with buildings.c; include the survey once here.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "panel.h"

#define INVESTIGATE_HOST
enum { FALSE, TRUE, TILE_USER_INDEX = 16, FONT_LEN = 96, BG_A = 0, BG_B = 1 };
#define SPRITE_SIZE(w,h) ((w)*(h))
#define TILE_ATTR_FULL(p,a,b,c,i) ((p) << 13 | (i))
#define VDP_setEnable(v) (enabled = (v))
#define VDP_setVerticalScroll(...) ((void)0)
#define VDP_setHorizontalScroll(...) ((void)0)
#define VDP_clearPlane(...) ((void)0)
#define VDP_clearSprites() ((void)0)
#define VDP_setSpriteLink(i,v) assert((i) < 64 && !(v))
#define VDP_updateSprites(n,m) assert((n) > 0 && (n) <= 64)
#define PAL_setPalette(p,d,m) assert(sizeof(d) == 32)
#define PAL_setColors(p,d,n,m) assert(sizeof(d) == (n)*2)
#define VDP_loadTileData(d,t,n,m) assert((d) != NULL && (t) + (n) <= 1440)
#define VDP_setTileMapDataRect(p,d,x,y,w,h,wm,m) checkMap(p,d,w,h)
#define audioPlay(...) ((void)0)
#define audioClick(...) ((void)0)
#define uintToStr(n,b,p) snprintf(b,sizeof(b),"%lu",(unsigned long)(n))

static int enabled, frames;
static char panel[8][41];
static const unsigned *script;
static void checkMap(int plane, const uint16_t *map, int w, int h);
static void VDP_setSpriteFull(int i, int x, int y, int size, int tile, int link);
#include "../src/investigate.c"

static void checkMap(int plane, const uint16_t *map, int w, int h)
{
    assert(w == 40 && h == 20);
    for (int i = 0; i < w * h; ++i)
        if (map[i])
        {
            unsigned tile = map[i] & 2047, ink = map[i] >> 13;
            assert(tile >= ART && tile < CURSOR);
            assert(plane == BG_A ? ink == 2 : ink == 0 || ink == 3);
        }
}

static void VDP_setSpriteFull(int i, int x, int y, int size, int tile, int link)
{
    assert(i < 64 && link == i + 1 && x >= -8 && x < 320 && y >= -8 && y < 160);
    assert((tile & 2047) >= CURSOR && (tile & 2047) + size <= FONT);
}

void panelInit(unsigned short tile, unsigned short height) { assert(tile == FONT && height == 8); }
void panelClear(void) { memset(panel, 0, sizeof(panel)); }
void panelShow(void) { ++frames; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 8 && x + strlen(text) <= 40 && (color == PAPER || color == GOLD));
    for (; *text; ++text, ++x)
    {
        assert(!panel[y][x] || panel[y][x] == ' ');
        panel[y][x] = *text;
    }
}

unsigned short nextFrame(void)
{
    assert(script && *script < 256);
    return *script++;
}

static void surveyAll(void)
{
    unsigned floors = 0, targets = 0;
    Survey s = {0};
    for (unsigned b = 0; b < buildingCount(); ++b)
        for (unsigned f = 0; f < buildingAt(b)->floorCount; ++f)
        {
            assert(openFloor(&s, b, f));
            ++floors;
            int first = s.selected;
            assert(first >= 0);
            unsigned n = 0;
            do
            {
                drawSurvey(&s);
                assert(s.x >= 8 * s.left && s.x < 8 * s.left + 320);
                assert(s.y >= 8 * s.top && s.y < 8 * s.top + 160);
                assert(++n <= s.floor->objectCount);
                nextTarget(&s);
            } while (s.selected != first);
            targets += n;
            // Exercise every floor tile, including the scroll seams and extrema.
            for (int corner = 0; corner < 4; ++corner)
            {
                s.x = corner & 1 ? 639 : 0;
                s.y = corner & 2 ? 255 : 0;
                moveCursor(&s, (corner & 1 ? PAD_RIGHT : PAD_LEFT) | (corner & 2 ? PAD_DOWN : PAD_UP));
                drawSurvey(&s);
                assert(s.x >= 8 * s.left && s.x < 8 * s.left + 320);
                assert(s.y >= 8 * s.top && s.y < 8 * s.top + 160);
            }
        }
    assert(floors == 38);
    printf("Checked %u floors and %u targets\n", floors, targets);
}

static void run(unsigned long id, const unsigned *keys)
{
    script = keys;
    frames = 0;
    investigate(id);
    assert(*script == 256 && !enabled);
}

int main(void)
{
    surveyAll();
    run(509999, (unsigned[]){256});
    assert(!frames);
    run(0, (unsigned[]){PAD_START, PAD_START, 0, PAD_START, 0, PAD_RIGHT, PAD_B, 256});
    assert(frames == 3 && !strcmp(panel[0] + 4, "Tante Emma Laden"));
    run(0, (unsigned[]){0, PAD_LEFT | PAD_START, PAD_B, 256});
    assert(!strcmp(panel[0] + 4, "Bulstrode Chemestry Ltd"));
    run(509019, (unsigned[]){0, PAD_C, 0, PAD_C, 0, PAD_START, PAD_B, 256});
    assert(frames == 3 && !strcmp(panel[0] + 4, "Starford Kaserne") && panel[0][36] == '3');
    run(509000, (unsigned[]){0, PAD_A, 0, PAD_A, PAD_B, 256});
    assert(!strcmp(panel[4] + 1, "Kasse") && !strcmp(panel[5] + 15, "190"));
    puts("Investigation: navigation, input edges, floor selection and kiosk loot passed");
}
