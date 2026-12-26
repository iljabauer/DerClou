// Host VDP/input double. Compile via check.py; include the survey once here.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "panel.h"

#define INVESTIGATE_HOST
enum { FALSE, TRUE, TILE_USER_INDEX = 16, FONT_LEN = 96, BG_A = 0, BG_B = 1 };
#define SPRITE_SIZE(w,h) ((((w)-1)<<2)|((h)-1))
#define TILE_ATTR_FULL(p,a,b,c,i) ((p) << 13 | (i))
#define VDP_setEnable(v) (enabled = (v))
#define VDP_setVerticalScroll(...) ((void)0)
#define VDP_setHorizontalScroll(...) ((void)0)
#define VDP_clearPlane(...) ((void)0)
#define VDP_clearSprites() memset(cache, 0, sizeof(cache))
#define VDP_setSpriteLink(i,v) (cache[i].link = (v))
#define VDP_updateSprites(n,m) uploadSprites(n)
#define PAL_setPalette(p,d,m) assert(sizeof(d) == 32)
#define PAL_setColors(p,d,n,m) do { assert(sizeof(d) == (n)*2); memcpy(palette+(p), d, (n)*2); } while (0)
#define VDP_loadTileData(d,t,n,m) loadTiles((const uint16_t *)(d),t,n)
#define VDP_setTileMapDataRect(p,d,x,y,w,h,wm,m) checkMap(p,d,w,h)
#define audioPlay(...) ((void)0)
#define audioClick(...) ((void)0)
#define uintToStr(n,b,p) snprintf(b,sizeof(b),"%lu",(unsigned long)(n))

static int enabled, frames;
static uint16_t palette[64];
static unsigned maps[2], spriteBytes;
static struct Sprite { int x, y, tile, link, w, h; } cache[64], sat[64];
static const uint16_t *bank;
static int maxSprites, maxLine, maxPixels;
static void loadTiles(const uint16_t *data, int first, int count);
static char panel[8][41];
enum { END_INPUT = 2048 }; // 256 is Z on the six-button pad.
static const unsigned *script;
static void uploadSprites(unsigned count);
static void checkMap(int plane, const uint16_t *map, int w, int h);
static void VDP_setSpriteFull(int i, int x, int y, int size, int tile, int link);
#include "../src/investigate.c"

static void loadTiles(const uint16_t *data, int first, int count)
{
    assert(data && first >= ART && first + count <= FONT);
    if (first == TRACES)
    {
        bank = data;
        if (bank == lightTiles || bank == dangerTiles) assert(count == 35);
        else assert(bank == (const uint16_t *)traces && count == 48);
    }
}

static void checkMap(int plane, const uint16_t *map, int w, int h)
{
    assert(w == 40 && h == 20);
    ++maps[plane];
    for (int i = 0; i < w * h; ++i)
        if (map[i])
        {
            unsigned tile = map[i] & 2047, ink = map[i] >> 13;
            if (map == overlay) assert(tile >= ART && tile < CURSOR && ink == 2);
            else if (plane == BG_A) assert(tile >= TRACES && tile < FONT && ink == GOLD);
            else assert(tile >= ART && tile < CURSOR && (ink == 0 || ink == 3));
        }
}

static void VDP_setSpriteFull(int i, int x, int y, int size, int tile, int link)
{
    int w = (size >> 2) + 1, h = (size & 3) + 1;
    assert(i < 64 && link == i + 1 && x > -8*w && x < 320 && y > -8*h && y < 160);
    assert(w <= 4 && h <= 4);
    int ink = tile >> 13;
    tile &= 2047;
    if (ink == PAPER) assert(tile >= ART && tile + w*h <= CURSOR);
    else assert(ink == GOLD && tile >= CURSOR && tile + w*h <= (tile < TRACES ? TRACES : TRACES + 35));
    cache[i] = (struct Sprite){x, y, tile, link, w, h};
}

static void uploadSprites(unsigned count)
{
    assert(count > 0 && count <= 64);
    spriteBytes += count * 8;
    memcpy(sat, cache, count * sizeof(*sat));
    unsigned n = 0;
    int lines[224] = {0}, pixels[224] = {0};
    int link = 0;
    do
    {
        assert(link >= 0 && link < 64 && ++n <= 64);
        if (plan.view.job && plan.count)
        {
            const struct Sprite *a = &sat[link];
            for (int r = a->y; r < a->y + 8*a->h; ++r)
                if (r >= 0)
                {
                    // H40 counts the entire sprite, even behind the HUD.
                    ++lines[r];
                    pixels[r] += 8*a->w;
                    assert(lines[r] <= 20 && pixels[r] <= 320);
                    if (lines[r] > maxLine) maxLine = lines[r];
                    if (pixels[r] > maxPixels) maxPixels = pixels[r];
                }
        }
        link = sat[link].link;
    } while (link);
    if ((int)n > maxSprites && plan.view.job) maxSprites = n;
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
    assert(script && *script < END_INPUT);
    return *script++;
}

