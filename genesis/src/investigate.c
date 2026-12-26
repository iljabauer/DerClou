#include "investigate.h" // job.h and stdint.h before SGDK's integer aliases
#ifndef INVESTIGATE_HOST
#include <genesis.h>
#include "audio.h"
#include "streets.h"
#endif
#include "panel.h"
#include "patrols.h"
#include "investigate_data.h"

enum { COLS = 40, ROWS = 28 - FLOOR_PANEL_ROWS, MAX_OBJECTS = 340, MAX_MARKS = 64 };
enum { ENTRY = 1, CACHE, WARNING, STAIR, SWITCH, GUARD, BURGLAR, CHECKED, MARK_COUNT };
enum { PLAIN, ALARM_LINES, POWER_LINES, ROUTES };
enum { ART = TILE_USER_INDEX, CURSOR = ART + sizeof(surveyTiles) / 32,
       TRACES = CURSOR + 4 + MARK_COUNT - 1, FONT = TRACES + 3 * 16 };
enum { WIRED = 1, LOCK = 2, LOOT = 4, POWER = 8, DOOR = 16, REMOVABLE = 32,
       OMIT_OBJECT = 64, CHECK_MARK = 128 };
_Static_assert((FONT + HUD_TILES + FONT_LEN) * 32 <= 0xc000, "Investigation VRAM full");

// PAL1 entries 1 and 2 are reserved for the shared panel. 3 = dark keyline,
// 4 = cursor, 5 = entrance, 6 = valuables, 7 = alarm, 8 = guard, 9 = power.
static const uint16_t inks[] = {0x202, 0xeee, 0xae4, 0x2ce, 0x44e, 0xe8c, 0xee6};
static const uint32_t marks[][8] = {
    // SGDK sprite patterns are column-major. White brackets stay unobtrusive.
    {0x33333330,0x34444430,0x34333330,0x34300000,0x34300000,0x34300000,0x33300000,0},
    {0,0x33300000,0x34300000,0x34300000,0x34300000,0x34333330,0x34444430,0x33333330},
    {0x03333333,0x03444443,0x03333343,0x00000343,0x00000343,0x00000343,0x00000333,0},
    {0,0x00000333,0x00000343,0x00000343,0x00000343,0x03333343,0x03444443,0x03333333},
    {0x00333300,0x03355330,0x33555533,0x35555553,0x33355333,0x00355300,0x00355300,0x00333300},
    {0x00033000,0x00366300,0x03666630,0x36644663,0x36644663,0x03666630,0x00366300,0x00033000},
    {0x00333300,0x00377300,0x00377300,0x00377300,0x00333300,0x00377300,0x00377300,0x00333300},
    {0x00003333,0x00003553,0x00333553,0x00355553,0x33355333,0x35555300,0x35533300,0x33330000},
    {0x00033300,0x00399300,0x03993000,0x39999930,0x03399300,0x00393000,0x03930000,0x03300000},
    {0x00333300,0x03888830,0x03888830,0x00388300,0x03388330,0x38888883,0x38888883,0x33333333},
    {0x00333300,0x03999930,0x03433430,0x03999930,0x33399333,0x39999993,0x39933993,0x33333333},
    {0,0x00000330,0x00003443,0x33034430,0x34344300,0x34443000,0x03330000,0}
};
_Static_assert(sizeof(marks) == (TRACES - CURSOR) * 32, "Wrong marker atlas size");

// Each 8px cell joins the indicated neighbours (left/right/up/down).
// Entry zero marks a linked object, including links shorter than a tile.
#define ARM(c,d,m) (((m) & (d)) ? 0x00011000UL * (c) : 0)
#define BAR(c,m) (((m) & 1 ? 0x11100000UL : 0) | 0x00011000UL | ((m) & 2 ? 0x111UL : 0)) * (c)
#define JOIN(c,m) {ARM(c,4,m), ARM(c,4,m), ARM(c,4,m), BAR(c,m), BAR(c,m), \
                   ARM(c,8,m), ARM(c,8,m), ARM(c,8,m)}
#define SET(c) {0, 0x1111110UL*c, 0x1111110UL*c, 0x1100110UL*c, 0x1100110UL*c, \
                0x1111110UL*c, 0x1111110UL*c, 0}, \
    JOIN(c,1), JOIN(c,2), JOIN(c,3), JOIN(c,4), JOIN(c,5), JOIN(c,6), JOIN(c,7), \
    JOIN(c,8), JOIN(c,9), JOIN(c,10), JOIN(c,11), JOIN(c,12), JOIN(c,13), JOIN(c,14), JOIN(c,15)
static const uint32_t traces[][8] = {SET(7), SET(9), SET(8)};
#undef SET
#undef JOIN
#undef BAR
#undef ARM
_Static_assert(sizeof(traces) == (FONT - TRACES) * 32, "Wrong overlay atlas size");
// Planner and survey are mutually exclusive. Borrow the survey line bank.
_Static_assert(sizeof(dangerTiles) == 35 * 32 && sizeof(lightTiles) == sizeof(dangerTiles) &&
               sizeof(dangerTiles) <= sizeof(traces), "Wrong beam atlas size");
// Both floor ramps start at 3. Use PAL0[1..2] for the planner's selection.
static const uint16_t floorInk[16] = {
    0x200,0x226,0x6ce,0x420,0x422,0x622,0x642,0x644,0x844,0x864,0x866,0xa66,0xa86,0xa88,0xc88,0xca8
};
static const uint16_t roomInk[13] = {
    0x442,0x462,0x662,0x664,0x684,0x884,0x886,0x8a6,0xaa6,0xaa8,0xac8,0xcc8,0xcca
};

typedef struct
{
    const BuildingDef *job;
    const BuildingFloor *floor;
    int16_t x, y, left, top, selected, room;
    int16_t minX, minY, maxX, maxY;
    uint16_t index, level, browse, guards, known;
    int16_t source; // relation/cursor index of the controller, independent of panning
    uint8_t interior, knowledge, layer, page, clearBack, links, networks;
} Survey;

// DMA_QUEUE reads these during the following VBlank. Only the viewport lives
// in RAM. While showing routes or wires the objects move behind them to BG_B.
static uint16_t ground[ROWS * COLS], overlay[ROWS * COLS];
static uint8_t features[MAX_OBJECTS], symbols[MAX_OBJECTS];

