// Run from the repository root:
// cc -std=c11 -Igenesis/src genesis/src/crew.c genesis/tests/crew.c -o build/genesis/check-crew
#include "crew.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(Crew) <= 512, "scheduler RAM budget");

static CrewTrack tracks[8];
static uint8_t bytes[8][512];
static CrewJob job;
static Crew crew;

static void reset(uint8_t burglars, uint8_t guards)
{
    job = (CrewJob){.tracks = tracks, .burglars = burglars, .guards = guards,
                    .maxVolume = 255, .policeSeconds = 120};
    for (unsigned i = 0; i < 8; ++i)
        tracks[i] = (CrewTrack){.id = 9801 + i, .area = 508044, .x = 100, .y = 100, .data = bytes[i]};
}

static void add(int slot, uint8_t type, uint16_t ticks, uint32_t target, uint32_t param)
{
    uint16_t used = tracks[slot].size;
    uint16_t n = crewWrite(bytes[slot] + used, (uint16_t)(sizeof bytes[slot] - used),
                           (CrewAction){type, ticks, target, param});
    assert(n);
    tracks[slot].size += n;
}

static void run(uint32_t tick)
{
    while (crew.ticks < tick) { assert(crew.result == CREW_RUNNING); crewTick(&crew); }
}

static void streams(void)
{
    reset(1, 0);
    add(0, CREW_WAIT, 300, 0, 0);
    add(0, CREW_USE, 258, 0xabcdef01, 0x24688912);
    const uint8_t expected[] = {2, 1, 44, 5, 1, 2, 0xab, 0xcd, 0xef, 1, 0x24, 0x68, 0x89, 0x12};
    assert(tracks[0].size == sizeof expected && !memcmp(bytes[0], expected, sizeof expected));
    assert(!crewWrite(bytes[0], 3, (CrewAction){1, 1, 2, 0}));
    assert(!crewWrite(bytes[0], 8, (CrewAction){1, 1, 3, 0}));
    assert(crewInit(&crew, &job));
    run(301);
    assert(crew.actors[0].action.target == 0xabcdef01 && crew.actors[0].action.param == 0x24688912);
    --tracks[0].size;
    assert(!crewInit(&crew, &job));
    tracks[0].size = 0;
    add(0, CREW_SIGNAL, 15, 777, 0);
    assert(!crewInit(&crew, &job)); // no receiver
    job.burglars = 5;
    assert(!crewInit(&crew, &job));
}

static void signals(void)
{
    reset(3, 0);
    add(0, CREW_WAIT_SIGNAL, 1, 9802, 0);
    add(0, CREW_GO, 1, CREW_UP, 0);
    add(0, CREW_WAIT_SIGNAL, 1, 9802, 0);
    add(1, CREW_WAIT, 2, 0, 0);
    add(1, CREW_SIGNAL, CREW_RADIO_TICKS, 9801, 0);
    add(2, CREW_WAIT_SIGNAL, 1, 9802, 0);
    assert(crewInit(&crew, &job));
    run(3);
    assert(crew.actors[1].sending && crew.actors[0].waitTicks == 3);
    run(4); // lower-numbered receiver ran before the sender on tick 3
    assert(!crew.actors[1].sending && crew.actors[0].elapsed == 1);
    run(20);
    assert(crew.calls == 1 && crew.actors[0].y == 98 && crew.actors[0].waitTicks == 18);
    assert(crew.actors[2].waitTicks == 20 && crew.actors[1].ended);

    reset(2, 0);
    add(0, CREW_SIGNAL, 3, 9802, 0);
    add(1, CREW_WAIT, 2, 0, 0);
    add(1, CREW_WAIT_SIGNAL, 1, 9801, 0);
    assert(crewInit(&crew, &job));
    run(70000); // expired before the receiver's turn; no 16-bit timeout
    assert(crew.actors[1].waitTicks == 70000 && crew.result == CREW_RUNNING);
}

static unsigned effortRolls, restRolls;
static uint16_t fatigueDraw(void *context, uint16_t limit)
{
    if (limit > 15) return limit - 1; // patrol and radio
    assert(!context && (limit == 15 || limit == 4));
    if (limit == 15) ++effortRolls;
    else ++restRolls;
    return crew.ticks == 3 ? 0 : 1;
}

