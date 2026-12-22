#include <assert.h>
#include <stdio.h>
#include "buildings.h"

static const BuildingObject *get(const BuildingFloor *floor, uint32_t id)
{
    int i = buildingObjectIndex(floor, id);
    assert(i >= 0);
    return buildingObject(floor, (unsigned)i);
}

static uint32_t linkValue(const BuildingFloor *floor, uint32_t id, unsigned kind, uint32_t target)
{
    for (unsigned i = 0; i < floor->linkCount; ++i)
    {
        const BuildingLink *link = buildingLink(floor, i);
        if (floor->base + link->offset == id && link->kind == kind && link->target == target)
            return link->value;
    }
    assert(0 && "missing link");
    return 0;
}

static void checkTables(void)
{
    unsigned floors = 0, objects = 0, rooms = 0, links = 0, stairs = 0, clocks = 0;
    assert(buildingRomBytes() < 200UL * 1024 && buildingCount() == 28);
    assert(!buildingFind(0) && !buildingAt(28) && !buildingArea(509000));
    assert(!buildingFloor(NULL, 0) && !buildingObject(NULL, 0) && !buildingItem(NULL));
    assert(buildingBlocked(NULL, NULL, 44, 174, BUILDING_RIGHT));
    for (unsigned b = 0; b < buildingCount(); ++b)
    {
        const BuildingDef *job = buildingAt(b);
        assert(buildingFind(job->id) == job && !buildingFloor(job, job->floorCount));
        for (unsigned f = 0; f < job->floorCount; ++f)
        {
            const BuildingFloor *floor = buildingFloor(job, f);
            assert(buildingArea(floor->id) == floor && floor->index == floors++);
            assert(floor->firstObject == objects && !buildingObject(floor, floor->objectCount));
            assert(floor->firstRoom == rooms && !buildingRoom(floor, floor->roomCount));
            assert(floor->firstLink == links && !buildingLink(floor, floor->linkCount));
            assert(buildingObjectIndex(floor, 0) == -1);
            assert(buildingSolid(floor, NULL, -1, 0) && buildingSolid(floor, NULL, 640, 255));
            assert(buildingCell(floor, 0, 256) & BUILDING_NO_FLOOR);
            uint8_t states[340];
            assert(floor->objectCount && floor->objectCount <= sizeof(states));
            for (unsigned i = 0; i < floor->objectCount; ++i)
            {
                const BuildingObject *o = buildingObject(floor, i);
                assert(get(floor, floor->base + o->offset) == o);
                const BuildingItem *item = buildingItem(o);
                assert(item->size == 16 || item->size == 32 || item->size == 48);
                states[i] = o->state;
            }
            for (unsigned i = 0; i < floor->linkCount; ++i)
            {
                const BuildingLink *link = buildingLink(floor, i);
                const BuildingObject *o = get(floor, floor->base + link->offset);
                if (link->kind == BUILDING_STAIR)
                {
                    assert(buildingItem(o)->id == 9238 && buildingArea(link->target));
                    ++stairs;
                }
                if (link->kind == BUILDING_CLOCK)
                {
                    assert(buildingItem(o)->id == 9266 && link->value);
                    ++clocks;
                }
                if (link->kind == BUILDING_ALARM || link->kind == BUILDING_POWER)
                    assert(get(floor, link->target));
            }
            unsigned solid = 0;
            for (int y = 0; y < 256; ++y)
                for (int x = 0; x < 640; ++x)
                {
                    int hit = buildingSolid(floor, NULL, x, y);
                    assert(hit == buildingSolid(floor, states, x, y));
                    solid += hit;
                }
            assert(solid && solid < 640 * 256);
            objects += floor->objectCount;
            rooms += floor->roomCount;
            links += floor->linkCount;
        }
    }
    assert(floors == 38 && objects == 7768 && rooms == 113 && links == 1390);
    assert(stairs == 24 && clocks == 11);
}

// FNV-1a on the 128x160 solid pixels independently produced by convert_kiosk.landscape().
static uint32_t kioskMask(const BuildingFloor *floor, const uint8_t *states)
{
    uint32_t hash = 2166136261u;
    for (int y = 32; y < 192; ++y)
        for (int x = 32; x < 160; ++x)
            hash = (hash ^ buildingSolid(floor, states, x, y)) * 16777619u;
    return hash;
}