static struct
{
    Survey view;
    uint16_t x[FLOOR_ACTORS], y[FLOOR_ACTORS];
    uint16_t count, selected, burglars, pins;
    const JobBag *nextBags;
    const Job *nextJob;
    const BuildingPoint *lit[JOB_SPOTS];
    uint16_t bagX[JOB_BAGS], bagY[JOB_BAGS], bagCount;
    uint16_t watched[MAX_OBJECTS], watchCount;
} plan;

static int bound(int n, int high) { return n < 0 ? 0 : n > high ? high : n; }

// Tile coordinates, high exclusive. Center compact maps such as the kiosk
// instead of scrolling over the unused part of the 640x256 canvas.
static int camera(int pixel, int low, int high, int size)
{
    int tile = pixel / 8;
    int origin = high - low <= size ? (low + high - size) / 2 :
                 low + bound(tile - size / 2 - low, high - size - low);
    if (tile < origin) return tile;
    if (tile >= origin + size) return tile - size + 1;
    return origin;
}

static uint8_t symbol(const BuildingItem *item, uint8_t flags)
{
    if (item->id == 9238) return STAIR;
    if (item->id == 9213) return SWITCH;
    if ((flags & WIRED) || (item->id >= 9210 && item->id <= 9212) ||
        item->id == 9264 || item->id == 9266) return WARNING;
    if (flags & LOOT) return CACHE;
    if (item->layer == BUILDING_DOOR || item->id == 9234) return ENTRY;
    return 0;
}

// LOOK uses the unsorted ConsistOf list. The atlas and planner use draw
// order. Keep the cursor in list order and translate only for object access.
static unsigned drawIndex(const Survey *s, unsigned i)
{
    return s->interior ? surveyOrder[s->floor->firstObject + i] & 0x7fff : i;
}

static int targetAt(const Survey *s, unsigned i)
{
    return s->interior ? surveyOrder[s->floor->firstObject + i] & 0x8000 : symbols[i];
}

static void focus(Survey *s, int i)
{
    const BuildingObject *o = buildingObject(s->floor, drawIndex(s, i));
    const BuildingItem *item = buildingItem(o);
    s->selected = i;
    s->x = bound(o->x + item->dx + item->width / 2, 639);
    s->y = bound(o->y + item->dy + item->height / 2, 255);
}

static void cycleTarget(Survey *s, int step)
{
    // Keep an unmarked object's place in list order. From empty space
    // (selected == -1), start at the first or last object respectively.
    int count = s->known, i = s->selected;
    for (int n = 0; n < count; ++n)
    {
        i += step;
        if (i < 0) i = count - 1;
        else if (i == count) i = 0;
        if (targetAt(s, i)) { focus(s, i); return; }
    }
}

static int openFloor(Survey *s, unsigned index, unsigned level)
{
    s->index = index;
    s->level = level;
    s->job = buildingAt(index);
    s->floor = buildingFloor(s->job, level);
    const BuildingFloor *floor = s->floor;
    if (!floor || !floor->objectCount || floor->objectCount > MAX_OBJECTS) return 0;
    s->known = floor->objectCount;
    if (s->interior) s->known = (uint32_t)s->known * s->knowledge / 255;
    s->left = s->top = -100;
    s->selected = s->room = -1;
    if (s->layer) s->clearBack = 1;
    s->source = -1;
    s->layer = s->page = s->networks = 0;
    s->minX = 80;
    s->minY = 32;
    s->maxX = s->maxY = 0;
    for (int y = 0; y < 32; y += 4)
        for (int x = 0; x < 80; x += 4)
        {
            if (buildingCell(floor, x * 8, y * 8) & BUILDING_NO_FLOOR) continue;
            if (x < s->minX) s->minX = x;
            if (y < s->minY) s->minY = y;
            if (x + 4 > s->maxX) s->maxX = x + 4;
            if (y + 4 > s->maxY) s->maxY = y + 4;
        }
    s->x = floor->startX[0] + 7;
    s->y = floor->startY[0] + 7;
    for (unsigned i = 0; i < floor->objectCount; ++i)
    {
        unsigned chained = buildingObject(floor, i)->chained;
        features[i] = (chained & 1 ? WIRED : 0) | (chained & 2 ? POWER : 0);
    }
    for (unsigned i = 0; i < floor->linkCount; ++i)
    {
        const BuildingLink *link = buildingLink(floor, i);
        int j = buildingObjectIndex(floor, floor->base + link->offset);
        if (j < 0) continue;
        if (link->kind == BUILDING_LOOT) features[j] |= LOOT;
        if (link->kind == BUILDING_LOCK) features[j] |= LOCK;
    }
    int first = -1;
    for (unsigned i = 0; i < floor->objectCount; ++i)
    {
        // lsShowRaster counts *all* objects, including scenery. Only the
        // revealed objects with ACCESS can be inspected in tcInsideOfHouse.
        unsigned j = drawIndex(s, i);
        if (s->interior && (i >= s->known || !targetAt(s, i)))
        {
            if (i >= s->known) features[j] = OMIT_OBJECT;
            symbols[j] = 0;
            continue;
        }
        const BuildingItem *item = buildingItem(buildingObject(floor, j));
        symbols[j] = symbol(item, features[j]);
        if (item->id >= 9210 && item->id <= 9213) ++s->networks;
        if (first < 0 && (s->interior || (level ? item->id == 9238 : item->layer == BUILDING_DOOR)))
            first = i;
    }
    if (first >= 0) focus(s, first);
    else if (!s->interior) cycleTarget(s, 1);
    else if (s->known)
    {
        focus(s, 0); // Keep the first known scenery in view.
        s->selected = -1;
    }
    // The guard command belongs to the LOOK menu, available only once
    // there is an accessible object on this floor.
    s->guards = 0;
    if (!s->interior || s->selected >= 0)
        for (unsigned f = 0; f < s->job->floorCount; ++f)
            for (unsigned mask = buildingFloor(s->job, f)->guardMask; mask; mask >>= 1)
                s->guards += mask & 1;
    return 1;
}

static void moveCursor(Survey *s, unsigned keys)
{
    s->x = bound(s->x + (keys & PAD_LEFT ? -8 : keys & PAD_RIGHT ? 8 : 0), 639);
    s->y = bound(s->y + (keys & PAD_UP ? -8 : keys & PAD_DOWN ? 8 : 0), 255);
    // Inspect the closest exact SDL interaction box under the crosshair.
    int best = 7;
    s->selected = -1;
    for (unsigned i = 0; i < s->known; ++i)
    {
        if (s->interior && !targetAt(s, i)) continue;
        const BuildingObject *o = buildingObject(s->floor, drawIndex(s, i));
        if ((int)o->x > s->x + 6 || (int)o->x + 54 < s->x || o->y > s->y + 6 || o->y + 54 < s->y) continue;
        const BuildingItem *item = buildingItem(o);
        int dx = s->x - o->x - item->dx, dy = s->y - o->y - item->dy;
        int d = (dx < 0 ? -dx : dx > item->width ? dx - item->width : 0) +
                (dy < 0 ? -dy : dy > item->height ? dy - item->height : 0);
        if (d <= best && d <= 6) { s->selected = i; best = d; }
    }
}

