#include "buildings.h"
#include "buildings_data.h"

#define BUILDING_BYTES (sizeof(defs) + sizeof(floors) + sizeof(objects) + sizeof(items) + \
                        sizeof(rooms) + sizeof(links) + sizeof(cells) + sizeof(grid) + \
                        sizeof(switches) + sizeof(blocks) + sizeof(quads) + sizeof(bits) + \
                        sizeof(spots) + sizeof(points))
_Static_assert(BUILDING_BYTES < 200UL * 1024, "Building ROM budget exceeded");

uint32_t buildingRomBytes(void) { return BUILDING_BYTES; }
unsigned buildingCount(void) { return sizeof(defs) / sizeof(defs[0]); }

const BuildingDef *buildingAt(unsigned index)
{
    return index < buildingCount() ? &defs[index] : 0;
}

const BuildingDef *buildingFind(uint32_t id)
{
    for (unsigned i = 0; i < buildingCount(); ++i)
        if (defs[i].id == id) return &defs[i];
    return 0;
}

const BuildingFloor *buildingFloor(const BuildingDef *building, unsigned index)
{
    return building && index < building->floorCount ? &floors[building->firstFloor + index] : 0;
}

const BuildingSpot *buildingSpot(const BuildingDef *b, unsigned index)
{
    return b && index < b->spotCount ? &spots[b->firstSpot + index] : 0;
}

const BuildingPoint *buildingPoint(const BuildingSpot *s, unsigned index)
{
    return s && index < s->count ? &points[s->firstPoint + index] : 0;
}

const BuildingFloor *buildingArea(uint32_t id)
{
    for (unsigned i = 0; i < sizeof(floors) / sizeof(floors[0]); ++i)
        if (floors[i].id == id) return &floors[i];
    return 0;
}

const BuildingRoom *buildingRoom(const BuildingFloor *floor, unsigned index)
{
    return floor && index < floor->roomCount ? &rooms[floor->firstRoom + index] : 0;
}

const BuildingLink *buildingLink(const BuildingFloor *floor, unsigned index)
{
    return floor && index < floor->linkCount ? &links[floor->firstLink + index] : 0;
}

const BuildingObject *buildingObject(const BuildingFloor *floor, unsigned index)
{
    return floor && index < floor->objectCount ? &objects[floor->firstObject + index] : 0;
}

int buildingObjectIndex(const BuildingFloor *floor, uint32_t id)
{
    if (!floor || id - floor->base > 65535) return -1;
    uint16_t offset = (uint16_t)(id - floor->base);
    for (unsigned i = 0; i < floor->objectCount; ++i)
        if (objects[floor->firstObject + i].offset == offset) return (int)i;
    return -1;
}

const BuildingItem *buildingItem(const BuildingObject *object)
{
    return object ? &items[object->item] : 0;
}

static int inside(int x, int y) { return (unsigned)x < 640 && (unsigned)y < 256; }
static unsigned cellIndex(int x, int y) { return (y >> 5) * 20 + (x >> 5); }

int buildingInReach(const BuildingObject *object, int x, int y, unsigned direction)
{
    if (!object || !(object->state & BUILDING_ACCESS) || !inside(x, y)) return 0;
    const BuildingItem *item = buildingItem(object);
    int left = object->x + item->dx, top = object->y + item->dy;
    int w = 12, h = 12;
    switch (direction) // plGetObjectsList: inclusive edges, slightly longer along the facing axis
    {
        case BUILDING_LEFT:  x -= 9; y += 2; w = 14; break;
        case BUILDING_RIGHT: x += 9; y += 2; w = 14; break;
        case BUILDING_UP:    x += 2; y -= 9; h = 14; break;
        case BUILDING_DOWN:  x += 2; y += 9; h = 14; break;
        default: return 0;
    }
    return left <= x + w && left + item->width >= x && top <= y + h && top + item->height >= y;
}

uint8_t buildingCell(const BuildingFloor *floor, int x, int y)
{
    return floor && inside(x, y) ? cells[floor->index][cellIndex(x, y)] : BUILDING_NO_FLOOR;
}

uint8_t buildingMicroLimit(const BuildingFloor *floor, int x, int y)
{
    if (!floor || !inside(x, y)) return 255;
    const uint8_t *map = cells[floor->index];
    int pos = (int)cellIndex(x, y);
    const int mask = BUILDING_NO_FLOOR | BUILDING_MICRO;
    if ((map[pos] & mask) == BUILDING_MICRO) return 15;
    // lsGetLoudness checks linear indices, including across row boundaries.
    for (int dy = -20; dy <= 20; dy += 20)
        for (int dx = -1; dx <= 1; ++dx)
        {
            int i = pos + dy + dx;
            if ((unsigned)i < 160 && (map[i] & mask) == BUILDING_MICRO) return 50;
        }
    return 255;
}

int buildingSolid(const BuildingFloor *floor, const uint8_t *states, int x, int y)
{
    if (!floor || !inside(x, y)) return 1;
    uint16_t block = grid[floor->index][cellIndex(x, y)];
    while (block & 0x8000)
    {
        const uint16_t *node = switches[block & 0x7fff];
        unsigned i = node[0];
        uint8_t state = states ? states[i] : objects[floor->firstObject + i].state;
        block = node[state & BUILDING_OPEN ? 2 : 1];
    }
    uint16_t quad = blocks[block][((y >> 3) & 2) | ((x >> 4) & 1)];
    uint16_t tile = quads[quad][((y >> 2) & 2) | ((x >> 3) & 1)];
    return (bits[tile][y & 7] >> (x & 7)) & 1;
}

int buildingBlocked(const BuildingFloor *floor, const uint8_t *states, int x, int y, unsigned direction)
{
    static const int8_t samples[2][7] = {{3, 3, 4, 6, 9, 11, 11}, {-2, 0, 2, 4, 6, 8, 10}};
    if (!floor || !inside(x, y)) return 1;
    int edge, hit = 0;
    switch (direction)
    {
        case BUILDING_LEFT:  x -= 2; edge = -2; break;
        case BUILDING_RIGHT: x += 2; edge = 16; break;
        case BUILDING_UP:    y -= 2; edge = -4; break;
        case BUILDING_DOWN:  y += 2; edge = 13; break;
        default: return 1;
    }
    if (x <= 2 || x >= 623 || y <= 2 || y >= 239) return 1;
    int horizontal = direction == BUILDING_LEFT || direction == BUILDING_RIGHT;
    for (int strip = 0; strip < 2; ++strip)
    {
        int mask = 0;
        for (int j = 0; j < 7; ++j)
        {
            int along = samples[horizontal][j], across = edge + strip;
            if (buildingSolid(floor, states, x + (horizontal ? across : along),
                              y + (horizontal ? along : across))) mask |= 1 << j;
        }
        // lsIsCollision lets actors squeeze between jambs if the center is clear.
        if ((mask & 3) && (mask & 96) && !(mask & 8)) return 0;
        hit |= mask;
    }
    return hit != 0;
}