// Partial knowledge can only remove pins. An overlay replaces the targets
// with at most one controller. Reserve the cursor even on off-center rows.
static void surveyBudget(void)
{
    unsigned peak = 0, line = 0;
    Survey s = {0};
    for (unsigned b = 0; b < buildingCount(); ++b)
        for (unsigned f = 0; f < buildingAt(b)->floorCount; ++f)
        {
            assert(openFloor(&s, b, f));
            for (int x = 0; x < 640; x += 8)
                for (int y = 0; y < 256; y += 8)
                {
                    s.left = camera(x, s.minX, s.maxX, COLS);
                    s.top = camera(y, s.minY, s.maxY, ROWS);
                    s.x = x;
                    s.y = y;
                    drawMarkers(&s);
                    unsigned rows[168] = {0}, n = 1;
                    for (int i = sat[0].link; i; i = sat[i].link)
                    {
                        ++n;
                        for (int r = sat[i].y; r < sat[i].y + 8; ++r)
                            if (r >= 0 && ++rows[r] + 1 > line) line = rows[r] + 1;
                    }
                    if (n > peak) peak = n;
                }
        }
    assert(peak < MAX_MARKS && line <= 20);
    printf("Survey: peak SAT %u, <=%u sprites / %u px per line including cursor\n",
           peak, line, line * 8 + 8);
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
    assert(*script == END_INPUT && !enabled);
}