static int roomAt(const Survey *s)
{
    for (unsigned i = 0; i < s->floor->roomCount; ++i)
    {
        const BuildingRoom *r = buildingRoom(s->floor, i);
        if (s->x >= r->left && s->x <= r->left + r->width &&
            s->y >= r->top && s->y <= r->top + r->height) return i;
    }
    return -1;
}

// lsShowAllConnections only follows outgoing edges of control panels.
// Both directions exist in the database, including alarmed power boxes.
static int controller(const Survey *s, int i)
{
    if (i < 0 || i >= s->known || !targetAt(s, i)) return PLAIN;
    unsigned id = buildingItem(buildingObject(s->floor, drawIndex(s, i)))->id;
    return id == 9213 ? POWER_LINES : id >= 9210 && id <= 9212 ? ALARM_LINES : PLAIN;
}

static void setLayer(Survey *s, int layer, int source)
{
    s->layer = layer;
    s->source = source;
    s->left = -100; // The object plane changes when the lines are shown.
    s->clearBack = 1;
    if (source >= 0) focus(s, source);
}

// X visits the known control panels in cursor order, then switches off.
// In Details, X goes directly to that panel's network.
static void nextNetwork(Survey *s)
{
    for (int i = s->source + 1; i < s->known; ++i)
    {
        int layer = controller(s, i);
        if (layer) { setLayer(s, layer, i); return; }
    }
    setLayer(s, PLAIN, -1);
}

// Use the same slot as jobInit. In the British Museum the second guard
// is 508502 (no 508501) and the upper floor has only start slot 5.
static int guardSlot(const BuildingFloor *f, int guard)
{
    return (f->guardMask & ((1 << guard) - 1)) || !f->startX[4] ? 5 : 4;
}

// Join two points on one axis. Clip before walking the segment, retaining
// outward strokes at the viewport boundary and both arms at a crossing.
static void segment(const Survey *s, int x, int y, int endX, int endY)
{
    x = x / 8 - s->left;
    y = y / 8 - s->top;
    endX = endX / 8 - s->left;
    endY = endY / 8 - s->top;
    if (y == endY)
    {
        if ((unsigned)y >= ROWS) return;
        if (x > endX) { int tmp = x; x = endX; endX = tmp; }
        for (int i = x < 0 ? 0 : x; i <= endX && i < COLS; ++i)
            ground[y * COLS + i] |= (i > x ? 1 : 0) | (i < endX ? 2 : 0);
    }
    else
    {
        if ((unsigned)x >= COLS) return;
        if (y > endY) { int tmp = y; y = endY; endY = tmp; }
        for (int i = y < 0 ? 0 : y; i <= endY && i < ROWS; ++i)
            ground[i * COLS + x] |= (i > y ? 4 : 0) | (i < endY ? 8 : 0);
    }
}

static void drawRoutes(const Survey *s)
{
    const PatrolDef *p = patrolFind(s->job->id);
    if (!p || !s->guards) return;
    for (unsigned i = 0; i < p->guardCount; ++i)
    {
        const CrewTrack *track = &p->guards[i];
        if (track->area != s->floor->id) continue;
        int slot = guardSlot(s->floor, track->id - 508500);
        int x = s->floor->startX[slot] + 7, y = s->floor->startY[slot] + 7;
        // grdDraw: one pass, two landscape pixels per GO tick. Align
        // the start with the live pin instead of the half-size SDL raster.
        CrewAction action;
        uint16_t pos = 0, size;
        while ((size = crewRead(track, pos, &action)))
        {
            pos += size;
            if (action.type != CREW_GO) continue;
            int dx = 0, dy = 0, step = action.ticks * 2;
            if (action.target == CREW_LEFT) dx = -step;
            if (action.target == CREW_RIGHT) dx = step;
            if (action.target == CREW_UP) dy = -step;
            if (action.target == CREW_DOWN) dy = step;
            segment(s, x, y, x + dx, y + dy);
            x += dx;
            y += dy;
        }
    }
}

static const BuildingObject *linked(const Survey *s, const BuildingObject *source, unsigned i)
{
    const BuildingLink *link = buildingLink(s->floor, i);
    if (link->offset != source->offset ||
        link->kind != (s->layer == ALARM_LINES ? BUILDING_ALARM : BUILDING_POWER)) return 0;
    int target = buildingObjectIndex(s->floor, link->target);
    if (target < 0 || (features[target] & OMIT_OBJECT)) return 0;
    return buildingObject(s->floor, target);
}

static void drawNetwork(Survey *s)
{
    s->links = 0;
    if (controller(s, s->source) != s->layer) return;
    const BuildingObject *source = buildingObject(s->floor, drawIndex(s, s->source));
    const BuildingItem *item = buildingItem(source);
    int x = source->x + item->dx + item->width / 2;
    int y = source->y + item->dy + item->height / 2;
    for (unsigned i = 0; i < s->floor->linkCount; ++i)
    {
        const BuildingObject *target = linked(s, source, i);
        if (!target) continue;
        ++s->links;
        item = buildingItem(target);
        int tx = target->x + item->dx + item->width / 2;
        int ty = target->y + item->dy + item->height / 2;
        segment(s, x, y, tx, y);
        segment(s, tx, y, tx, ty);
        int col = tx / 8 - s->left, row = ty / 8 - s->top;
        if ((unsigned)col < COLS && (unsigned)row < ROWS) ground[row * COLS + col] = 16;
    }
}

static void drawLines(Survey *s)
{
    for (unsigned i = 0; i < ROWS * COLS; ++i) ground[i] = 0;
    if (s->layer == ROUTES) drawRoutes(s);
    else drawNetwork(s);
    unsigned base = TRACES + (s->layer - 1) * 16;
    for (unsigned i = 0; i < ROWS * COLS; ++i)
        if (ground[i]) ground[i] = (GOLD << 13) | (base + (ground[i] >= 16 ? 0 : ground[i]));
    VDP_setTileMapDataRect(BG_A, ground, 0, 0, COLS, ROWS, COLS, DMA_QUEUE);
}

