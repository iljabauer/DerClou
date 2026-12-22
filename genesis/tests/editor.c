// Host modules: editor, buildings, crew, storage. Needs generated buildings_data.h
// and starford_data.h, no console libraries.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "starford_data.h"
#include "storage.h"

static Editor e;
static uint8_t bytes[STORAGE_PLAN_CAPACITY];
static CrewTrack tracks[CREW_BURGLARS + CREW_GUARDS];
static const CrewTrack roster[] = {{.id = 9801, .combat = 92}, {.id = 9803}, {.id = 9805}, {.id = 9832}};

static void add(unsigned slot, uint8_t type, uint16_t ticks, uint32_t target, uint32_t param)
{
    assert(editorAppend(&e, slot, (CrewAction){type, ticks, target, param}));
}

static void walk(uint32_t direction, unsigned steps)
{
    while (steps--) add(0, CREW_GO, 1, direction, 0);
}

static void commands(void)
{
    assert(!editorInit(&e, 1, roster, 1));
    assert(!editorInit(&e, 509000, roster, 0));
    assert(!editorInit(&e, 509000, roster, 5));
    assert(!editorInit(&e, 509000, roster + 1, 1));
    const CrewTrack twice[] = {{.id = 9801}, {.id = 9801}};
    assert(!editorInit(&e, 509000, twice, 2));
    assert(editorInit(&e, 509000, roster, 2));
    assert(!editorUndo(&e, 0) && !editorEditable(&e, 2));
    const CrewAction bad[] = {
        {0, 1, 0, 0}, {CREW_CONTROL, 15, 20032, 0}, {CREW_GO, 1, 3, 0},
        {CREW_WAIT, 0, 0, 0}, {CREW_WAIT, 1, 1, 0}, {CREW_WAIT_SIGNAL, 2, 9803, 0},
        {CREW_SIGNAL, 1, 9803, 0}, {CREW_SIGNAL, 15, 9801, 0}, {CREW_SIGNAL, 15, 9805, 0},
        {CREW_USE, 45, 40029, 9510}, {CREW_USE, 45, 20032, 9602}, {CREW_TAKE, 9, 20039, 9604},
        {CREW_USE, 18, 20032, 0}, {CREW_TAKE, 1, 20039, 9602}, {CREW_DROP, 9, 9709, 9602},
        {CREW_DROP, 9, 20039, 9602}, {CREW_OPEN, 9, 20032, 1}, {CREW_CLOSE, 9, 0, 0}
    };
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) assert(!editorAppend(&e, 0, bad[i]));
    assert(editorFree(&e) == EDITOR_BYTES);

    // Interleaving edits moves later tracks. Backtrack must leave them intact.
    assert(editorInit(&e, 509000, roster, 3));
    add(2, CREW_WAIT_SIGNAL, 1, 9803, 0);
    add(2, CREW_TAKE, 9, 9701, 9602);
    add(1, CREW_WAIT_SIGNAL, 1, 9801, 0);
    add(0, CREW_OPEN, 6, 20032, 0);
    add(0, CREW_TAKE, 9, 20039, 9602);
    add(0, CREW_DROP, 9, 9701, 9602);
    add(0, CREW_SIGNAL, 15, 9803, 0);
    add(1, CREW_SIGNAL, 15, 9805, 0);
    add(1, CREW_CLOSE, 6, 20032, 0);
    walk(CREW_UP, 8);
    add(0, CREW_WAIT, 101, 0, 0);
    assert(editorBacktrack(&e, 0, 49)); // trim wait to 2
    assert(editorUndo(&e, 0) && e.actors[0].ticks == 47);
    assert(editorBacktrack(&e, 0, 42)); // trim walk to 3
    assert(editorUndo(&e, 0) && e.actors[0].ticks == 41);
    assert(!editorBacktrack(&e, 0, 42) && !editorBacktrack(&e, 0, 38));
    assert(!editorBacktrack(&e, 0, 7) && e.actors[0].ticks == 41);
    uint16_t length = editorPack(&e, bytes, sizeof bytes);
    assert(length && editorInit(&e, 509000, roster, 3));
    assert(editorUnpack(&e, bytes, length) && editorTracks(&e, tracks) == 3);
    Crew crew;
    CrewJob job = {.burglars = 3, .tracks = tracks, .maxVolume = 255};
    assert(crewInit(&crew, &job));
    while (crewTick(&crew) == CREW_RUNNING) assert(crew.ticks < 60);
    assert(crew.result == CREW_FINISHED && crew.calls == 2 && crew.ticks == 47);
    assert(crew.actors[0].y == 170 && crew.actors[0].workTicks == 24);
    assert(crew.actors[1].workTicks == 6 && crew.actors[2].workTicks == 9);
    assert(crew.actors[2].action.target == 9701 && crew.actors[2].action.param == 9602);
}