static void fatigue(void)
{
    // At exactly 240, GO succeeds. tcGuyInAction adds (255-state)/90
    // on a roll of 1; only the first three actors must sit out tick 2.
    reset(4, 1);
    CrewFatigue f = {.condition = {75, 76, 165, 166}};
    job.fatigue = &f;
    job.randomBelow = fatigueDraw;
    for (unsigned i = 0; i < 5; ++i) add(i, CREW_GO, 2, CREW_RIGHT, 0);
    assert(crewInit(&crew, &job));
    CrewActor *a = crew.actors;
    for (unsigned i = 0; i < 4; ++i) a[i].exhaustion = 240;
    run(1);
    assert(a[0].exhaustion == 242 && a[1].exhaustion == 241);
    assert(a[2].exhaustion == 241 && a[3].exhaustion == 240);
    run(2);
    assert(f.exhausted == 7 && a[0].x == 102 && a[3].x == 104);
    assert(a[0].exhaustion == 232 && a[1].exhaustion == 231 && a[2].exhaustion == 225);
    run(3); // failed effort draws leave all three unchanged
    assert(!f.exhausted && !f.unable && a[0].x == 104 && a[0].exhaustion == 232);
    assert(a[4].x == 106 && !a[4].exhaustion && effortRolls == 8 && restRolls == 3);

    reset(2, 0);
    job.fatigue = &f;
    job.randomBelow = fatigueDraw;
    f.condition[0] = 149;
    add(0, CREW_WAIT_SIGNAL, 1, 9802, 0);
    add(1, CREW_SIGNAL, 3, 9801, 0);
    add(0, CREW_WAIT, 1, 0, 0);
    for (unsigned type = CREW_TAKE; type <= CREW_CLOSE; ++type) add(0, type, 1, 123, 0);
    assert(crewInit(&crew, &job));
    a[0].exhaustion = a[1].exhaustion = 100;
    run(1);
    assert(a[0].exhaustion == 86 && a[0].waitTicks == 1);
    run(2); // receiving the signal is not a wait
    assert(a[0].exhaustion == 86 && a[0].elapsed == 1);
    run(3); // tcGuyIsWaiting still recovers ten on a miss
    assert(a[0].exhaustion == 76 && a[0].waitTicks == 2);
    run(8);
    assert(crew.result == CREW_FINISHED && a[0].workTicks == 4);
    assert(a[0].exhaustion == 76 && a[1].exhaustion == 100 && effortRolls == 8 && restRolls == 5);
}

static uint16_t door;
static uint16_t inspect(void *ctx, uint32_t target)
{
    assert(target == 440113);
    return *(uint16_t *)ctx;
}

static int blocked(void *ctx, const CrewActor *a, uint16_t x, uint16_t y)
{
    assert(x == a->x + 2 && y == a->y);
    return !(*(uint16_t *)ctx & CREW_OPENED);
}

static int work(void *ctx, Crew *c, uint8_t slot)
{
    CrewActor *a = &c->actors[slot];
    if (a->action.type == CREW_USE && a->elapsed == 1) a->action.ticks = 3;
    if (a->elapsed != a->action.ticks) return CREW_OK;
    if (a->action.type == CREW_OPEN) *(uint16_t *)ctx |= CREW_OPENED;
    if (a->action.type == CREW_USE)
    {
        *(uint16_t *)ctx |= CREW_UNLOCKED;
        return CREW_CHANGED;
    }
    return CREW_OK;
}

static uint16_t miss(void *ctx, uint16_t limit)
{
    assert(ctx == &door);
    return limit - 1;
}

static void cooperation(void)
{
    reset(3, 0);
    CrewFatigue f = {.condition = {166, 75, 75}};
    job.fatigue = &f;
    job.randomBelow = miss;
    door = CREW_WIRED;
    job.context = &door;
    job.inspect = inspect;
    job.blocked = blocked;
    job.work = work;
    add(0, CREW_USE, 2, 440113, 9510);
    add(1, CREW_OPEN, 2, 440113, 0);
    add(2, CREW_GO, 2, CREW_RIGHT, 0);
    assert(crewInit(&crew, &job));
    crew.actors[1].exhaustion = crew.actors[2].exhaustion = 50;
    run(3);
    assert(crew.actors[0].workTicks == 3 && crew.actors[1].elapsed == 1);
    assert(crew.actors[1].waitTicks == 2 && crew.actors[2].waitTicks == 3);
    // Both a locked OPEN and a blocked GO recover without an exhaustion message.
    assert(!f.exhausted && crew.actors[1].exhaustion == 30 && crew.actors[2].exhaustion == 20);
    run(5);
    assert(crew.actors[2].x == 104 && crew.changes == 2);
    assert(crew.flags == (CREW_ALARM | CREW_TOUCH) && crew.alarmSecond == 1);
    assert(crewTick(&crew) == CREW_FINISHED && crew.ticks == 6);
    assert(crewTick(&crew) == CREW_FINISHED && crew.ticks == 6);
}