static const uint16_t *frame(unsigned sheet, unsigned index)
{
    return surveyMap + surveyOffsets[surveyBases[sheet] + index];
}

static void drawGround(const Survey *s)
{
    int left = s->left, top = s->top, room = s->room;
    const BuildingFloor *floor = s->floor;
    const BuildingRoom *r = room < 0 ? 0 : buildingRoom(floor, room);
    for (int y = 0; y < ROWS; ++y)
    {
        int wy = y + top;
        const uint16_t *row = 0;
        for (int x = 0; x < COLS; ++x)
        {
            int wx = x + left;
            if (!x || !(wx & 3))
            {
                unsigned cell = buildingCell(floor, wx * 8, wy * 8);
                row = cell & BUILDING_NO_FLOOR ? 0 : frame(floor->floorSheet, cell & 15) + (wy & 3) * 4;
            }
            int active = r && wx * 8 + 4 >= r->left && wx * 8 + 4 <= r->left + r->width &&
                         wy * 8 + 4 >= r->top && wy * 8 + 4 <= r->top + r->height;
            ground[y * COLS + x] = row ? (ART + row[wx & 3]) | (active ? 0x6000 : 0) : 0;
        }
    }
    VDP_setTileMapDataRect(BG_B, ground, 0, 0, COLS, ROWS, COLS, DMA_QUEUE);
}

static void drawObjects(const Survey *s)
{
    const BuildingFloor *floor = s->floor;
    int left = s->left, top = s->top;
    for (unsigned i = 0; i < ROWS * COLS; ++i) overlay[i] = 0;
    // Draw the original transparent frames in landscape layer order. Only the
    // artwork is snapped to tiles; target markers retain exact coordinates.
    for (unsigned i = 0; i < floor->objectCount; ++i)
    {
        if (features[i] & OMIT_OBJECT) continue;
        const BuildingObject *o = buildingObject(floor, i);
        int x = ((o->x + 4) >> 3) - left, y = ((o->y + 4) >> 3) - top;
        if (x >= COLS || y >= ROWS || x <= -6 || y <= -6) continue;
        const BuildingItem *item = buildingItem(o);
        if (item->id == 9261) continue;
        int w = item->size >> 3;
        unsigned sheet = w == 2 ? floor->sheet16 : w == 4 ? floor->sheet32 : floor->sheet48;
        const uint16_t *tiles = frame(sheet, item->frame + (o->state & 3));
        for (int j = 0; j < w; ++j)
            for (int k = 0; k < w; ++k)
            {
                uint16_t tile = *tiles++;
                if (tile != 0xffff && (unsigned)(x + k) < COLS && (unsigned)(y + j) < ROWS)
                    overlay[(y + j) * COLS + x + k] = 0x4000 | (ART + tile);
            }
    }
    VDP_setTileMapDataRect(s->layer ? BG_B : BG_A, overlay, 0, 0, COLS, ROWS, COLS, DMA_QUEUE);
}

// Each plane costs 1600 bytes and 20 DMA rows. Rebuild both only after
// scrolling or switching floors; room lighting and doors are independent.
static int drawMaps(Survey *s, int objectsChanged)
{
    int left = camera(s->x, s->minX, s->maxX, COLS);
    int top = camera(s->y, s->minY, s->maxY, ROWS);
    // The interior raster has a plain backdrop. The planner's textured
    // ground and lit rooms would give away the layout even at zero knowledge.
    int room = s->interior ? -1 : roomAt(s);
    int moved = left != s->left || top != s->top;
    int lighting = room != s->room;
    s->left = left;
    s->top = top;
    s->room = room;
    if (s->layer)
    {
        if (moved) drawLines(s);
    }
    else if (!s->interior && (moved || lighting)) drawGround(s);
    else if (s->clearBack)
    {
        for (unsigned i = 0; i < ROWS * COLS; ++i) ground[i] = 0;
        VDP_setTileMapDataRect(BG_B, ground, 0, 0, COLS, ROWS, COLS, DMA_QUEUE);
    }
    s->clearBack = 0;
    if (moved || objectsChanged) drawObjects(s);
    return moved;
}

// For cached planner pins, reserve the cursor and every actor on every line
// so an actor-only DMA can never overflow a crowded row. At 20 sprites the
// 1-tile baseline costs 160px. The remaining 160 cover the cursor (+8)
// and all wider beam pieces (worst alignment checked in tests/investigate).
static uint8_t lineLoad[ROWS * 8 + 8]; // include the bottom pin's hidden tail

static void pin(int *count, int x, int y, int icon)
{
    if (x < 0 || x >= 320 || y < 0 || y >= 160 || *count >= MAX_MARKS) return;
    if (plan.view.job && *count >= 1 + FLOOR_ACTORS)
    {
        for (int i = y - 4; i < y + 4; ++i)
            if (i >= 0 && lineLoad[i] >= 20) return;
        for (int i = y - 4; i < y + 4; ++i)
            if (i >= 0) ++lineLoad[i];
    }
    VDP_setSpriteFull(*count, x - 4, y - 4, SPRITE_SIZE(1, 1),
                      TILE_ATTR_FULL(GOLD, 0, 0, 0, CURSOR + 3 + icon), *count + 1);
    ++*count;
}

static void cursor(const Survey *s)
{
    VDP_setSpriteFull(0, s->x - s->left * 8 - 8, s->y - s->top * 8 - 8, SPRITE_SIZE(2, 2),
                      TILE_ATTR_FULL(GOLD, 0, 0, 0, CURSOR), 1);
}

static int drawTargets(const Survey *s, int count)
{
    for (unsigned i = 0; i < s->floor->objectCount; ++i)
        if (symbols[i] && !(features[i] & OMIT_OBJECT))
        {
            const BuildingObject *o = buildingObject(s->floor, i);
            const BuildingItem *item = buildingItem(o);
            pin(&count, o->x + item->dx + item->width / 2 - s->left * 8,
                o->y + item->dy + item->height / 2 - s->top * 8,
                features[i] & CHECK_MARK ? CHECKED : symbols[i]);
        }
    return count;
}

