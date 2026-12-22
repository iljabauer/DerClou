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
#define VDP_clearSprites() memset(cache, 0, sizeof(cache))
#define VDP_setSpriteLink(i,v) (cache[i].link = (v))
#define VDP_updateSprites(n,m) uploadSprites(n)
#define PAL_setPalette(p,d,m) assert(sizeof(d) == 32)
#define PAL_setColors(p,d,n,m) assert(sizeof(d) == (n)*2)
#define VDP_loadTileData(d,t,n,m) assert((d) != NULL && (t) + (n) <= 1440)
#define VDP_setTileMapDataRect(p,d,x,y,w,h,wm,m) checkMap(p,d,w,h)
#define audioPlay(...) ((void)0)
#define audioClick(...) ((void)0)
#define uintToStr(n,b,p) snprintf(b,sizeof(b),"%lu",(unsigned long)(n))

static int enabled, frames;
static unsigned maps[2], spriteBytes;
static struct Sprite { int x, y, tile, link; } cache[64], sat[64];
static char panel[8][41];
static const unsigned *script;
static void uploadSprites(unsigned count);
static void checkMap(int plane, const uint16_t *map, int w, int h);
static void VDP_setSpriteFull(int i, int x, int y, int size, int tile, int link);
#include "../src/investigate.c"

static void checkMap(int plane, const uint16_t *map, int w, int h)
{
    assert(w == 40 && h == 20);
    ++maps[plane];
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
    cache[i] = (struct Sprite){x, y, tile & 2047, link};
}

static void uploadSprites(unsigned count)
{
    assert(count > 0 && count <= 64);
    spriteBytes += count * 8;
    memcpy(sat, cache, count * sizeof(*sat));
    unsigned n = 0;
    int link = 0;
    do
    {
        assert(link >= 0 && link < 64 && ++n <= 64);
        link = sat[link].link;
    } while (link);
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
            int order[MAX_OBJECTS], n = 0, first = -1;
            for (int i = 0; i < s.floor->objectCount; ++i)
            {
                if (!symbols[i]) continue;
                if (i == s.selected) first = n;
                order[n++] = i;
            }
            assert(first >= 0);
            for (int step = 1; step >= -1; step -= 2)
            {
                s.browse = step < 0;
                for (int j = 0; j < n; ++j)
                {
                    int k = (first + n + step * j) % n;
                    assert(s.selected == order[k]);
                    drawSurvey(&s);
                    char text[40];
                    snprintf(text, sizeof(text), "Ziel %d/%d ", k + 1, n);
                    assert(!strncmp(panel[3] + 1, text, strlen(text)));
                    assert(s.x >= 8 * s.left && s.x < 8 * s.left + 320);
                    assert(s.y >= 8 * s.top && s.y < 8 * s.top + 160);
                    cycleTarget(&s, step);
                }
                assert(s.selected == order[first]);
            }
            targets += n;
            // Panning also exposes long scenery names. Check their panel bounds.
            for (int i = 0; i < s.floor->objectCount; ++i)
            {
                if (symbols[i]) continue;
                s.selected = i;
                panelClear();
                details(&s);
            }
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
    assert(floors == 38 && targets == 955);
    printf("Checked %u floors and %u targets in both directions\n", floors, targets);
}

static void run(unsigned long id, const unsigned *keys)
{
    script = keys;
    frames = 0;
    investigate(id);
    assert(*script == 256 && !enabled);
}

static void navigation(void)
{
    const unsigned prev = PAD_LEFT | PAD_A;
    // Holding the chord must not pan or skip over the cash register.
    run(0, (unsigned[]){0, prev, prev, PAD_LEFT, PAD_B, 256});
    assert(frames == 2 && !strcmp(panel[4] + 1, "Kasse"));
    assert(strstr(panel[3] + 1, "Ziel 2/3") && strstr(panel[3] + 1, "Links+A"));
    assert(strstr(panel[6] + 1, "Links+Start"));
    run(0, (unsigned[]){0, PAD_LEFT, prev, PAD_LEFT, prev, PAD_LEFT, prev, PAD_B, 256});
    assert(frames == 5 && strstr(panel[3] + 1, "Ziel 3/3"));
    // Pan down from the register onto the unmarked counter between targets.
    run(509000, (unsigned[]){0, prev, PAD_DOWN, PAD_B, 256});
    assert(!strcmp(panel[4] + 1, "Tresen") && strstr(panel[3] + 1, "Ziel -/3"));
    assert(strstr(panel[3] + 1, "Links+A") && !strstr(panel[6] + 1, "Start"));
    run(509000, (unsigned[]){0, prev, PAD_DOWN, prev, PAD_B, 256});
    assert(strstr(panel[3] + 1, "Ziel 1/3"));
    run(509000, (unsigned[]){0, prev, PAD_DOWN, PAD_A, PAD_B, 256});
    assert(strstr(panel[3] + 1, "Ziel 2/3"));
    // Empty space south of the entrance has no object to cycle from.
    run(509000, (unsigned[]){0, PAD_DOWN, 0, PAD_DOWN, PAD_B, 256});
    assert(strstr(panel[3] + 1, "Ziel -/3"));
    run(509000, (unsigned[]){0, PAD_DOWN, 0, PAD_DOWN, prev, PAD_B, 256});
    assert(strstr(panel[3] + 1, "Ziel 3/3"));
    run(509000, (unsigned[]){0, PAD_DOWN, 0, PAD_DOWN, PAD_A, PAD_B, 256});
    assert(strstr(panel[3] + 1, "Ziel 1/3"));
}