// Replay the SDL fixture with the real building collision and reach queries.
static uint8_t states[39];
static int blocked(void *context, const CrewActor *a, uint16_t x, uint16_t y)
{
    (void)context; (void)x; (void)y;
    assert(!buildingBlocked(buildingArea(a->area), states, a->x, a->y, a->action.target));
    return 0;
}

static int work(void *context, Crew *c, uint8_t slot)
{
    const CrewActor *a = c->actors + slot;
    const BuildingFloor *floor = buildingArea(a->area);
    int index = buildingObjectIndex(floor, a->action.target);
    assert(index >= 0 && buildingInReach(buildingObject(floor, (unsigned)index), a->x, a->y, a->facing));
    if (a->elapsed != a->action.ticks) return CREW_OK;
    if (a->action.type == CREW_USE)
    {
        assert(a->action.param == 9510 && (c->ticks == 73 || c->ticks == 140));
        states[index] |= BUILDING_OPEN;
        return CREW_CHANGED;
    }
    assert(a->action.type == CREW_TAKE && a->action.param == 9602 && c->ticks == 149);
    assert(states[index] & BUILDING_OPEN);
    for (unsigned i = 0; i < floor->linkCount; ++i)
    {
        const BuildingLink *link = buildingLink(floor, i);
        if (link->kind == BUILDING_LOOT && link->offset + floor->base == a->action.target &&
            link->target == a->action.param) *(uint32_t *)context += link->value;
    }
    return CREW_OK;
}

static void kiosk(void)
{
    assert(editorInit(&e, 509000, roster, 1));
    walk(CREW_RIGHT, 23);
    walk(CREW_UP, 6);
    assert(e.used == 8 && editorUndo(&e, 0) && e.actors[0].ticks == 28);
    add(0, CREW_USE, 45, 20032, 9510);
    walk(CREW_UP, 32);
    walk(CREW_RIGHT, 5);
    add(0, CREW_USE, 30, 20039, 9510);
    add(0, CREW_TAKE, 9, 20039, 9602);
    walk(CREW_LEFT, 5);
    walk(CREW_DOWN, 37);
    walk(CREW_LEFT, 23);
    assert(e.actors[0].ticks == 214 && e.used == 61);
    uint16_t n = editorPack(&e, bytes + 5, sizeof bytes - 5);
    assert(n == 53 && storageWrite(1, STORAGE_PLAN, bytes, n + 5));
    memset(bytes, 0, sizeof bytes);
    assert(storageRead(1, STORAGE_PLAN, bytes, sizeof bytes) == n + 5);
    assert(editorInit(&e, 509000, roster, 1));
    assert(editorUnpack(&e, bytes + 5, n) && editorTracks(&e, tracks) == 1);
    assert(tracks[0].area == 508001 && tracks[0].combat == 92 && tracks[0].size == 61);
    Crew crew;
    uint32_t loot = 0;
    CrewJob job = {.burglars = 1, .tracks = tracks, .building = 509000, .maxVolume = 200,
                   .blocked = blocked, .work = work, .context = &loot};
    assert(crewInit(&crew, &job));
    while (crewTick(&crew) == CREW_RUNNING) assert(crew.ticks <= 214);
    assert(crew.ticks == 215 && crew.result == CREW_FINISHED && loot == 190);
    assert(crew.actors[0].x == 44 && crew.actors[0].y == 174);
}

static void starford(void)
{
    assert(!editorInit(&e, 509019, roster, 4));
    assert(editorInit(&e, 509019, starfordTracks, 4));
    assert(editorFree(&e) == EDITOR_BYTES && editorEditable(&e, 0));
    for (unsigned i = 1; i < 4; ++i)
    {
        assert(!editorEditable(&e, i) && !editorUndo(&e, i) && !editorBacktrack(&e, i, 0));
        assert(!editorAppend(&e, i, (CrewAction){CREW_WAIT, 1, 0, 0}));
    }
    assert(!editorAppend(&e, 0, (CrewAction){CREW_USE, 24, 440235, 508045}));
    assert(!editorAppend(&e, 0, (CrewAction){CREW_USE, 24, 440235, 9501}));
    add(0, CREW_USE, 24, 440235, 508044);
    add(0, CREW_USE, 75, 508500, 9509);
    add(0, CREW_USE, 18, 440170, 0);
    assert(editorBacktrack(&e, 0, 0));
    add(0, CREW_WAIT, 2053, 0, 0);
    add(0, CREW_SIGNAL, 15, 9803, 0);
    add(0, CREW_WAIT, 630, 0, 0);
    add(0, CREW_SIGNAL, 15, 9805, 0);
    add(0, CREW_WAIT, 3076, 0, 0);
    add(0, CREW_SIGNAL, 15, 9805, 0);
    uint16_t n = editorPack(&e, bytes, sizeof bytes);
    assert(n == 34 && editorUndo(&e, 0));
    bytes[n - 1] = 0; // attempt to replace Marc's mandatory track
    assert(!editorUnpack(&e, bytes, n) && e.used == 23);
    bytes[n - 1] = 255;
    assert(editorUnpack(&e, bytes, n) && editorTracks(&e, tracks) == 4);
    assert(tracks[3].x == 591 && tracks[3].y == 57 && tracks[3].area == 508044);
    for (unsigned i = 1; i < 4; ++i) assert(tracks[i].data == starfordTracks[i].data);
    for (unsigned i = 4; i < 7; ++i) tracks[i] = starfordTracks[i];
    Crew crew;
    CrewJob job = {.burglars = 4, .guards = 3, .tracks = tracks, .building = 509019, .maxVolume = 255};
    assert(crewInit(&crew, &job));
    while (crewTick(&crew) == CREW_RUNNING) assert(crew.ticks < 6090);
    assert(crew.ticks == 6090 && crew.calls == 17 && crew.result == CREW_FINISHED);
    for (unsigned i = 4; i < 7; ++i) assert(crew.actors[i].guardState == CREW_KO);
}