static void drawMarkers(const Survey *s)
{
    int left = s->left * 8, top = s->top * 8;
    cursor(s);
    int count = 1;
    for (int i = 0; i < 4; ++i)
        if (s->guards && (s->floor->guardMask & (1 << i)))
        {
            int slot = guardSlot(s->floor, i);
            pin(&count, s->floor->startX[slot] + 7 - left, s->floor->startY[slot] + 7 - top, GUARD);
        }
    if (!s->layer) count = drawTargets(s, count);
    else if (s->source >= 0)
    {
        const BuildingObject *o = buildingObject(s->floor, drawIndex(s, s->source));
        const BuildingItem *item = buildingItem(o);
        pin(&count, o->x + item->dx + item->width / 2 - left,
            o->y + item->dy + item->height / 2 - top, s->layer == ALARM_LINES ? WARNING : SWITCH);
    }
    VDP_setSpriteLink(count - 1, 0);
    VDP_updateSprites(count, DMA_QUEUE);
}

static void number(int x, int y, uint32_t value)
{
    char text[20];
    uintToStr(value, text, 1);
    label(x, y, text, PAPER);
}

// Current room or target, with a dash outside the numbered set.
static void position(int row, unsigned current, unsigned total)
{
    if (current) number(6, row, current);
    else label(6, row, "-", PAPER);
    if (!total) return;
    int slash = current < 10 ? 7 : current < 100 ? 8 : 9;
    label(slash, row, "/", PAPER);
    number(slash + 1, row, total);
}

static void legend(unsigned short y)
{
    hudIcon(1, y, HUD_ENTRY);
    label(3, y, "Gr" UE "n Zugang", PAPER);
    hudIcon(15, y, HUD_ALARM);
    label(17, y, "Rot Alarm", PAPER);
    hudIcon(27, y, HUD_LOOT);
    label(29, y, "Gold Beute", PAPER);
}

static void details(const Survey *s)
{
    const BuildingFloor *floor = s->floor;
    if (s->selected < 0 || s->selected >= s->known)
    {
        if (s->interior) return; // Cell data includes unrevealed microphones.
        label(1, 4, buildingCell(floor, s->x, s->y) & BUILDING_NO_FLOOR ? "Aussenbereich" : "Boden", PAPER);
        unsigned limit = buildingMicroLimit(floor, s->x, s->y);
        if (limit != 255) { label(1, 5, "Mikrophon / Grenze", GOLD); number(20, 5, limit); }
        else if (s->browse) legend(5);
        return;
    }
    unsigned index = drawIndex(s, s->selected);
    const BuildingObject *o = buildingObject(floor, index);
    const BuildingItem *item = buildingItem(o);
    unsigned flags = features[index];
    label(1, 4, surveyItems[item->id < 9201 ? item->id - 290 : item->id - 9201 + 6], GOLD);
    if (flags & WIRED) label(24, 4, "Alarm", GOLD);
    if (flags & LOCK) label(30, 4, "Schloss", PAPER);
    else if (flags & POWER) label(30, 4, "Strom", PAPER);
    if (item->id == 9213)
    {
        label(1, 5, o->state & BUILDING_OFF ? "Strom aus" : "Strom ein", PAPER);
        return;
    }
    for (unsigned i = 0; i < floor->linkCount; ++i)
    {
        const BuildingLink *link = buildingLink(floor, i);
        if (link->offset != o->offset) continue;
        if (link->kind == BUILDING_STAIR)
        {
            label(1, 5, "Zur Etage", PAPER);
            number(11, 5, buildingArea(link->target)->index - s->job->firstFloor + 1);
            return;
        }
        if (link->kind == BUILDING_CLOCK)
        {
            label(1, 5, "Kontrolle alle      Sek.", PAPER);
            number(16, 5, link->value);
            return;
        }
        if (link->kind == BUILDING_LOOT)
        {
            label(1, 5, "Beute:", PAPER);
            label(8, 5, surveyLoot[link->target - 9600], PAPER);
            if (link->target == 9602) { label(14, 5, "$", GOLD); number(15, 5, link->value); }
            return;
        }
    }
    if (s->browse && !s->layer) legend(5);
}

static const BuildingLink *contents(const Survey *s, unsigned page, unsigned *total)
{
    const BuildingLink *shown = 0;
    *total = 0;
    if (s->selected < 0 || s->selected >= s->known ||
        (s->interior && !targetAt(s, s->selected))) return 0;
    const BuildingObject *o = buildingObject(s->floor, drawIndex(s, s->selected));
    for (unsigned i = 0; i < s->floor->linkCount; ++i)
    {
        const BuildingLink *link = buildingLink(s->floor, i);
        if (link->offset == o->offset && link->kind == BUILDING_LOOT && ++*total == page)
            shown = link;
    }
    return shown;
}

// tcShowObjectData: show chained flags, then every loot relation in order.
// Keep the clock/stairs/switch description in the ordinary map footer.
static void drawContents(const Survey *s)
{
    unsigned total;
    const BuildingLink *link = contents(s, s->page, &total);
    const BuildingObject *o = buildingObject(s->floor, drawIndex(s, s->selected));
    unsigned id = buildingItem(o)->id;
    hudTitle(1, surveyItems[id < 9201 ? id - 290 : id - 9201 + 6]);
    label(1, 1, o->chained & 1 ? "Alarmgesichert" : "Ohne Alarm", PAPER);
    if (o->chained & 2) label(19, 1, "Stromversorgung", PAPER);
    if (link)
    {
        const MarketLoot *loot = marketLoot(link->target);
        label(1, 2, "Teil", GOLD);
        position(2, s->page, total);
        label(1, 3, loot->special ? loot->name : surveyLoot[link->target - MARKET_LOOT], GOLD);
        label(1, 4, "Wert $", PAPER);
        number(7, 4, link->value);
        label(1, 5, "Gewicht", PAPER);
        number(9, 5, loot->weight);
        label(19, 5, "Volumen", PAPER);
        number(27, 5, loot->volume);
        if (total > 1) hudHint(1, 7, "<>", "Seite");
    }
    else label(1, 3, "Keine Beute", PAPER);
    if (controller(s, s->selected)) hudHint(17, 7, "X", " Netz");
    hudHint(30, 7, "B", "Karte");
}