static void planning(void)
{
    uint16_t x[8] = {44, 54, 64, 74, 84, 94, 104, 114};
    uint16_t y[8] = {174, 174, 174, 174, 174, 174, 174, 174};
    uint8_t states[MAX_OBJECTS];
    const BuildingFloor *kiosk = buildingArea(508001);
    for (unsigned i = 0; i < kiosk->objectCount; ++i) states[i] = buildingObject(kiosk, i)->state;
    int door = buildingObjectIndex(kiosk, 20032), till = buildingObjectIndex(kiosk, 20039);

    assert(!floorBegin(0) && !floorBegin(509999));
    assert(floorBegin(509000));
    assert(!floorDraw(508044, x, y, 8, 2, 4, states));
    assert(!floorDraw(508001, x, y, 9, 2, 4, states));
    assert(!floorDraw(508001, x, y, 8, 8, 4, states));
    assert(!floorDraw(508001, x, y, 8, 0, 9, states));
    assert(!floorDraw(508001, NULL, y, 8, 2, 4, states));
    panelClear();
    label(0, 7, "Plan", PAPER);
    frames = maps[BG_A] = maps[BG_B] = spriteBytes = 0;
    assert(floorDraw(508001, x, y, 8, 2, 4, states) && enabled);
    assert(!frames && !strcmp(panel[7], "Plan"));
    assert(maps[BG_A] == 1 && maps[BG_B] == 1 && spriteBytes <= 512);
    assert(sat[0].tile == CURSOR && sat[0].link == 1);
    assert(sat[1].x - sat[2].x == 20 && sat[1].x == sat[0].x + 4);
    for (int i = 1; i <= 8; ++i)
    {
        assert(sat[i].tile == CURSOR + 3 + (i <= 4 ? BURGLAR : GUARD));
        assert(sat[i].link == i + 1);
    }
    int firstPin = sat[9].tile;
    uint16_t closed[ROWS * COLS];
    memcpy(closed, overlay, sizeof(closed));
    maps[BG_A] = maps[BG_B] = spriteBytes = 0;
    for (unsigned n = 0; n < 60; ++n)
    {
        states[door] ^= BUILDING_BUSY;
        assert(floorDraw(508001, x, y, 8, 2, 4, states));
    }
    assert(!maps[BG_A] && !maps[BG_B] && !spriteBytes);
    x[2] += 2;
    assert(floorDraw(508001, x, y, 8, 2, 4, states));
    assert(spriteBytes == 72 && !maps[BG_A] && !maps[BG_B]);
    assert(sat[1].x - sat[2].x == 22);
    x[2] = 0xffff;
    assert(!floorDraw(508001, x, y, 8, 2, 4, states));
    assert(floorDraw(508001, x, y, 8, 0, 4, states));
    assert(sat[7].link == 9 && sat[9].tile == firstPin);

    states[door] |= BUILDING_OPEN;
    assert(floorDraw(508001, x, y, 8, 0, 4, states));
    assert(maps[BG_A] == 1 && !maps[BG_B] && memcmp(overlay, closed, sizeof(closed)));
    states[till] |= BUILDING_OPEN;
    assert(floorDraw(508001, x, y, 8, 0, 4, states));
    assert(maps[BG_A] == 1 && !maps[BG_B]);
    assert(sat[9].tile == CURSOR + 3 + CHECKED || sat[10].tile == CURSOR + 3 + CHECKED);
    assert(floorDraw(508001, x, y, 8, 0, 4, NULL));
    assert(maps[BG_A] == 2 && !maps[BG_B] && !memcmp(overlay, closed, sizeof(closed)));
    floorEnd();
    assert(!enabled && !floorDraw(508001, x, y, 8, 0, 4, NULL));

    unsigned floors = 0;
    for (unsigned i = 0; i < buildingCount(); ++i)
    {
        const BuildingDef *job = buildingAt(i);
        assert(floorBegin(job->id));
        for (unsigned f = 0; f < job->floorCount; ++f)
        {
            const BuildingFloor *floor = buildingFloor(job, f);
            x[0] = floor->startX[0];
            y[0] = floor->startY[0];
            maps[BG_A] = maps[BG_B] = spriteBytes = 0;
            assert(floorDraw(floor->id, x, y, 1, 0, 1, NULL));
            assert(maps[BG_A] == 1 && maps[BG_B] == 1 && spriteBytes <= 512);
            assert(sat[0].x >= -8 && sat[0].x < 312 && sat[0].y >= -8 && sat[0].y < 152);
            x[0] = 620;
            y[0] = 236;
            assert(floorDraw(floor->id, x, y, 1, 0, 1, NULL));
            assert(maps[BG_A] == 2 && maps[BG_B] == 2);
            ++floors;
        }
        floorEnd();
    }
    assert(floors == 38 && !frames);
    puts("Planning: all floors, actor priority, idle/scroll DMA, live door and HUD ownership passed");
}

int main(void)
{
    surveyAll();
    planning();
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
    navigation();
    puts("Investigation: navigation, input edges, floor selection and kiosk loot passed");
}