static void guards(void)
{
    reset(2, 1);
    const CrewRoom room = {508044, 130, 100, 8, 8};
    job.rooms = &room;
    job.roomCount = 1;
    job.policeSeconds = 3;
    tracks[0].area++;
    tracks[1].x = 144;
    add(0, CREW_WAIT, 40, 0, 0);
    add(1, CREW_GO, 40, CREW_LEFT, 0);
    add(2, CREW_GO, 3, CREW_RIGHT, 0); // wraps without an idle tick
    assert(crewInit(&crew, &job));
    run(11);
    assert(!crew.flags && crew.actors[1].x == 122 && crew.actors[2].x == 122);
    run(12); // both hotspots on left edge before this tick's movement
    assert(crew.flags == (CREW_ALARM | CREW_GUARD) && !crew.alarmSecond);
    assert(crew.actors[2].guardState == CREW_ALERT && crew.actors[2].x == 124);
    run(20);
    assert(crew.actors[2].x == 124 && crew.alarmSecond == 4);
    assert(crewTick(&crew) == CREW_CAUGHT && (crew.flags & CREW_SURROUNDED));
    assert(crew.actors[1].walkTicks == 20);
    job.building = 509019; // Starford guards only detect Matt
    assert(crewInit(&crew, &job));
    run(24);
    assert(!crew.flags);

    reset(1, 1);
    job.guardStrength = tracks[0].combat = 100;
    add(0, CREW_USE, 3, 9802, 9509);
    add(1, CREW_GO, 1, CREW_RIGHT, 0);
    assert(crewInit(&crew, &job));
    run(2);
    assert(crew.actors[1].guardState == CREW_HELD && crew.actors[1].x == 100);
    run(3);
    assert(crew.actors[1].guardState == CREW_KO && crew.changes == 5);
    --tracks[0].combat;
    assert(crewInit(&crew, &job));
    run(3);
    assert(crew.actors[1].guardState == CREW_ALERT && crew.actors[0].ended);
}

static void clocks(void)
{
    reset(1, 1);
    CrewClock clock = {440113, 2, 0};
    job.clocks = &clock;
    job.clockCount = 1;
    job.inspect = inspect;
    job.context = &door;
    door = CREW_OPENED; // not itself suspicious to CONTROL
    add(0, CREW_WAIT, 30, 0, 0);
    add(1, CREW_CONTROL, 4, clock.id, 0);
    add(1, CREW_WAIT, 12, 0, 0);
    assert(crewInit(&crew, &job));
    run(4);
    assert(!crew.flags && clock.remaining == 2);
    run(8);
    assert(!crew.flags && clock.remaining == 1);
    run(9);
    assert(crew.flags == (CREW_TIMECLOCK | CREW_ALARM) && crew.alarmSecond == 3);
    door |= CREW_BUSY;
    assert(crewInit(&crew, &job));
    run(1);
    assert(crew.flags == (CREW_GUARD | CREW_ALARM));
    tracks[1].size = 0;
    add(1, CREW_OPEN, 3, clock.id, 0);
    assert(crewInit(&crew, &job));
    run(1);
    assert(crew.actors[1].guardState == CREW_ALERT);
}

static uint16_t roll(void *context, uint16_t limit)
{
    (void)context;
    assert(limit == 2500 || limit == 30 * (271 - 99));
    return 0;
}

static uint8_t mic(void *context, const CrewActor *a)
{
    (void)context;
    assert(a->noise == 20);
    return 19;
}

static int panel(void *context, Crew *c, uint8_t slot)
{
    (void)context;
    return c->actors[slot].action.target == 440113 ? CREW_TOP_OFF : CREW_POWER_CUT;
}

static void alarms(void)
{
    reset(2, 0);
    job.randomBelow = roll;
    job.guardRate = 199;
    job.radioGuarding = 1;
    job.objectCount = 25; // threshold 1 on first patrol, 0 on second
    add(0, CREW_TAKE, 1, 440113, 9602);
    add(0, CREW_SIGNAL, 15, 9802, 0);
    add(0, CREW_WAIT, 50, 0, 0);
    const uint32_t buildings[] = {509000, 509018, 509019};
    const uint32_t intervals[] = {3, 9, 30};
    for (int i = 0; i < 3; ++i)
    {
        job.building = buildings[i];
        assert(crewInit(&crew, &job));
        run(2 * intervals[i] - 1);
        assert(crew.patrols == 1 && crew.flags == (CREW_RADIO | CREW_QUIET));
        run(2 * intervals[i]);
        assert(crew.patrols == 2 && (crew.flags & CREW_PATROL));
    }

    reset(1, 0);
    job.microLimit = mic;
    job.maxVolume = 23;
    add(0, CREW_GO, 15, CREW_RIGHT, 0);
    assert(crewInit(&crew, &job));
    run(3);
    assert(crew.flags == (CREW_ALARM | CREW_MICRO));
    run(15);
    assert((crew.flags & CREW_LOUD) && crew.alarmSecond == 1);

    reset(1, 0);
    job.work = panel;
    add(0, CREW_USE, 179, 440113, 9501);
    add(0, CREW_USE, 2, 440113, 9501);
    add(0, CREW_WAIT, 2519, 0, 0);
    add(0, CREW_USE, 1, 440114, 9501);
    assert(crewInit(&crew, &job));
    run(181);
    assert(crew.alarmMinutes == 14); // global minute boundary; second use can't postpone it
    run(2699);
    assert(!crew.flags);
    run(2700);
    assert(crew.flags == (CREW_TIMER | CREW_QUIET) && crew.alarmSecond == 900);
    run(2701);
    assert((crew.flags & CREW_POWER) && (crew.flags & CREW_ALARM));
}