static void drawSurvey(Survey *s)
{
    panelClear();
    if (s->page)
    {
        drawContents(s);
        panelShow();
        return;
    }
    drawMaps(s, 0);
    drawMarkers(s);
    number(1, 0, s->index + 1);
    hudTitle(4, surveyBuildings[s->index]);
    label(31, 0, "Et.   /", PAPER);
    number(36, 0, s->level + 1);
    number(38, 0, s->job->floorCount);

    // Count the whole floor, not just pins inside the viewport. Keep this
    // survey-only work off the planner's drawing path.
    int target = 0, total = 0;
    for (int i = 0; i < s->known; ++i)
    {
        if (!targetAt(s, i)) continue;
        ++total;
        if (i == s->selected) target = total;
    }
    if (s->layer)
    {
        if (s->layer == ROUTES) label(1, 1, "Wachwege", GOLD);
        else
        {
            label(1, 1, s->layer == ALARM_LINES ? "Alarmnetz" : "Stromnetz", GOLD);
            label(13, 1, "Verbindungen", PAPER);
            number(26, 1, s->links);
        }
        hudHint(30, 1, s->layer == ROUTES ? "Y" : "X", s->layer == ROUTES ? " Aus" : " Weiter");
        label(1, 2, "Wachen                    X      Y", GOLD);
        number(8, 2, s->guards);
    }
    else if (s->interior)
    {
        label(1, 1, "Kenntnis    /255    Objekte", GOLD);
        number(s->knowledge < 10 ? 12 : s->knowledge < 100 ? 11 : 10, 1, s->knowledge);
        number(29, 1, s->known);
        if (total)
        {
            label(1, 2, "Wachen                    X      Y", GOLD);
            number(8, 2, s->guards);
        }
    }
    else
    {
        label(1, 1, "Wert $         Polizei     s  Wachen", GOLD);
        number(7, 1, s->job->value);
        number(24, 1, s->job->policeSeconds);
        number(38, 1, s->guards);
        label(1, 2, "Raum           L" AE "rm       X      Y", GOLD);
        position(2, s->room + 1, s->floor->roomCount);
        number(21, 2, s->job->maxVolume);
    }
    if (total)
    {
        number(29, 2, s->x);
        number(36, 2, s->y);
    }
    label(1, 3, "Ziel           ", GOLD);
    position(3, target, total);
    if (total)
    {
        hudHint(16, 3, "A", "vor    ");
        hudHint(25, 3, "<+A", "zur" UE "ck");
        details(s);
    }
    else
    {
        label(1, 4, cantLook[0], PAPER);
        label(1, 5, cantLook[1], PAPER);
    }
    if (total)
    {
        if (s->networks) hudHint(1, 6, "X", " Netz");
        if (s->guards && s->floor->guardMask) hudHint(12, 6, "Y", " Wachwege");
        if (s->selected >= 0) hudHint(27, 6, "Z", " Details");
    }
    if (s->browse)
    {
        hudHint(1, 7, "S", "Haus+");
        hudHint(12, 7, "<+S", "-");
    }
    else hudHint(1, 7, "*", "Lupe");
    hudHint(26, 7, "C", "Et.");
    hudHint(33, 7, "B", "Ende");
    panelShow();
}

static void initVideo(const BuildingDef *job)
{
#ifndef INVESTIGATE_HOST
    streetStop();
#endif
    VDP_setEnable(FALSE);
    VDP_clearSprites();
    VDP_updateSprites(1, DMA);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    hudInit(FONT, FLOOR_PANEL_ROWS);
    PAL_setPalette(PAL0, floorInk, CPU);
    PAL_setPalette(PAL2, surveyPalette, CPU);
    PAL_setColors(16 * GOLD + 3, inks, 7, CPU);
    PAL_setColors(16 * PAPER + 3, roomInk, 13, CPU);
    VDP_loadTileData((const uint32_t *)surveyTiles, ART, CURSOR - ART, DMA);
    VDP_loadTileData(marks[0], CURSOR, TRACES - CURSOR, DMA);
    if (!job) VDP_loadTileData(traces[0], TRACES, FONT - TRACES, DMA);
    else if (job->spotCount)
    {
        // All drawable paths in a given Profi building share one style.
        int danger = 0;
        for (unsigned i = 0; i < job->spotCount; ++i)
            if (buildingSpot(job, i)->contact) danger = buildingFloor(job, 0)->darkness;
        const uint16_t *tiles = danger ? dangerTiles : lightTiles;
        VDP_loadTileData((const uint32_t *)tiles, TRACES, sizeof(lightTiles) / 32, DMA);
    }
}

int floorBegin(unsigned long buildingId)
{
    for (unsigned i = 0; i < buildingCount(); ++i)
        if (buildingAt(i)->id == buildingId)
        {
            plan.view.index = i;
            plan.view.job = buildingAt(i);
            plan.view.floor = 0;
            plan.count = 0;
            plan.nextBags = 0;
            plan.nextJob = 0;
            plan.bagCount = 0;
            initVideo(plan.view.job);
            return 1;
        }
    return 0;
}

static int selectArea(unsigned long area)
{
    Survey *s = &plan.view;
    unsigned level = 0;
    while (level < s->job->floorCount && buildingFloor(s->job, level)->id != area) ++level;
    if (level == s->job->floorCount || !openFloor(s, s->index, level)) return 0;
    plan.watchCount = 0;
    for (unsigned i = 0; i < s->floor->objectCount; ++i)
    {
        const BuildingObject *o = buildingObject(s->floor, i);
        if ((o->state & (BUILDING_TAKE | BUILDING_ACCESS)) == (BUILDING_TAKE | BUILDING_ACCESS))
            features[i] |= REMOVABLE;
        if (!symbols[i] && !(features[i] & REMOVABLE)) continue;
        if (buildingItem(o)->layer == BUILDING_DOOR) features[i] |= DOOR;
        plan.watched[plan.watchCount++] = i;
    }
    return 1;
}

// Poll only marked objects and removable exhibits, even if the caller mutates
// state in place. No alternate art for opened containers: show a check mark.
static unsigned updateObjects(const unsigned char *states)
{
    unsigned dirty = 0;
    for (unsigned j = 0; j < plan.watchCount; ++j)
    {
        unsigned i = plan.watched[j];
        unsigned old = features[i], flags = old & ~(OMIT_OBJECT | CHECK_MARK);
        if (states)
        {
            unsigned state = states[i];
            if (flags & REMOVABLE)
            {
                if (!(state & BUILDING_ACCESS)) flags |= OMIT_OBJECT;
            }
            else if ((flags & DOOR) && (state & BUILDING_OPEN)) flags |= OMIT_OBJECT;
            else if (state & (BUILDING_OPEN | BUILDING_OFF)) flags |= CHECK_MARK;
        }
        if (old == flags) continue;
        features[i] = flags;
        const BuildingObject *o = buildingObject(plan.view.floor, i);
        int x = (int)o->x - plan.view.left * 8, y = o->y - plan.view.top * 8;
        if (x >= -48 && x < 320 && y >= -48 && y < 160) dirty |= old ^ flags;
    }
    return dirty;
}

