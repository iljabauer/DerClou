// python3 -B tools/genesis/convert_patrols.py build/genesis/patrols-check
// cc -std=c11 -Igenesis/src -Ibuild/genesis/patrols-check -Ibuild/genesis/buildings-check
//    -Ibuild/genesis/project/inc genesis/src/{buildings,market,crew,job,patrols}.c
//    genesis/tests/patrols.c -o build/genesis/patrols-check/test
#include "patrols.h"
#include <assert.h>
#include <stdio.h>

static Job job;

static void run(unsigned ticks)
{
    while (ticks--) assert(jobTick(&job) == CREW_RUNNING);
}

static void coverage(void)
{
    // Independent sums of ACTI durations and GO durations from the .GUA
    // files, in building and guard ID order. Exercise one loop per handler.
    static const unsigned expected[][2] = {
        {371,296}, {532,274}, {464,218}, {786,528}, {1038,570}, {1811,764},
        {1522,928}, {924,390}, {1498,634}, {1057,514}, {824,404}, {1450,760},
        {646,364}, {902,590}, {1885,904}, {701,368}, {719,518}, {1132,418},
        {1212,516}, {3396,1056}, {1690,916}, {2022,864}, {982,322}, {632,326},
        {470,404}, {855,120}, {1050,756}, {1057,514}, {241,118}, {648,288},
        {818,638}, {1178,524}, {760,400}
    };
    unsigned guards = 0, unguarded = 0, scripts = 0;
    for (unsigned index = 0; index < buildingCount(); ++index)
    {
        const BuildingDef *b = buildingAt(index);
        const PatrolDef *p = patrolFind(b->id);
        assert(p && p->building == b->id);
        JobPlan plan = {0};
        CrewTrack slots[PATROL_SLOTS];
        assert(patrolPlan(&plan, b->id, slots, PATROL_SLOTS, 0));
        assert(plan.tracks == slots && plan.burglars == 1 && plan.guards == p->guardCount);
        assert(slots[0].id == MARKET_MATT && !slots[0].size && jobInit(&job, &plan));
        unsigned mask = 0;
        for (unsigned n = 0; n < b->floorCount; ++n) mask |= buildingFloor(b, n)->guardMask;
        for (unsigned i = 0; i < p->guardCount; ++i)
        {
            const CrewTrack *t = &job.tracks[1 + i];
            assert(t->data == p->guards[i].data && t->area == p->guards[i].area);
            assert(t->id >= 508500 && t->id < 508500 + CREW_GUARDS && t->size);
            unsigned bit = 1u << (t->id - 508500);
            assert(mask & bit);
            mask ^= bit;
            assert(buildingArea(t->area)->guardMask & bit);
        }
        assert(!mask);
        if (!p->guardCount) ++unguarded;
        scripts += p->scriptCount;
        // Keep the player out of sight; doors and guard CONTROL still run
        // through the real landscape, room and clock callbacks.
        job.crew.actors[0].area = 0;
        assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,4000,0,0}));
        unsigned longest = 1;
        for (unsigned i = 0; i < p->guardCount; ++i)
        {
            assert(guards + i < sizeof expected / sizeof *expected);
            if (expected[guards + i][0] > longest) longest = expected[guards + i][0];
        }
        for (unsigned tick = 1; tick <= longest; ++tick)
        {
            run(1);
            for (unsigned i = 0; i < p->guardCount; ++i)
            {
                const CrewTrack *t = &job.tracks[1 + i];
                const CrewActor *g = &job.crew.actors[1 + i];
                assert(g->x < 640 && g->y < 256);
                if (tick != expected[guards + i][0]) continue;
                // KASEETA guard 508502 ends ten steps left of the start.
                unsigned dx = b->id == 509019 && t->id == 508502 ? 20 : 0;
                assert(g->x + dx == t->x && g->y == t->y);
                assert(g->walkTicks == expected[guards + i][1]);
                assert(g->next == t->size && g->elapsed == g->action.ticks);
                assert(g->guardState == CREW_PATROLLING);
            }
        }
        guards += p->guardCount;
    }
    assert(guards == 33 && unguarded == 7 && scripts == 3 && buildingCount() == 28);
}

static uint16_t draw(void *ctx, uint16_t exclusive)
{
    ++*(unsigned *)ctx;
    return (uint16_t)(exclusive - 1);
}