static void malformed(void)
{
    assert(editorInit(&e, 509000, roster, 2));
    add(0, CREW_SIGNAL, 15, 9803, 0);
    add(1, CREW_WAIT_SIGNAL, 1, 9801, 0);
    add(1, CREW_USE, 45, 20032, 9510);
    uint16_t n = editorPack(&e, bytes, sizeof bytes);
    assert(n == 27 && !editorPack(&e, bytes, n - 1));
    assert(editorPack(&e, bytes, n) == n);
    assert(editorInit(&e, 509001, roster, 2) && !editorUnpack(&e, bytes, n));
    assert(editorInit(&e, 509000, roster, 2));
    walk(CREW_RIGHT, 4);
    for (uint16_t size = 0; size < n; ++size) assert(!editorUnpack(&e, bytes, size));
    assert(!editorUnpack(&e, bytes, n + 1));
    // Bad schema, peer, expanded lengths, roster, guard command, tool.
    const uint8_t offsets[] = {0, 10, 10, 8, 9, 12, 16, 25};
    const uint8_t values[] = {2, 0x10, 0x13, 0xff, 6, 0, CREW_CONTROL, 0};
    for (unsigned i = 0; i < sizeof offsets; ++i)
    {
        uint8_t prev = bytes[offsets[i]];
        bytes[offsets[i]] = values[i];
        assert(!editorUnpack(&e, bytes, n));
        bytes[offsets[i]] = prev;
    }
    assert(e.used == 4 && e.actors[0].ticks == 4 && e.actors[1].ticks == 0);
    assert(!memcmp(e.data, (uint8_t[]){CREW_GO, 0, 4, CREW_RIGHT}, 4));
    assert(editorUnpack(&e, bytes, n));
}

static void capacity(void)
{
    assert(editorInit(&e, 509000, roster, 4));
    add(3, CREW_GO, 32, CREW_DOWN, 0);
    unsigned count = 0;
    while (editorFree(&e)) add(0, CREW_GO, 1, ++count & 1 ? CREW_LEFT : CREW_UP, 0);
    assert(!editorAppend(&e, 2, (CrewAction){CREW_WAIT, 1, 0, 0}));
    add(3, CREW_GO, 1, CREW_DOWN, 0); // merge even when full
    uint16_t n = editorPack(&e, bytes, sizeof bytes);
    assert(n && n < 2100 && editorBacktrack(&e, 0, 0));
    assert(editorUnpack(&e, bytes, n) && !editorFree(&e));
    assert(editorUndo(&e, 0) && editorFree(&e) == 4 && e.actors[0].ticks == count - 1);
    assert(editorBacktrack(&e, 0, 0) && editorTracks(&e, tracks) == 4);
    assert(!memcmp(tracks[3].data, (uint8_t[]){CREW_GO, 0, 33, CREW_DOWN}, 4));

    add(0, CREW_GO, UINT16_MAX, CREW_LEFT, 0);
    walk(CREW_LEFT, 1);
    assert(e.actors[0].ticks == 65536 && e.actors[0].size == 8);
    assert(editorUndo(&e, 0) && e.actors[0].ticks == 65535);
    while (editorFree(&e) >= 11) add(2, CREW_USE, 45, 20032, 9510);
    assert(!editorPack(&e, bytes, sizeof bytes)); // work-heavy plans can exceed SRAM
    assert(editorBacktrack(&e, 2, 45) && editorPack(&e, bytes, sizeof bytes));
}

int main(void)
{
    commands();
    kiosk();
    starford();
    malformed();
    capacity();
    printf("Editor: kiosk 215 ticks, Starford 6090 ticks, multi-actor edits and SRAM passed (%zu bytes)\n",
           sizeof e);
}