void floorBags(const JobBag *bags)
{
    plan.nextBags = bags;
}

// The job reuses slots in place. Only occupied positions on this floor
// affect the pins; taking a bag leaves its old coordinates behind.
static int updateBags(const JobBag *bags, uint32_t area)
{
    unsigned count = 0;
    int changed = 0;
    if (bags)
        for (unsigned i = 0; i < JOB_BAGS; ++i)
        {
            const JobBag *b = &bags[i];
            if (!b->loot || b->area != area || b->x >= 640 || b->y >= 256) continue;
            if (plan.bagX[count] != b->x || plan.bagY[count] != b->y)
            {
                plan.bagX[count] = b->x;
                plan.bagY[count] = b->y;
                changed = 1;
            }
            ++count;
        }
    if (plan.bagCount != count)
    {
        plan.bagCount = count;
        changed = 1;
    }
    return changed;
}

void floorSpots(const Job *job)
{
    plan.nextJob = job;
}

static int updateSpots(const Job *job)
{
    const Survey *s = &plan.view;
    int changed = 0;
    for (unsigned i = 0; i < s->job->spotCount; ++i)
    {
        const BuildingPoint *p = job && job->building == s->job &&
            buildingSpot(s->job, i)->floor == s->level ? jobSpot(job, i) : 0;
        if (p == plan.lit[i]) continue;
        plan.lit[i] = p; // immutable ROM address, independent of job lifetime
        changed = 1;
    }
    return changed;
}

static int drawSpots(const Survey *s, int next)
{
    for (unsigned i = 0; i < sizeof(lineLoad); ++i) lineLoad[i] = 1 + plan.count;
    for (unsigned i = 0; i < s->job->spotCount; ++i)
    {
        const BuildingPoint *p = plan.lit[i];
        if (!p) continue;
        // Actor origins at p+3..p+size-7 trigger contact. Actor pins sit
        // seven pixels farther right and down. Do not snap to map tiles.
        int x = (int)p->x + 10 - 8*s->left, y = (int)p->y + 10 - 8*s->top;
        int side = buildingSpot(s->job, i)->size - 9;
        if (x >= 320 || y >= 160 || x + side <= 0 || y + side <= 0) continue;
        int tile = TRACES + (side == 7 ? 0 : side == 23 ? 1 : 10);
        for (int dy = 0; dy < side; dy += 24)
            for (int dx = 0; dx < side; dx += 24)
            {
                int w = side == 7 ? 1 : dx ? 2 : 3;
                int h = side == 7 ? 1 : dy ? 2 : 3;
                int left = x + dx, top = y + dy;
                // Low priority: the opaque high-priority panel clips at 160.
                if (left < 320 && top < 160 && left + 8*w > 0 && top + 8*h > 0 && next < MAX_MARKS)
                {
                    VDP_setSpriteFull(next, left, top, SPRITE_SIZE(w, h),
                                      TILE_ATTR_FULL(GOLD, 0, 0, 0, tile), next + 1);
                    ++next;
                    for (int r = top < 0 ? 0 : top; r < top + 8*h && r < (int)sizeof(lineLoad); ++r)
                        ++lineLoad[r];
                }
                tile += w*h;
            }
    }
    return next;
}

static void drawActors(int refreshPins)
{
    // SAT 0: cursor; 1..8: selected, teammates, then guards. Skip unused
    // slots via the final link. The unchanged target suffix stays in VRAM.
    const int firstPin = 1 + FLOOR_ACTORS;
    Survey *s = &plan.view;
    cursor(s);
    int count = 1;
    for (unsigned n = 0; n < plan.count; ++n)
    {
        unsigned i = !n ? plan.selected : n <= plan.selected ? n - 1 : n;
        if (plan.x[i] >= 640 || plan.y[i] >= 256) continue;
        int x = bound(plan.x[i] + 7, 639) - s->left * 8;
        int y = bound(plan.y[i] + 7, 255) - s->top * 8;
        pin(&count, x, y, i < plan.burglars ? BURGLAR : GUARD);
    }
    if (refreshPins)
    {
        // Beams, bags, then scenery in the cached suffix. Follow plGetNextLoot's
        // five-pixel offset so the drop peeks out below a stationary actor.
        int next = drawSpots(s, firstPin);
        for (unsigned i = 0; i < plan.bagCount; ++i)
            pin(&next, bound(plan.bagX[i] + 7, 639) - s->left * 8,
                bound(plan.bagY[i] + 12, 255) - s->top * 8, CACHE);
        plan.pins = drawTargets(s, next) - firstPin;
        if (plan.pins) VDP_setSpriteLink(firstPin + plan.pins - 1, 0);
    }
    VDP_setSpriteLink(count - 1, plan.pins ? firstPin : 0);
    VDP_updateSprites(refreshPins && plan.pins ? firstPin + plan.pins : count, DMA_QUEUE);
}

int floorDraw(unsigned long area, const unsigned short *x, const unsigned short *y,
              unsigned short count, unsigned short selected, unsigned short burglars,
              const unsigned char *states)
{
    Survey *s = &plan.view;
    const JobBag *bags = plan.nextBags;
    plan.nextBags = 0;
    const Job *job = plan.nextJob;
    plan.nextJob = 0;
    if (!s->job || !x || !y || count > FLOOR_ACTORS || burglars > count || selected >= count ||
        x[selected] >= 640 || y[selected] >= 256) return 0;
    int changedArea = !s->floor || s->floor->id != area;
    if (changedArea && !selectArea(area)) return 0;
    unsigned dirty = updateObjects(states);
    int bagsChanged = updateBags(bags, area);
    int spotsChanged = updateSpots(job);
    int refresh = dirty || bagsChanged || spotsChanged || count != plan.count;
    int actors = count != plan.count || selected != plan.selected || burglars != plan.burglars;
    for (unsigned i = 0; i < count; ++i)
    {
        if (plan.x[i] == x[i] && plan.y[i] == y[i]) continue;
        actors = 1;
        plan.x[i] = x[i];
        plan.y[i] = y[i];
    }
    if (!actors && !refresh && !changedArea) return 1;
    int first = !plan.count;
    plan.count = count;
    plan.selected = selected;
    plan.burglars = burglars;
    s->x = bound(x[selected] + 7, 639);
    s->y = bound(y[selected] + 7, 255);
    int moved = drawMaps(s, dirty & OMIT_OBJECT);
    drawActors(moved || refresh);
    if (first) VDP_setEnable(TRUE);
    return 1;
}