static void navigation(void)
{
    const unsigned prev = PAD_LEFT | PAD_A;
    // Holding the chord must not pan or skip over the cash register.
    run(0, (unsigned[]){0, prev, prev, PAD_LEFT, PAD_B, END_INPUT});
    assert(frames == 2 && !strcmp(panel[4] + 1, "Kasse"));
    assert(strstr(panel[3] + 1, "Ziel 2/3") && strstr(panel[3] + 1, "Links+A"));
    assert(strstr(panel[7] + 12, "Links+Start"));
    run(0, (unsigned[]){0, PAD_LEFT, prev, PAD_LEFT, prev, PAD_LEFT, prev, PAD_B, END_INPUT});
    assert(frames == 5 && strstr(panel[3] + 1, "Ziel 3/3"));
    // Pan down from the register onto the unmarked counter between targets.
    run(509000, (unsigned[]){0, prev, PAD_DOWN, PAD_B, END_INPUT});
    assert(!strcmp(panel[4] + 1, "Tresen") && strstr(panel[3] + 1, "Ziel -/3"));
    assert(strstr(panel[3] + 1, "Links+A") && !strstr(panel[6] + 1, "Start"));
    run(509000, (unsigned[]){0, prev, PAD_DOWN, prev, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel 1/3"));
    run(509000, (unsigned[]){0, prev, PAD_DOWN, PAD_A, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel 2/3"));
    // Empty space south of the entrance has no object to cycle from.
    run(509000, (unsigned[]){0, PAD_DOWN, 0, PAD_DOWN, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel -/3"));
    run(509000, (unsigned[]){0, PAD_DOWN, 0, PAD_DOWN, prev, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel 3/3"));
    run(509000, (unsigned[]){0, PAD_DOWN, 0, PAD_DOWN, PAD_A, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel 1/3"));
}

static void look(unsigned long id, unsigned knowledge, const unsigned *keys)
{
    script = keys;
    frames = 0;
    investigateInterior(id, knowledge);
    assert(*script == END_INPUT && !enabled);
}

static void interior(void)
{
    const unsigned prev = PAD_LEFT | PAD_A;
    look(0, 0, (unsigned[]){END_INPUT});
    assert(!frames);
    look(509999, 255, (unsigned[]){END_INPUT});
    assert(!frames);

    // AUNTETA0: 83 objects. The first accessible door is #29. The
    // register is #77 in relation order, despite being drawn before doors.
    look(509001, 89, (unsigned[]){0, PAD_A, PAD_RIGHT, prev, PAD_B, END_INPUT});
    assert(!strcmp(panel[1] + 29, "28") && !strcmp(panel[4] + 1, cantLook[0]));
    assert(!panel[2][1] && !strcmp(panel[5] + 1, cantLook[1]));
    look(509001, 128, (unsigned[]){0, PAD_START, PAD_A, 0, prev, PAD_B, END_INPUT});
    assert(frames == 3 && !strcmp(panel[0] + 4, "Tante Emma Laden"));
    assert(!strcmp(panel[1] + 29, "41") && strstr(panel[3] + 1, "Ziel 1/1 "));
    assert(!strcmp(panel[4] + 1, "Holzt" UE "r") && !panel[5][1]);
    assert(!strncmp(panel[2] + 29, "89 ", 3) && !strcmp(panel[2] + 36, "157"));
    look(509001, 236, (unsigned[]){0, prev, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel 12/12 ") && strcmp(panel[4] + 1, "Kasse"));
    look(509001, 237, (unsigned[]){0, prev, PAD_B, END_INPUT});
    assert(strstr(panel[3] + 1, "Ziel 13/13 ") && !strcmp(panel[4] + 1, "Kasse"));
    assert(!strcmp(panel[5] + 15, "128"));
    look(509001, 255, (unsigned[]){0, prev, 0, prev, PAD_B, END_INPUT});
    assert(!strcmp(panel[1] + 29, "83") && strstr(panel[3] + 1, "Ziel 18/19 "));
    assert(!strcmp(panel[4] + 1, "Spiegel")); // Accessible, no symbol.
    look(509019, 128, (unsigned[]){0, PAD_C, 0, PAD_C, PAD_B, END_INPUT});
    assert(panel[0][36] == '3' && !strcmp(panel[1] + 29, "114"));
    assert(!panel[2][1] && !strcmp(panel[4] + 1, cantLook[0]));

    Survey s = {.interior = 1, .knowledge = 128};
    assert(openFloor(&s, 1, 0));
    drawSurvey(&s);
    assert(s.selected == 28 && sat[0].link == 1 && !sat[1].link);
    assert(sat[1].tile == CURSOR + 3 + ENTRY);
    s.x = 121; s.y = 129; // On the hidden register.
    moveCursor(&s, 0);
    drawSurvey(&s);
    assert(s.selected == -1 && !panel[4][1] && !panel[5][1]);
    s.knowledge = 255;
    assert(openFloor(&s, 1, 0));
    s.x = 121; s.y = 129;
    moveCursor(&s, 0);
    drawSurvey(&s);
    assert(s.selected == 76 && !strcmp(panel[5] + 15, "128"));

    // Tower: no floor lighting, guard sprites, guard count or nearby
    // microphone limit until LOOK can inspect an object.
    s.knowledge = 0;
    assert(openFloor(&s, 18, 0));
    s.x = 103; s.y = 35;
    assert(buildingMicroLimit(s.floor, s.x, s.y) == 15);
    maps[BG_B] = 0;
    drawSurvey(&s);
    assert(!maps[BG_B] && !sat[0].link && !s.guards && !panel[2][1]);
    for (unsigned i = 0; i < ROWS * COLS; ++i) assert(!overlay[i]);
    s.knowledge = 2; // The first object is accessible, the microphone is #6.
    assert(openFloor(&s, 18, 0));
    s.x = 103; s.y = 35;
    moveCursor(&s, 0);
    drawSurvey(&s);
    assert(!maps[BG_B] && s.selected == -1 && !panel[5][1]);
    assert(s.guards == 2 && panel[2][8] == '2');
    assert(sat[0].link && sat[1].tile == CURSOR + 3 + GUARD);
}

static void interiorAll(void)
{
    unsigned objects = 0, targets = 0;
    Survey s = {.interior = 1};
    for (unsigned b = 0; b < buildingCount(); ++b)
        for (unsigned f = 0; f < buildingAt(b)->floorCount; ++f)
        {
            for (int k = 0; k <= 255; ++k)
            {
                s.knowledge = k;
                assert(openFloor(&s, b, f));
                assert(s.known == s.floor->objectCount * k / 255);
                int first = -1;
                unsigned char seen[MAX_OBJECTS] = {0};
                for (unsigned i = 0; i < s.floor->objectCount; ++i)
                {
                    unsigned j = drawIndex(&s, i);
                    assert(j < s.floor->objectCount && !seen[j]++);
                    if (i >= s.known) assert(features[j] == OMIT_OBJECT && !symbols[j]);
                    else
                    {
                        assert(!(features[j] & OMIT_OBJECT));
                        if (!targetAt(&s, i)) assert(!symbols[j]);
                        else if (first < 0) first = i;
                    }
                }
                assert(s.selected == first);
                if (first < 0) assert(!s.guards);
            }
            objects += s.known;
            int first = s.selected;
            assert(first >= 0);
            do
            {
                drawSurvey(&s);
                assert(panel[4][1]);
                ++targets;
                cycleTarget(&s, 1);
            } while (s.selected != first);
        }
    assert(objects == 7768 && targets == 1467);
    printf("LOOK: 256 knowledge levels on 38 floors, %u objects and %u accessible targets\n", objects, targets);
}

static unsigned painted(void)
{
    unsigned n = 0;
    for (unsigned i = 0; i < ROWS * COLS; ++i) n += ground[i] != 0;
    return n;
}

static void networks(void)
{
    // At 89 the first door is still unknown. No detail or overlay input
    // should expose a target or patrol (including while on a blank cell).
    look(509001, 89, (unsigned[]){0, PAD_Z, PAD_Y, PAD_X, PAD_B, END_INPUT});
    assert(frames == 1 && !panel[6][1]);
    look(509018, 0, (unsigned[]){0, PAD_X, PAD_Y, PAD_Z, PAD_B, END_INPUT});
    assert(frames == 1 && !sat[0].link);
    look(509000, 255, (unsigned[]){0, PAD_A, PAD_Z, PAD_RIGHT, PAD_LEFT, PAD_B, 0, PAD_B, END_INPUT});
    assert(frames == 6 && !strcmp(panel[4] + 1, "Wertschrank"));

    Survey s = {.interior = 1, .knowledge = 128};
    assert(openFloor(&s, 7, 0) && s.known == 103 && s.networks == 1);
    nextNetwork(&s);
    drawSurvey(&s);
    // Villa #6 has four links: #73 is visible, #200/201/203 are unknown.
    assert(s.layer == ALARM_LINES && s.source == 5 && s.links == 1 && painted());
    int start = s.left;
    s.x = 630;
    moveCursor(&s, 0);
    drawSurvey(&s);
    assert(s.left != start && s.source == 5 && s.links == 1);
    nextNetwork(&s);
    drawSurvey(&s);
    assert(!s.layer && !painted());
    s.knowledge = 255;
    assert(openFloor(&s, 7, 0) && s.networks == 2);
    nextNetwork(&s);
    drawSurvey(&s);
    assert(s.links == 4 && painted());
    nextNetwork(&s);
    drawSurvey(&s);
    assert(s.source == 203 && s.links == 1);
    assert(openFloor(&s, 7, 1));
    drawSurvey(&s);
    assert(!s.layer && !painted() && s.selected == 0);
    nextNetwork(&s);
    drawSurvey(&s);
    assert(s.source == 1 && s.links == 5 && painted());

    // The Tower's second floor starts with five power panels, then alarms.
    assert(openFloor(&s, 18, 1));
    for (unsigned i = 0; i < 8; ++i)
    {
        nextNetwork(&s);
        drawSurvey(&s);
        assert(s.layer == (i < 5 ? POWER_LINES : ALARM_LINES));
        assert(s.links == (i == 3 ? 2 : 1) && painted());
    }
    // UK museum, 508502 is on start slot 5; do not draw a pin at (7,7).
    assert(openFloor(&s, 13, 1) && s.floor->guardMask == 4);
    s.x = 563;
    s.y = 50;
    setLayer(&s, ROUTES, -1);
    drawSurvey(&s);
    assert(sat[1].tile == CURSOR + 3 + GUARD && !sat[1].link);
    assert(sat[1].x + s.left * 8 + 4 == 563 && sat[1].y + s.top * 8 + 4 == 50);
    assert(painted());
    puts("Maps: hidden links, floor changes, controller cycling, patrols and guard 508502 passed");
}

// Emit the actual viewport tiles for comparison with the SDL grdDraw log.
// The two 20-row viewports overlap by eight rows, checked independently.
static void traceRoutes(Survey *s)
{
    setLayer(s, ROUTES, -1);
    for (s->top = 0; s->top <= 12; s->top += 12)
        for (s->left = 0; s->left <= 40; s->left += 40)
        {
            drawLines(s);
            for (int i = 0; i < ROWS * COLS; ++i)
                if (ground[i])
                {
                    int mask = (ground[i] & 2047) - TRACES - 32;
                    assert(mask > 0 && mask < 16);
                    printf("cell %d %d %d\n", s->left + i % COLS, s->top + i / COLS, mask);
                }
        }
}

static void mapData(int trace)
{
    unsigned items = 0, edges = 0, panels = 0;
    Survey s = {.interior = 1};
    for (unsigned b = 0; b < buildingCount(); ++b)
        for (unsigned f = 0; f < buildingAt(b)->floorCount; ++f)
        {
            s.knowledge = 128;
            assert(openFloor(&s, b, f));
            const BuildingFloor *floor = s.floor;
            if (trace)
            {
                printf("floor %u\n", floor->id);
                for (int i = 0; i < s.known; ++i)
                    printf("visible %u\n", floor->base + buildingObject(floor, drawIndex(&s, i))->offset);
            }
            s.knowledge = 255;
            assert(openFloor(&s, b, f));
            for (int i = 0; i < s.known; ++i)
            {
                if (!targetAt(&s, i)) continue;
                focus(&s, i);
                const BuildingObject *o = buildingObject(floor, drawIndex(&s, i));
                if (trace) printf("object %u %u\n", floor->base + o->offset, o->chained);
                unsigned total;
                s.page = 1;
                do
                {
                    const BuildingLink *link = contents(&s, s.page, &total);
                    drawSurvey(&s);
                    if (!total) { assert(!strcmp(panel[3] + 1, "Keine Beute")); break; }
                    assert(link && panel[3][1] && panel[4][7] && panel[5][9] && panel[5][27]);
                    if (trace) printf("loot %u %s %s %s\n", link->target,
                                      panel[4] + 7, panel[5] + 9, panel[5] + 27);
                    ++items;
                } while (++s.page <= total);
                s.page = 0;
                if (!controller(&s, i)) continue;
                setLayer(&s, controller(&s, i), i);
                drawSurvey(&s);
                ++panels;
                unsigned links = 0;
                for (unsigned k = 0; k < floor->linkCount; ++k)
                {
                    const BuildingObject *target = linked(&s, o, k);
                    if (!target) continue;
                    if (trace) printf("link %u %u\n", floor->base + o->offset, floor->base + target->offset);
                    ++links;
                }
                assert(s.links == links);
                edges += links;
            }
            if (trace) traceRoutes(&s);
        }
    assert(items == 405 && edges == 341);
    if (!trace) printf("Details: %u contents, %u control panels, %u outgoing links\n", items, panels, edges);
}

static void karate(void)
{
    uint16_t x[] = {118, 100}, y[] = {228, 232};
    assert(floorBegin(509005) && floorDraw(508011, x, y, 2, 1, 2, NULL));
    script = (unsigned[]){PAD_C, END_INPUT};
    spriteBytes = 0;
    assert(floorKarateOpa() == PAD_C && *script == END_INPUT);
    assert(!plan.view.left && !plan.view.top && plan.view.room == -1);
    for (unsigned i = 0; i < ROWS * COLS; ++i)
        assert((ground[i] & 2047) < CURSOR - 80 && (overlay[i] & 2047) < CURSOR - 80);
    assert(spriteBytes == (1 + 6) * 8 && sizeof karateTiles == 80 * 32 && sizeof karatePalette <= 13 * 2);
    assert(!memcmp(palette + 16 * PAPER + 3, karatePalette, sizeof karatePalette));
    for (int i = 0; i < 6; ++i)
    {
        assert(sat[i].link == (i == 5 ? 0 : i + 1));
        assert(sat[i].x == 20 + 32 * (i % 3) && sat[i].y == 61 + 32 * (i / 3));
        assert(sat[i].tile == CURSOR - 80 + 40 * (i / 3) + 16 * (i % 3));
        assert(sat[i].w == (i % 3 == 2 ? 2 : 4) && sat[i].h == 4);
    }
    floorEnd();
    puts("Seniorenheim: picture 217, six sprites, 80 borrowed tiles, palette and viewport passed");
}

static void escapePictures(void)
{
    unsigned input[283] = {0};
    unsigned floors = 0;
    for (unsigned b = 0; b < buildingCount(); ++b)
        for (unsigned f = 0; f < buildingAt(b)->floorCount; ++f, ++floors)
        {
            const BuildingFloor *floor = buildingFloor(buildingAt(b), f);
            uint16_t x = floor->startX[0], y = floor->startY[0];
            assert(floors == buildingAt(b)->firstFloor + f);
            for (unsigned slot = 0; slot < 3; ++slot)
            {
                unsigned t = actionSlots[3*floors + slot];
                assert(ART + t + 80 <= CURSOR);
                if (slot) assert(t + 80 <= actionSlots[3*floors + slot-1]);
            }
            for (unsigned hz = 50; hz <= 60; hz += 10)
                for (unsigned mode = 0; mode < 4; ++mode)
                {
                    assert(floorBegin(buildingAt(b)->id));
                    assert(floorDraw(floor->id, &x, &y, 1, 0, 1, NULL));
                    spriteBytes = 0;
                    script = input;
                    floorEscape(floor->id, NULL, mode & 1, mode & 2, hz);
                    unsigned count = (mode & 1 ? 2 : 0) + (mode & 2 ? 1 : 0);
                    unsigned ticks = (mode & 1 ? 160 : 0) + (mode & 2 ? 120 : 0);
                    assert(script == input + (ticks*hz + 59)/60 + (count ? 2 : 0));
                    assert(spriteBytes == (count ? 8*(2 + 3*count*(count+1)) : 0));
                    if (count)
                    {
                        assert(!sat[0].link && !sat[0].tile);
                        assert(!memcmp(palette + 16 * PAPER + 3, roomInk, sizeof roomInk));
                        for (unsigned i = 0; i < ROWS * COLS; ++i)
                            for (unsigned j = 0; j < count; ++j)
                            {
                                unsigned t = ART + actionSlots[3*floors + j];
                                assert((ground[i] & 2047) - t >= 80);
                                assert((overlay[i] & 2047) - t >= 80);
                            }
                        assert(floorDraw(floor->id, &x, &y, 1, 0, 1, NULL));
                        assert(sat[0].tile == CURSOR);
                    }
                    floorEnd();
                }
        }
    assert(floors == 38);
    puts("ACTION: 38 floors x 4 outcomes x 50/60 Hz, tile slots, waits, cleanup and redraw OK");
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
    // Sample the colored center of each pin, including the actual palette
    // upload. The moving actors share these patterns with the idle editor.
    for (int i = 1; i <= 8; ++i)
    {
        assert(sat[i].tile == CURSOR + 3 + (i <= 4 ? BURGLAR : GUARD));
        unsigned ink = (marks[sat[i].tile - CURSOR][1] >> 16) & 15;
        assert(palette[16 * GOLD + ink] == (i <= 4 ? 0xee6 : 0xe8c));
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

static unsigned bagFrame(const JobBag *bags, uint32_t area, uint16_t x, uint16_t y)
{
    maps[BG_A] = maps[BG_B] = spriteBytes = 0;
    if (bags) floorBags(bags);
    assert(floorDraw(area, &x, &y, 1, 0, 1, NULL));
    assert(spriteBytes <= 64 * 8 && maps[BG_A] <= 1 && maps[BG_B] <= 1);
    return spriteBytes;
}

static void droppedBags(void)
{
    const int first = 1 + FLOOR_ACTORS;
    JobBag bags[JOB_BAGS] = {0};
    JobBag *cash = &bags[JOB_BAGS - 1];
    assert(floorBegin(509000));
    unsigned baseline = bagFrame(bags, 508001, 100, 100);
    struct Sprite target = sat[first];
    assert(baseline > first * 8u && sat[1].link == first);

    // Drop and recover without moving. Only a completed transfer changes
    // visibility; an occupied slot stays visible during a pickup.
    *cash = (JobBag){508001, 100, 100, 0, 1};
    assert(!bagFrame(bags, 508001, 100, 100));
    cash->loot = 9602;
    cash->busy = 0;
    assert(bagFrame(bags, 508001, 100, 100) == baseline + 8);
    assert(!maps[BG_A] && !maps[BG_B]);
    assert(sat[first].tile == CURSOR + 3 + CACHE && sat[first].link == first + 1);
    assert(sat[first].x == sat[1].x && sat[first].y == sat[1].y + 5);
    assert(sat[first + 1].tile == target.tile);
    cash->busy = 1;
    assert(!bagFrame(bags, 508001, 100, 100));
    cash->loot = cash->busy = 0;
    assert(bagFrame(bags, 508001, 100, 100) == baseline);
    assert(!maps[BG_A] && !maps[BG_B]);
    assert(sat[first].tile == target.tile && sat[first].x == target.x && sat[first].y == target.y);

    // Actor-only DMA stays at two sprites, with or without a cached drop.
    assert(bagFrame(bags, 508001, 102, 100) == 16);
    cash->loot = 9602;
    assert(bagFrame(bags, 508001, 102, 100) == baseline + 8);
    cash->x += 12;
    assert(bagFrame(bags, 508001, 102, 100) == baseline + 8);
    assert(bagFrame(bags, 508001, 104, 100) == 16);
    assert(sat[first].x == sat[1].x + 8);
    assert(bagFrame(NULL, 508001, 104, 100) == baseline); // One draw only.
    assert(!bagFrame(NULL, 508001, 104, 100));
    floorEnd();

    const BuildingDef *tower = buildingFind(509018);
    uint32_t lower = buildingFloor(tower, 0)->id, upper = buildingFloor(tower, 1)->id;
    assert(floorBegin(tower->id));
    for (unsigned i = 0; i < JOB_BAGS; ++i)
        bags[i] = (JobBag){upper, 100 + 10 * i, 100, 9600 + i, 0};
    assert(bagFrame(bags, lower, 100, 100));
    bags[0].y += 8;
    assert(!bagFrame(bags, lower, 100, 100));
    unsigned far = bagFrame(NULL, upper, 620, 236);
    unsigned near = bagFrame(bags, upper, 100, 100);
    for (int i = 0; i < JOB_BAGS; ++i)
    {
        assert(sat[first + i].tile == CURSOR + 3 + CACHE);
        assert(sat[first + i].x == sat[1].x + 10 * i);
        assert(sat[first + i].y == sat[1].y + (i ? 5 : 13));
    }
    assert(bagFrame(bags, upper, 620, 236) == far);
    assert(bagFrame(bags, upper, 100, 100) == near);
    assert(bagFrame(bags, lower, 100, 100));
    assert(!bagFrame(NULL, lower, 100, 100));
    floorEnd();
    puts("Planning: bag drops, recovery, cached walking and floor changes passed");
}

// Any combination of frozen or advancing paths, even at unrelated phases.
// Ignore vertical clipping; test every possible horizontal tile origin.
static int worstPieces, worstLine, worstExtra;
static void beamBudget(const BuildingDef *b, unsigned level)
{
    int pieces = 0;
    for (unsigned i = 0; i < b->spotCount; ++i)
    {
        const BuildingSpot *s = buildingSpot(b, i);
        if (s->floor == level && s->count) pieces += s->size == 48 ? 4 : 1;
    }
    if (pieces > worstPieces) worstPieces = pieces;
    assert(1 + FLOOR_ACTORS + pieces + JOB_BAGS <= MAX_MARKS && MAX_MARKS <= 80);
    for (int left = -320; left <= 640; left += 8)
        for (int y = 0; y < 256 + 48; ++y)
        {
            int n = 0, extra = 0;
            for (unsigned i = 0; i < b->spotCount; ++i)
            {
                const BuildingSpot *s = buildingSpot(b, i);
                if (s->floor != level) continue;
                for (unsigned j = 0; j < s->count; ++j)
                {
                    const BuildingPoint *p = buildingPoint(s, j);
                    int x = p->x + 10, top = p->y + 10, width = s->size - 8;
                    if (x + width <= left || x >= left + 320 || y < top || y >= top + width) continue;
                    int cols = width > 32 ? 2 : 1;
                    n += cols;
                    extra += width - 8*cols;
                    break;
                }
            }
            if (n > worstLine) worstLine = n;
            if (extra > worstExtra) worstExtra = extra;
            assert(n + FLOOR_ACTORS + 1 <= 20 && 20*8 + 8 + extra <= 320);
        }
}

// Reconstruct the visible pixels from the uploaded SAT and the actual
// column-major tile bank. Ignore occlusion by the cursor and actor pins.
static int beamPixels(const BuildingPoint *p, const BuildingSpot *s)
{
    int seen = 0, side = s->size - 9;
    int left = p->x + 10 - 8*plan.view.left, top = p->y + 10 - 8*plan.view.top;
    uint8_t image[40][40] = {{0}};
    for (int k = sat[0].link; k; k = sat[k].link)
    {
        const struct Sprite *a = &sat[k];
        if (a->tile < TRACES) continue;
        for (int y = 0; y < a->h*8; ++y)
            for (int x = 0; x < a->w*8; ++x)
            {
                int tile = a->tile - TRACES + x/8*a->h + y/8;
                uint16_t word = bank[16*tile + 2*(y%8) + (x%8)/4];
                int c = (word >> (12 - 4*(x%4))) & 15;
                if (!c) continue;
                int u = x + a->x - left, v = y + a->y - top;
                assert(u >= 0 && u < side && v >= 0 && v < side && !image[v][u]);
                image[v][u] = c;
            }
    }
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
        {
            if ((unsigned)(left+x) >= 320 || (unsigned)(top+y) >= 160) continue;
            int c = image[y][x];
            if (c) ++seen;
            int edge = !x || !y || x == side-1 || y == side-1;
            if (s->contact) assert(edge ? c == 7 : (!c || c == 6));
            else assert(edge ? c == ((x+y)%4 == 3 ? 0 : 4) : (!c || c == 4));
        }
    return seen;
}

static void beamFrame(Job *j, unsigned level, int x, int y)
{
    const BuildingFloor *f = buildingFloor(j->building, level);
    uint16_t xs[8], ys[8];
    for (unsigned i = 0; i < 8; ++i)
    {
        xs[i] = bound(x, 632);
        ys[i] = bound(y, 248);
        j->bags[i] = (JobBag){f->id, xs[i], bound(y-5, 243), 9600+i, 0};
    }
    maps[BG_A] = maps[BG_B] = spriteBytes = 0;
    floorBags(j->bags);
    floorSpots(j);
    assert(floorDraw(f->id, xs, ys, 8, 0, 4, NULL));
    assert(maps[BG_A] <= 1 && maps[BG_B] <= 1 && spriteBytes <= 512);
}

static void spotlights(void)
{
    unsigned buildings = 0, paths = 0, points = 0, empty = 0, orphan = 0, visible = 0, dangerous = 0;
    for (unsigned b = 0; b < buildingCount(); ++b)
    {
        const BuildingDef *def = buildingAt(b);
        if (!def->spotCount) continue;
        ++buildings;
        Job j = {.building = def};
        assert(floorBegin(def->id));
        for (unsigned f = 0; f < def->floorCount; ++f)
        {
            beamBudget(def, f);
            // Dense simultaneous phases, camera seams, actors and bags stacked.
            for (unsigned step = 0; step < 16; ++step)
            {
                for (unsigned i = 0; i < def->spotCount; ++i)
                {
                    const BuildingSpot *s = buildingSpot(def, i);
                    j.spotPhase[i] = s->count ? step % s->count : 0;
                }
                for (int x = 0; x < 640; x += 32)
                    for (int y = 0; y < 256; y += 16) beamFrame(&j, f, x, y);
            }
        }
        memset(j.spotPhase, 128, sizeof(j.spotPhase));
        for (unsigned i = 0; i < def->spotCount; ++i)
        {
            const BuildingSpot *s = buildingSpot(def, i);
            ++paths;
            points += s->count;
            if (!s->count || s->floor == 255)
            {
                if (!s->count) ++empty;
                else ++orphan;
                j.spotPhase[i] = 0;
                for (unsigned f = 0; f < def->floorCount; ++f)
                {
                    beamFrame(&j, f, 300, 128);
                    assert(!plan.lit[i]);
                }
                j.spotPhase[i] = 128;
                continue;
            }
            dangerous += s->contact;
            assert(bank == (s->contact ? dangerTiles : lightTiles));
            for (unsigned k = 0; k < s->count; ++k)
            {
                const BuildingPoint *p = buildingPoint(s, k);
                j.spotPhase[i] = k;
                beamFrame(&j, s->floor, p->x, p->y);
                assert(beamPixels(p, s) > 0);
                ++visible;
                beamFrame(&j, s->floor, p->x, p->y);
                assert(!spriteBytes && !maps[BG_A] && !maps[BG_B]);
                j.spotPhase[i] |= 128;
                beamFrame(&j, s->floor, p->x, p->y);
                assert(spriteBytes && !maps[BG_A] && !maps[BG_B]);
                for (int id = sat[0].link; id; id = sat[id].link) assert(sat[id].tile < TRACES);
            }
        }
        floorEnd();
    }
    assert(buildings == 12 && paths == 115 && points == 220 && orphan == 5 && empty == 1);
    assert(visible == 212 && dangerous == 31);
    printf("Beams: %u buildings, %u paths (%u orphan, %u empty), %u/%u points visible, %u dangerous paths\n",
           buildings, paths, orphan, empty, visible, points, dangerous);
    printf("Beams: <=%d pieces/floor, %d/line, +%d px; stressed SAT %d, line %d sprites / %d px; VRAM %d/1536 tiles\n",
           worstPieces, worstLine, worstExtra, maxSprites, maxLine, maxPixels, FONT + HUD_TILES + FONT_LEN);
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--trace")) { mapData(1); return 0; }
    surveyBudget();
    surveyAll();
    interior();
    interiorAll();
    networks();
    mapData(0);
    planning();
    karate();
    escapePictures();
    droppedBags();
    spotlights();
    run(509999, (unsigned[]){END_INPUT});
    assert(!frames);
    run(0, (unsigned[]){PAD_START, PAD_START, 0, PAD_START, 0, PAD_RIGHT, PAD_B, END_INPUT});
    assert(frames == 3 && !strcmp(panel[0] + 4, "Tante Emma Laden"));
    run(0, (unsigned[]){0, PAD_LEFT | PAD_START, PAD_B, END_INPUT});
    assert(!strcmp(panel[0] + 4, "Bulstrode Chemestry Ltd"));
    run(509019, (unsigned[]){0, PAD_C, 0, PAD_C, 0, PAD_START, PAD_B, END_INPUT});
    assert(frames == 3 && !strcmp(panel[0] + 4, "Starford Kaserne") && panel[0][36] == '3');
    run(509000, (unsigned[]){0, PAD_A, 0, PAD_A, PAD_B, END_INPUT});
    assert(!strcmp(panel[4] + 1, "Kasse") && !strcmp(panel[5] + 15, "190"));
    navigation();
    puts("Investigation: navigation, input edges, floor selection and kiosk loot passed");
}