static void caller(void)
{
    unsigned draws = 0;
    uint8_t bytes[4];
    CrewTrack slots[PATROL_SLOTS] = {{.id = MARKET_MATT, .data = bytes}, {.id = 9803}};
    slots[0].size = crewWrite(bytes, sizeof bytes, (CrewAction){CREW_GO,3,CREW_RIGHT,0});
    JobPlan plan = {.tracks = slots, .burglars = 2, .tools = 123, .uncertainty = 20,
                    .context = &draws, .randomBelow = draw, .people = {marketPerson(MARKET_MATT)}};
    slots[2].id = 99;
    assert(!patrolFind(42) && !patrolPlan(&plan, 42, slots, PATROL_SLOTS, 0));
    assert(!patrolPlan(&plan, 509013, slots, 3, 0));
    assert(!patrolPlan(&plan, 509019, slots, PATROL_SLOTS, 1)); // cannot displace a caller burglar
    assert(!plan.building && slots[2].id == 99);
    assert(patrolPlan(&plan, 509013, slots, 4, 1)); // no script for BRITETA
    assert(plan.burglars == 2 && plan.guards == 2 && plan.uncertainty == 20 && plan.tools == 123);
    assert(plan.people[0] == marketPerson(MARKET_MATT) && plan.tracks == slots);
    assert(slots[0].data == bytes && slots[1].id == 9803 && slots[2].id == 508500 && slots[3].id == 508502);
    assert(jobInit(&job, &plan));
    slots[3] = (CrewTrack){0}; // jobInit retained its own descriptor
    assert(job.tracks[3].area == 508032 && job.tracks[3].x == 556 && job.tracks[3].y == 43);
    run(3);
    assert(draws == 4 && job.crew.actors[0].x == job.start->startX[0] + 6); // three steps + patrol
}

static void callbacks(void)
{
    CrewTrack slots[PATROL_SLOTS];
    JobPlan plan = {0};
    assert(patrolPlan(&plan, 509007, slots, PATROL_SLOTS, 0));
    assert(jobInit(&job, &plan));
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,100,0,0}));
    run(63);
    assert(!(jobState(&job, 150149) & CREW_OPENED));
    run(1);
    assert(jobState(&job, 150149) & CREW_OPENED);
    run(23);
    assert(!(jobState(&job, 150149) & CREW_OPENED));

    // MARXETA inspects the crypt on tick 356. Tampering trips guard alarm.
    assert(patrolPlan(&plan, 509006, slots, PATROL_SLOTS, 0) && jobInit(&job, &plan));
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,400,0,0}));
    run(355);
    assert(!job.crew.flags);
    int index = buildingObjectIndex(job.start, 140071);
    assert(index >= 0);
    job.states[index] |= CREW_UNLOCKED;
    run(1);
    assert(job.crew.actors[1].guardState == CREW_ALERT);
    assert(job.crew.flags == (CREW_ALARM | CREW_GUARD));
}

static void starford(void)
{
    const PatrolDef *p = patrolFind(509019);
    assert(p->tools == 0x7ffffff && p->scriptCount == 3 && p->guardCount == 3);
    CrewTrack slots[PATROL_SLOTS];
    JobPlan plan = {0};
    assert(!patrolPlan(&plan, 509019, slots, 6, 1));
    assert(patrolPlan(&plan, 509019, slots, 7, 1));
    assert(plan.burglars == 4 && plan.guards == 3 && !plan.tools);
    assert(slots[1].id == 9803 && slots[2].id == 9805 && slots[3].id == 9832);
    for (unsigned i = 0; i < 3; ++i)
    {
        assert(slots[i + 1].data == p->script[i].data && slots[i + 1].size);
        assert(slots[i + 4].data == p->guards[i].data && slots[i + 4].size);
    }
    plan.tools = p->tools;
    assert(jobInit(&job, &plan));
    assert(!jobStart(&job, 1, (CrewAction){CREW_WAIT,5,0,0}));
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,100,0,0}));
    run(72);
    assert(job.crew.actors[1].y == 201 && job.crew.actors[1].walkTicks == 72);
    assert(job.crew.actors[4].walkTicks && job.crew.actors[6].area == 508045);
}

int main(void)
{
    assert(patrolRomBytes() < 34UL * 1024);
    coverage();
    caller();
    callbacks();
    starford();
    printf("28 jobs, 33 patrols, Starford scripts and callbacks passed: %lu ROM bytes\n",
           (unsigned long)patrolRomBytes());
}