static unsigned short actionView(void)
{
    // Both SDL handlers hide livings and reset the viewport. Flush the
    // maps before borrowing inactive room colors and unused atlas slots.
    Survey *s = &plan.view;
    s->left = s->top = 0;
    s->room = -1;
    drawGround(s);
    drawObjects(s);
    VDP_clearSprites();
    VDP_updateSprites(1, DMA_QUEUE);
    return nextFrame();
}

static void actionPicture(unsigned n, int x, const uint16_t *tiles)
{
    Survey *s = &plan.view;
    unsigned first = ART + actionSlots[3 * (s->job->firstFloor + s->level) + n];
    VDP_loadTileData((const uint32_t *)tiles, first, 80, DMA_QUEUE);
    for (unsigned i = 0; i < 6; ++i)
    {
        int col = i % 3, row = i / 3;
        unsigned tile = first + row * 40 + col * 16, slot = 6 * n + i;
        VDP_setSpriteFull(slot, x + col * 32, 61 + row * 32, SPRITE_SIZE(col == 2 ? 2 : 4, 4),
                          TILE_ATTR_FULL(PAPER, 1, 0, 0, tile), slot + 1);
    }
    if (n) VDP_setSpriteLink(6 * n - 1, 6 * n);
    VDP_setSpriteLink(6 * n + 5, 0);
    VDP_updateSprites(6 * (n + 1), DMA_QUEUE);
}

unsigned short floorKarateOpa(void)
{
    uint16_t held = actionView();
    PAL_setColors(16 * PAPER + 3, karatePalette, sizeof karatePalette / 2, DMA_QUEUE);
    actionPicture(0, 20, karateTiles);
    return held;
}

void floorEscape(unsigned long area, const unsigned char *states, int emergency, int escaped, unsigned hz)
{
    if (!emergency && !escaped) return;
    // The last tick can change floors or open a door after the last draw.
    if ((!plan.view.floor || plan.view.floor->id != area) && !selectArea(area)) return;
    updateObjects(states);
    panelClear();
    panelShow();
    actionView();
    PAL_setColors(16 * PAPER + 3, escapePalette, sizeof escapePalette / 2, DMA_QUEUE);
    // tcEscapeFromBuilding: 213, 215 on flight, then 211 on building
    // success. GFX_NO_REFRESH retains earlier pictures. inpDelay is not
    // skippable; carry fractional PAL frames between waits.
    unsigned phase = 0, n = 0;
    for (unsigned i = emergency ? 0 : 2; i < (escaped ? 3u : 2u); ++i)
    {
        actionPicture(n++, i == 0 ? 20 : i == 1 ? 220 : 120, escapeTiles + 80 * 16 * i);
        unsigned limit = (i == 2 ? 120 : 80) * hz;
        while (phase < limit)
        {
            nextFrame();
            phase += 60;
        }
        phase -= limit;
    }
    // End the last wait on a VBlank, even if settlement takes several.
    VDP_clearSprites();
    VDP_updateSprites(1, DMA_QUEUE);
    PAL_setColors(16 * PAPER + 3, roomInk, 13, DMA_QUEUE);
    nextFrame();
    plan.count = 0;
    plan.view.floor = 0; // invalidate cached maps and pins
}

void floorEnd(void)
{
    plan.view.job = 0;
    plan.nextJob = 0;
    plan.nextBags = 0;
    VDP_setEnable(FALSE);
    VDP_clearSprites();
    VDP_updateSprites(1, DMA);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
}

static void survey(unsigned long buildingId, int interior, unsigned char knowledge)
{
    unsigned index = 0;
    while (buildingId && index < buildingCount() && buildingAt(index)->id != buildingId) ++index;
    Survey s = {0};
    s.browse = buildingId == 0;
    s.interior = interior;
    s.knowledge = knowledge;
    if (!openFloor(&s, index, 0)) return;
    initVideo(0);
    audioPlay(MUSIC_INVEST);
    drawSurvey(&s);
    unsigned held = nextFrame(), repeat = 0;
    VDP_setEnable(TRUE);
    while (TRUE)
    {
        unsigned keys = nextFrame(), pressed = keys & ~held;
        held = keys;
        if (s.page)
        {
            if (pressed & (PAD_B | PAD_Z)) s.page = 0;
            else if ((pressed & PAD_X) && controller(&s, s.selected))
            {
                setLayer(&s, controller(&s, s.selected), s.selected);
                s.page = 0;
            }
            else if (pressed & (PAD_LEFT | PAD_RIGHT | PAD_A))
            {
                unsigned total;
                contents(&s, 0, &total);
                if (total < 2) continue;
                if (pressed & PAD_LEFT) s.page = s.page == 1 ? total : s.page - 1u;
                else s.page = s.page == total ? 1 : s.page + 1;
            }
            else continue;
        }
        else if (pressed & PAD_B) break;
        else if ((pressed & PAD_START) && s.browse)
        {
            int delta = keys & PAD_LEFT ? buildingCount() - 1 : 1;
            if (!openFloor(&s, (s.index + delta) % buildingCount(), 0)) break;
        }
        else if (pressed & PAD_C)
        {
            if (!openFloor(&s, s.index, (s.level + 1) % s.job->floorCount)) break;
        }
        else if ((pressed & PAD_Z) && s.selected >= 0 && s.selected < s.known) s.page = 1;
        else if ((pressed & PAD_X) && s.networks) nextNetwork(&s);
        else if ((pressed & PAD_Y) && s.guards && s.floor->guardMask)
            setLayer(&s, s.layer == ROUTES ? PLAIN : ROUTES, -1);
        else if (pressed & PAD_A) cycleTarget(&s, keys & PAD_LEFT ? -1 : 1);
        else if (keys & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN))
        {
            // Don't pan away from a newly focused target while holding the chord.
            if ((keys & PAD_LEFT) && ((keys & PAD_A) || (s.browse && (keys & PAD_START)))) continue;
            if (!(pressed & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN)) && repeat) { --repeat; continue; }
            repeat = pressed & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN) ? 9 : 2;
            moveCursor(&s, keys);
            drawSurvey(&s);
            continue;
        }
        else continue;
        if (keys & PAD_LEFT) repeat = 9;
        audioClick(FALSE, FALSE);
        drawSurvey(&s);
    }
    floorEnd();
}

void investigate(unsigned long buildingId)
{
    survey(buildingId, 0, 255);
}

void investigateInterior(unsigned long buildingId, unsigned char knowledge)
{
    if (buildingId) survey(buildingId, 1, knowledge);
}