static void checkShops(void)
{
    const BuildingFloor *floor = buildingFloor(buildingFind(509000), 0);
    assert(floor->id == 508001 && floor->startX[0] == 44 && floor->startY[0] == 174);
    assert(kioskMask(floor, NULL) == 0xa349fdd2u);
    uint8_t states[83] = {0};
    assert(buildingInReach(get(floor, 20032), 90, 164, BUILDING_UP));
    assert(buildingBlocked(floor, states, 90, 164, BUILDING_UP));
    states[buildingObjectIndex(floor, 20032)] = BUILDING_OPEN;
    assert(kioskMask(floor, states) == 0x162d5591u);
    for (int y = 164; y > 100; y -= 2) assert(!buildingBlocked(floor, states, 90, y, BUILDING_UP));
    assert(buildingInReach(get(floor, 20039), 100, 100, BUILDING_RIGHT));
    assert(linkValue(floor, 20039, BUILDING_LOOT, 9602) == 190);

    floor = buildingFloor(buildingFind(509001), 0); // Tante Emma
    assert(floor->id == 508003 && floor->objectCount == 83 && floor->startY[0] == 172);
    assert(buildingObjectIndex(floor, 40072) == -1); // orphan .DAT record
    for (unsigned i = 0; i < floor->objectCount; ++i) states[i] = buildingObject(floor, i)->state;
    for (int x = floor->startX[0]; x < 82; x += 2) assert(!buildingBlocked(floor, states, x, 172, BUILDING_RIGHT));
    for (int y = 172; y > 164; y -= 2) assert(!buildingBlocked(floor, states, 82, y, BUILDING_UP));
    assert(buildingBlocked(floor, states, 82, 164, BUILDING_UP));
    assert(buildingInReach(get(floor, 40029), 82, 164, BUILDING_UP));
    assert(!buildingInReach(get(floor, 40029), 82, 164, BUILDING_DOWN));
    assert(linkValue(floor, 40029, BUILDING_LOCK, 9102) == 0);
    states[buildingObjectIndex(floor, 40029)] |= BUILDING_OPEN;
    for (int y = 164; y > 160; y -= 2) assert(!buildingBlocked(floor, states, 82, y, BUILDING_UP));
    for (int x = 82; x < 102; x += 2) assert(!buildingBlocked(floor, states, x, 160, BUILDING_RIGHT));
    for (int y = 160; y > 142; y -= 2) assert(!buildingBlocked(floor, states, 102, y, BUILDING_UP));
    assert(buildingInReach(get(floor, 40079), 102, 142, BUILDING_UP));
    assert(linkValue(floor, 40079, BUILDING_LOOT, 9602) == 128);
    assert(linkValue(floor, 40075, BUILDING_LOOT, 9604) == 110); // repeated SetP
}

static void checkCrownCase(void)
{
    const BuildingFloor *floor = buildingArea(508043);
    uint8_t states[183];
    assert(floor && floor->objectCount == sizeof(states));
    for (unsigned i = 0; i < floor->objectCount; ++i) states[i] = buildingObject(floor, i)->state;
    int index = buildingObjectIndex(floor, 450163);
    assert(index >= 0 && !(states[index] & BUILDING_OPEN));
    // SDL redraws the alarm icon over the open case. Its two color-65 pixels
    // still block Matt's left step after the Crown pickup.
    states[index] |= BUILDING_OPEN;
    assert(buildingSolid(floor, states, 286, 84) && buildingSolid(floor, states, 287, 84));
    assert(!buildingSolid(floor, states, 286, 82) && !buildingSolid(floor, states, 287, 86));
    assert(buildingBlocked(floor, states, 290, 84, BUILDING_LEFT));
    assert(!buildingBlocked(floor, states, 290, 84, BUILDING_DOWN));
}

static void checkStarford(void)
{
    const BuildingDef *job = buildingFind(509019);
    assert(job->floorCount == 3 && job->carX == 284 && job->carY == 257);
    const BuildingFloor *a = buildingFloor(job, 0), *b = buildingFloor(job, 1), *c = buildingFloor(job, 2);
    assert(a->id == 508044 && b->id == 508045 && c->id == 508046);
    assert(a->startX[0] == 13 && a->startX[3] == 591 && a->startY[3] == 57);
    assert(a->guardMask == 3 && b->guardMask == 4 && b->startX[4] == 520 && b->startY[4] == 100);
    assert(a->roomCount == 5 && b->roomCount == 9 && c->roomCount == 0);
    assert(buildingRoom(a, 3)->left == 0); // negative edge clipped by lsGetRoomsOfArea
    assert((get(a, 440221)->state & BUILDING_OFF) && !(get(a, 440228)->state & BUILDING_OFF));
    assert(linkValue(a, 440221, BUILDING_POWER, 440224) == 0);
    assert(linkValue(a, 440236, BUILDING_CLOCK, 440236) == 3600);
    assert(linkValue(b, 460290, BUILDING_CLOCK, 460290) == 3600);
    assert(linkValue(a, 440235, BUILDING_STAIR, b->id) == 0);
    assert(linkValue(b, 460120, BUILDING_STAIR, c->id) == 0);
    assert(linkValue(c, 470142, BUILDING_STAIR, b->id) == 0);
    assert(linkValue(c, 470172, BUILDING_LOOT, 9636) == 300000); // document
    assert(buildingMicroLimit(c, 128, 32) == 15 && buildingMicroLimit(c, 96, 32) == 50);
    assert(buildingMicroLimit(c, 64, 32) == 255);
    assert(linkValue(a, 440148, BUILDING_ALARM, 440227) == 0);
    assert(buildingBlocked(a, NULL, 68, 100, BUILDING_UP));
    uint8_t states[242] = {0};
    states[buildingObjectIndex(a, 440148)] = BUILDING_OPEN;
    assert(!buildingBlocked(a, states, 68, 100, BUILDING_UP));
}

int main(void)
{
    checkTables();
    checkShops();
    checkCrownCase();
    checkStarford();
    printf("28 jobs, 38 floors, kiosk masks, Tante Emma route, Crown case and Starford checks passed; %lu table bytes\n",
           (unsigned long)buildingRomBytes());
}