// Host-only LoadHandler equivalent for real PC plans and guard patrols.
static void load(const char *path)
{
    FILE *f = fopen(path, "r");
    char tag[16];
    int slot = -1;
    assert(f);
    while (fscanf(f, "%15s", tag) == 1)
    {
        if (!strcmp(tag, "ACLI"))
        {
            unsigned id;
            assert(fscanf(f, "%u", &id) == 1);
            for (slot = 0; slot < 7 && tracks[slot].id != id; ++slot) {}
            assert(slot < 7);
        }
        if (!strcmp(tag, "ACTI"))
        {
            unsigned type, ticks, param = 0, target = 0;
            assert(slot >= 0 && fscanf(f, "%u%u", &type, &ticks) == 2);
            if (type >= CREW_USE && type <= CREW_DROP) assert(fscanf(f, "%u", &param) == 1);
            if (type != CREW_WAIT) assert(fscanf(f, "%u", &target) == 1);
            assert(type <= CREW_CONTROL && ticks <= UINT16_MAX);
            add(slot, (uint8_t)type, (uint16_t)ticks, target, param);
        }
    }
    fclose(f);
}

static void starford(void)
{
    reset(4, 3);
    job.building = 509019;
    const uint32_t ids[] = {9801, 9803, 9805, 9832, 508500, 508501, 508502};
    for (int i = 0; i < 7; ++i)
    {
        tracks[i].id = ids[i];
        tracks[i].x = tracks[i].y = 600; // relative path only, no landscape
    }
    load("gamedata/DATADISK/KASEETA1.PLN");
    load("gamedata/DATA/KASEETA.GUA");
    assert(!tracks[0].size && crewInit(&crew, &job));
    run(385);
    assert(crew.actors[0].ended && crew.actors[2].waitTicks == 298 && !crew.actors[1].sending);
    run(400);
    assert(crew.actors[3].waitTicks == 344 && crew.actors[4].guardState == CREW_KO);
    run(2100);
    assert(crew.actors[1].action.type == CREW_WAIT_SIGNAL && crew.actors[1].action.target == 9801);
    assert(crew.actors[2].action.type == CREW_WAIT_SIGNAL && crew.actors[2].action.target == 9803);

    // The disk leaves Matt's handler blank. Supply ONLY his three radio cues
    // to check all downstream synchronization at nominal durations.
    add(0, CREW_WAIT, 2053, 0, 0);
    add(0, CREW_SIGNAL, 15, 9803, 0);
    add(0, CREW_WAIT, 630, 0, 0);
    add(0, CREW_SIGNAL, 15, 9805, 0);
    add(0, CREW_WAIT, 3076, 0, 0);
    add(0, CREW_SIGNAL, 15, 9805, 0);
    assert(crewInit(&crew, &job));
    run(5991);
    assert(!crew.actors[1].ended && crew.actors[1].walkTicks == 1825);
    run(5992);
    assert(crew.actors[1].ended && crew.actors[1].x == 886 && crew.actors[1].y == 800);
    run(6000);
    assert(crew.actors[2].ended && crew.actors[2].walkTicks == 1723);
    run(6090);
    assert(crew.result == CREW_FINISHED && crew.calls == 17 && !crew.flags);
    assert(crew.actors[3].walkTicks == 623 && crew.actors[3].x == 284 && crew.actors[3].y == 802);
    for (int i = 4; i < 7; ++i) assert(crew.actors[i].guardState == CREW_KO);
}

int main(void)
{
    streams();
    signals();
    fatigue();
    cooperation();
    guards();
    clocks();
    alarms();
    starford();
    printf("Crew scheduler, signals, guards, alarms and Starford timings passed (%zu bytes state)\n", sizeof crew);
    return 0;
}
