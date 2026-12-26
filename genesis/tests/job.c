// cc -std=c11 -Igenesis/src -Ibuild/genesis/buildings-check -Ibuild/genesis/project/inc
//    genesis/src/{buildings,market,crew,job,lookout}.c genesis/tests/job.c -o build/genesis/check-job
#include "job.h"
#include "random_game.h"
#include <assert.h>
#include <stdio.h>

#define TOOL(id) (1UL << ((id) - MARKET_TOOL))
#define GO(dir, n) {CREW_GO, n, CREW_##dir, 0}
#define FORCE(id, ticks) {CREW_USE, ticks, id, 9510}
#define CASH(id) {CREW_TAKE, 9, id, 9602}

static Job job;
static CrewActor *const matt = &job.crew.actors[0];

static void run(unsigned ticks)
{
    while (ticks--) assert(jobTick(&job) == CREW_RUNNING);
}

static void play(CrewAction a)
{
    assert(jobStart(&job, 0, a));
    run(a.ticks);
    assert(matt->elapsed == a.ticks);
}

static const CrewAction kiosk[] = {
    GO(RIGHT,23), GO(UP,5), FORCE(20032,45), GO(UP,32), GO(RIGHT,5),
    FORCE(20039,30), CASH(20039), GO(LEFT,5), GO(DOWN,37), GO(LEFT,23)
};
static const CrewAction emma[] = {
    GO(RIGHT,19), GO(UP,4), FORCE(40029,45), GO(UP,2), GO(RIGHT,10), GO(UP,9),
    FORCE(40079,30), CASH(40079), GO(DOWN,1), GO(LEFT,10), GO(DOWN,14), GO(LEFT,19)
};

static void replay(uint32_t building, const CrewAction *actions, unsigned count, unsigned value)
{
    static const unsigned ends[][3] = {
        {23,90,174},{28,90,164},{73,90,164},{105,90,100},{110,100,100},
        {140,100,100},{149,100,100},{154,90,100},{191,90,174},{214,44,174}
    };
    JobPlan plan = {.building = building, .tools = TOOL(9510)};
    uint8_t bytes[128];
    CrewTrack track = {.id = MARKET_MATT, .data = bytes};
    assert(jobInit(&job, &plan));
    for (unsigned i = 0; i < count; ++i)
    {
        CrewAction action = actions[i];
        if (action.type != CREW_GO)
        {
            CrewAction next;
            assert(jobSuggest(&job, 0, &next));
            assert(next.type == action.type && next.target == action.target &&
                   next.param == action.param && next.ticks == action.ticks);
        }
        if (i == 2)
        {
            assert(!jobCanMove(&job, 0, CREW_UP));
            assert(!jobStart(&job, 0, (CrewAction)GO(UP,1)));
            assert(!jobWorkTicks(&job, 0, CREW_OPEN, action.target, 0));
        }
        play(action);
        if (i == 2) assert(jobCanMove(&job, 0, CREW_UP));
        if (action.type == CREW_USE)
            assert((jobState(&job, action.target) & (CREW_UNLOCKED | CREW_OPENED | CREW_BUSY)) == 6);
        if (action.type == CREW_TAKE)
        {
            assert(jobLoot(&job, 9602) == value && !jobStart(&job, 0, action));
            if (actions == kiosk) assert(!jobAtCar(&job));
        }
        uint16_t n = crewWrite(bytes + track.size, (uint16_t)(sizeof bytes - track.size), action);
        assert(n);
        track.size += n;
    }
    assert(jobAtCar(&job));
    plan.tracks = &track;
    assert(jobInit(&job, &plan));
    assert(!jobLoot(&job, 0));
    for (unsigned i = 0; i < count; ++i)
    {
        run(actions[i].ticks);
        assert(!matt->waitTicks);
        if (actions == kiosk)
            assert(job.crew.ticks == ends[i][0] && matt->x == ends[i][1] && matt->y == ends[i][2]);
    }
    assert(jobTick(&job) == CREW_FINISHED && jobTick(&job) == CREW_FINISHED);
    assert(jobAtCar(&job) && jobLoot(&job, 0) == value && matt->workTicks == 84);
    assert(job.crew.ticks == (actions == kiosk ? 215 : 173));
    assert(!job.crew.flags && job.crew.changes == 3 && !job.skipped);
    printf("%lu: %lu ticks, %lu pounds, at car\n", (unsigned long)building,
           (unsigned long)job.crew.ticks, (unsigned long)jobLoot(&job, 0));
}

static void inventory(void)
{
    assert(jobInit(&job, &(JobPlan){.building = 509000}));
    play(kiosk[0]);
    play(kiosk[1]);
    assert(!jobStart(&job, 0, kiosk[2])); // no crowbar
    assert(jobInit(&job, &(JobPlan){.building = 509000, .tools = TOOL(9510)}));
    assert(!jobStart(&job, 0, kiosk[2])); // out of reach
    for (unsigned i = 0; i < 5; ++i) play(kiosk[i]);
    assert(!jobStart(&job, 0, kiosk[6])); // closed register
    play(kiosk[5]);
    play(kiosk[6]);
    play((CrewAction){CREW_DROP,9,9701,9602});
    assert(job.bags[0].loot == 9602 && !jobLoot(&job, 0));
    assert(!jobStart(&job, 0, (CrewAction)CASH(9701)));
    play((CrewAction)GO(LEFT,5));
    play((CrewAction)GO(DOWN,5));
    assert(!jobInReach(&job, 0, 9701));
    play((CrewAction)GO(UP,1));
    play((CrewAction)CASH(9701));
    assert(!job.bags[0].loot && jobLoot(&job, 9602) == 190);
    assert(jobTick(&job) == CREW_FINISHED && !jobAtCar(&job));
}

// Position a burglar beside a real object for focused callback checks. These
// are not claims of a route to that position or a solved Starford mission.
static void beside(uint32_t id)
{
    const BuildingFloor *f = buildingArea(matt->area);
    const BuildingObject *o = buildingObject(f, (unsigned)buildingObjectIndex(f, id));
    assert(o);
    const BuildingItem *item = buildingItem(o);
    matt->x = (uint16_t)(o->x + item->dx);
    matt->y = (uint16_t)(o->y + item->dy + 8);
    matt->facing = CREW_UP;
    assert(jobInReach(&job, 0, id));
}

static void work(uint8_t type, uint32_t id, uint32_t param)
{
    uint16_t ticks = jobWorkTicks(&job, 0, type, id, param);
    assert(ticks);
    play((CrewAction){type,ticks,id,param});
}

static void security(void)
{
    JobPlan plan = {.building = 509019, .tools = TOOL(9510) | TOOL(9520) | TOOL(9518) | TOOL(9528)};
    CrewAction action;
    uint8_t noise;
    assert(jobInit(&job, &plan));
    assert(job.scheduler.roomCount == 14 && job.scheduler.clockCount == 2);
    assert(jobState(&job, 440148) & CREW_WIRED);
    beside(440148);
    work(CREW_USE, 440148, 9510);
    assert(job.crew.flags == (CREW_TOUCH | CREW_ALARM));
    assert(jobInit(&job, &plan));
    beside(440227);
    assert(!jobWorkTicks(&job, 0, CREW_USE, 440227, 9520)); // open cover first
    assert(jobActionAt(&job, 0, 440227, 0, &action, &noise) && action.type == CREW_OPEN && !noise);
    assert(!jobActionAt(&job, 0, 440227, 1, &action, 0));
    work(CREW_OPEN, 440227, 0);
    assert(jobActionAt(&job, 0, 440227, 0, &action, &noise) && action.type == CREW_USE &&
           action.param == 9520 && noise);
    assert(jobActionAt(&job, 0, 440227, 1, &action, &noise) && action.type == CREW_CLOSE && !noise);
    assert(!jobActionAt(&job, 0, 440227, 2, &action, 0));
    work(CREW_USE, 440227, 9520);
    assert((jobState(&job, 440227) & CREW_OFF) && job.crew.alarmMinutes == 15);
    assert(!(jobState(&job, 440148) & CREW_WIRED));
    beside(440148);
    work(CREW_USE, 440148, 9510);
    assert(!job.crew.flags);
    beside(440236);
    work(CREW_USE, 440236, 9528);
    assert(job.clocks[0].remaining == 3600 && job.clocks[1].remaining < 3600);
    beside(440235);
    assert(jobActionAt(&job, 0, 440235, 0, &action, &noise) && action.type == CREW_USE &&
           action.param == 508044 && action.ticks == 24 && !noise);
    work(CREW_USE, 440235, 508044);
    assert(matt->area == 508045 && !jobAtCar(&job));
    assert(!jobActionAt(&job, 0, 440235, 0, &action, 0));
    beside(460119);
    work(CREW_USE, 460119, 508045);
    assert(matt->area == 508044 && (jobState(&job, 440148) & CREW_OPENED));
    job.clocks[1].remaining = 1;
    play((CrewAction){CREW_WAIT,3,0,0});
    assert(job.crew.flags == (CREW_TIMECLOCK | CREW_ALARM));
}

static void guards(void)
{
    uint8_t bytes[12];
    CrewTrack tracks[] = {{.id = MARKET_MATT, .combat = 150}, {.id = 508500, .data = bytes}};
    tracks[1].size = crewWrite(bytes, sizeof bytes, (CrewAction){CREW_WAIT,20,0,0});
    JobPlan plan = {.building = 509006, .tracks = tracks, .guards = 1};
    assert(jobInit(&job, &plan));
    CrewActor *g = job.crew.actors + 1;
    assert(g->x == 106 && g->y == 102 && g->area == 508013);
    matt->x = g->x;
    matt->y = g->y - 10;
    assert(jobInReach(&job, 0, 508500));
    CrewAction action;
    assert(jobSuggest(&job, 0, &action) && action.target == 508500 && action.param == 9501);
    assert(jobActionAt(&job, 0, 508500, 1, &action, 0) && action.param == 9525);
    assert(!jobActionAt(&job, 0, 508500, 2, &action, 0));
    work(CREW_USE, 508500, 9501);
    assert(g->guardState == CREW_KO && !g->waitTicks && job.killSeconds[0] == matt->workTicks / 3);
    assert(!jobInReach(&job, 0, 508500));
    assert(!jobActionAt(&job, 0, 508500, 0, &action, 0));

    tracks[1].size = crewWrite(bytes, sizeof bytes, (CrewAction){CREW_CONTROL,15,140046,0});
    plan.tools = TOOL(9510);
    assert(jobInit(&job, &plan));
    beside(140046);
    assert(jobStart(&job, 0, (CrewAction)FORCE(140046,45)));
    run(1);
    assert((jobState(&job, 140046) & CREW_BUSY) && g->guardState == CREW_ALERT);
    assert(!jobActionAt(&job, 0, 140046, 0, &action, 0));
    assert(job.crew.flags == (CREW_GUARD | CREW_ALARM));
}

static void cooperation(void)
{
    CrewTrack tracks[] = {{.id = MARKET_MATT}, {.id = 9803}};
    JobPlan plan = {.building = 509000, .tracks = tracks, .burglars = 2, .tools = TOOL(9510)};
    assert(jobInit(&job, &plan));
    for (unsigned i = 0; i < 6; ++i) play(kiosk[i]);
    CrewActor *ken = job.crew.actors + 1;
    ken->x = matt->x;
    ken->y = matt->y;
    ken->facing = matt->facing;
    assert(jobStart(&job, 0, kiosk[6]) && jobStart(&job, 1, kiosk[6]));
    run(9);
    assert(ken->waitTicks == 8 && job.skipped == 1 && jobLoot(&job, 0) == 190);
    play((CrewAction){CREW_DROP,9,9701,9602});
    assert(!jobStart(&job, 1, (CrewAction)CASH(9701)));
    // At the left edge of right-facing reach, y + 2 through y + 14 count.
    ken->x = matt->x - 9;
    ken->y = matt->y - 1;
    assert(!jobInReach(&job, 1, 9701));
    ken->y = matt->y - 2;
    assert(jobInReach(&job, 1, 9701));
    ken->y = matt->y - 14;
    assert(jobStart(&job, 1, (CrewAction)CASH(9701)));
    run(9);
    assert(jobLoot(&job, 0) == 190 && !jobWorkTicks(&job, 0, CREW_DROP, 9701, 9602));
    assert(jobWorkTicks(&job, 1, CREW_DROP, 9701, 9602) == 9);
}

static uint16_t fatigueRoll(void *ctx, uint16_t limit)
{
    if (limit > 15) return limit - 1;
    assert(ctx == &job && (limit == 15 || limit == 4));
    return 1;
}

static uint16_t warningRoll(void *ctx, uint16_t limit)
{
    (void)ctx;
    if (limit == 255) return job.crew.ticks == 129 ? 151 : 0;
    if (limit == 7500) return 1;
    assert(limit == 4);
    return 0;
}

static void exhaustion(void)
{
    CrewTrack roster[] = {{.id = MARKET_MATT}, {.id = 9804}, {.id = 9805}, {.id = 9807}};
    JobPlan plan = {.building = 509018, .burglars = 4, .tracks = roster};
    assert(jobInit(&job, &plan));
    // tcGetGuyState: health, then stamina (50%), then strength (15%).
    // Margret's intermediate result is clamped to 255 before strength.
    assert(job.fatigue.condition[0] == 220 && job.fatigue.condition[1] == 69);
    assert(job.fatigue.condition[2] == 148 && job.fatigue.condition[3] == 243);

    // Use Frank's stats and force every tcGuyInAction roll to hit. The
    // deliberately long USE continues past 240 and saturates at 255.
    const CrewAction route[] = {GO(RIGHT,23), GO(UP,5), FORCE(20032,100), GO(UP,1), {CREW_WAIT,24,0,0}};
    uint8_t bytes[32];
    CrewTrack track = {.id = MARKET_MATT, .data = bytes};
    for (unsigned i = 0; i < sizeof route / sizeof *route; ++i)
    {
        uint16_t n = crewWrite(bytes + track.size, sizeof bytes - track.size, route[i]);
        assert(n);
        track.size += n;
    }
    plan = (JobPlan){.building = 509000, .tracks = &track, .tools = TOOL(9510),
                     .people = {marketPerson(9804)}, .context = &job, .randomBelow = fatigueRoll};
    assert(jobInit(&job, &plan) && job.fatigue.condition[0] == 69);
    job.lookout.randomBelow = warningRoll;
    run(120);
    assert(matt->exhaustion == 240 && matt->workTicks == 92);
    run(8);
    assert(matt->exhaustion == 255 && matt->workTicks == 100 && !matt->waitTicks);
    assert(jobState(&job, 20032) & CREW_OPENED);
    run(1); // UnableToWork: rest, lookout warning, +3 seconds deviation
    assert(job.fatigue.exhausted == 1 && job.warnings == 1 && job.lookout.deriTime == 43 / 6 + 3);
    assert(matt->exhaustion == 245 && matt->noise == 5 && !matt->elapsed && matt->y == 164);
    run(1);
    assert(!job.fatigue.exhausted && !job.warnings && job.lookout.deriTime == 43 / 6 + 6);
    assert(matt->exhaustion == 235 && matt->waitTicks == 2 && matt->walkTicks == 28);
    run(1);
    assert(matt->exhaustion == 237 && matt->y == 162 && matt->walkTicks == 29);
    run(24);
    assert(!matt->exhaustion && matt->waitTicks == 26 && job.lookout.deriTime == 13);
    assert(jobTick(&job) == CREW_FINISHED && job.crew.ticks == 156);

    // The editor previews the recorded timing without exhaustion or draws.
    plan.randomBelow = 0;
    assert(jobInit(&job, &plan) && !job.scheduler.fatigue && !job.fatigue.unable);
    run(129);
    assert(matt->y == 162 && !matt->exhaustion && !matt->waitTicks && !job.plan.rng);
    plan.rng = 42;
    assert(jobInit(&job, &plan));
    run(128);
    uint8_t value = matt->exhaustion;
    uint32_t expected = plan.rng;
    // Plus the crowbar danger and timing checks on first use.
    for (unsigned i = 0; i < 128 + 128 / 3 + 2; ++i) gameDraw(&expected, 1);
    assert(value && job.plan.rng == expected && plan.rng == 42);
    assert(jobInit(&job, &plan) && !matt->exhaustion && job.plan.rng == 42);
    run(128);
    assert(matt->exhaustion == value && job.plan.rng == expected);
}

static void morale(void)
{
    JobPlan plan = {.building = 509000};
    CrewAction wait = {CREW_WAIT, 30, 0, 0};
    assert(jobInit(&job, &plan) && jobStart(&job, 0, wait));
    run(30);
    assert(!job.lookout.randomBelow && !job.lookout.ticks && !job.warnings);
    plan.rng = 42;
    assert(jobInit(&job, &plan) && jobStart(&job, 0, wait));
    run(14);
    uint32_t expected = plan.rng;
    for (unsigned tick = 1; tick <= 14; ++tick)
    {
        if (!(tick % 3)) gameDraw(&expected, 1); // patrol
        gameDraw(&expected, 4); // fatigue
        unsigned skill = job.lookout.skill[0];
        assert(skill);
        if (gameDraw(&expected, 255) > skill) assert(gameDraw(&expected, skill * 50) != 1);
    }
    assert(job.plan.rng == expected && job.lookout.ticks == 14);
    job.lookout.deriTime = 6;
    assert(jobTick(&job) == CREW_FINISHED && job.crew.flags == CREW_EMERGENCY);
    assert(job.lookout.fled && !job.lookout.mood && matt->ended && matt->waitTicks == 14);
    assert(jobInit(&job, &plan) && !job.lookout.fled && !job.lookout.deriTime);
}

static void seniorenheim(void)
{
    // Same Profi plans as desktop/seniorenheim.py. Justin is already at
    // the car when Matt's track gains an optional 3 minutes of waiting.
    static const CrewAction route[] = {
        GO(RIGHT,105), GO(UP,1), FORCE(120084,45), GO(RIGHT,5), GO(UP,9),
        GO(LEFT,15), GO(UP,34), GO(LEFT,6), GO(DOWN,2), FORCE(120250,18),
        CASH(120250), GO(RIGHT,21), GO(DOWN,31), GO(LEFT,15), GO(DOWN,9), GO(LEFT,58)
    };
    uint8_t bytes[128], driver[4];
    CrewTrack tracks[] = {{.id = MARKET_MATT, .data = bytes}, {.id = 9840, .data = driver}};
    JobPlan plan = {.building = 509005, .tracks = tracks, .burglars = 2, .tools = TOOL(9510)};
    tracks[1].size = crewWrite(driver, sizeof driver, (CrewAction)GO(RIGHT,18));
    for (unsigned i = 0; i < sizeof route / sizeof *route; ++i)
        tracks[0].size += crewWrite(bytes + tracks[0].size, sizeof bytes - tracks[0].size, route[i]);
    unsigned size = tracks[0].size;
    for (unsigned delay = 0; delay <= 1; ++delay)
    {
        if (delay) tracks[0].size += crewWrite(bytes + size, sizeof bytes - size, (CrewAction){CREW_WAIT,540,0,0});
        assert(jobInit(&job, &plan));
        run(delay ? 599 : 383);
        assert(!jobKarateOpa(&job) && !job.crew.flags);
        assert(jobTick(&job) == CREW_FINISHED && jobTick(&job) == CREW_FINISHED);
        assert(jobKarateOpa(&job) == (int)delay && job.crew.ticks == (delay ? 600 : 384));
        assert(job.crew.flags == (delay ? CREW_EMERGENCY : 0) && !job.lookout.fled);
        assert(!job.crew.alarmSecond && !job.crew.calls && jobAtCar(&job) && jobLoot(&job, 9602) == 311);
        assert(matt->ended && matt->walkTicks == 311 && matt->workTicks == 72 && matt->waitTicks == delay * 216);
        assert(job.crew.actors[1].ended && job.crew.actors[1].walkTicks == 18);
    }

    // A natural terminal tick of 599 beats the event. A terminal tick of
    // 600 loses: the callback precedes the handler's end-of-track check.
    for (unsigned ticks = 598; ticks <= 599; ++ticks)
    {
        assert(jobInit(&job, &(JobPlan){.building = 509005}));
        assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,ticks,0,0}));
        run(ticks);
        assert(jobTick(&job) == CREW_FINISHED && jobKarateOpa(&job) == (ticks == 599));
        assert(matt->waitTicks == ticks && job.crew.flags == (ticks == 599 ? CREW_EMERGENCY : 0));
    }
}

static void tables(void)
{
    assert(!jobInit(&job, &(JobPlan){.building = 0}));
    for (unsigned b = 0; b < buildingCount(); ++b)
    {
        const BuildingDef *def = buildingAt(b);
        CrewTrack tracks[1 + CREW_GUARDS] = {{.id = MARKET_MATT}};
        JobPlan plan = {.building = def->id, .tracks = tracks};
        for (unsigned n = 0; n < def->floorCount; ++n)
        {
            const BuildingFloor *f = buildingFloor(def, n);
            for (unsigned g = 0; g < CREW_GUARDS; ++g)
                if (f->guardMask & (1u << g)) tracks[++plan.guards].id = 508500 + g;
        }
        assert(jobInit(&job, &plan));
        assert(!jobLoot(&job, 0) && matt->area == job.start->id);
        for (unsigned n = 0; n < def->floorCount; ++n)
        {
            const BuildingFloor *f = buildingFloor(def, n);
            const uint8_t *states = jobFloorStates(&job, f);
            for (unsigned i = 0; i < f->objectCount; ++i) assert(states[i] == buildingObject(f, i)->state);
        }
    }
}

int main(void)
{
    tables();
    replay(509000, kiosk, sizeof kiosk / sizeof *kiosk, 190);
    replay(509001, emma, sizeof emma / sizeof *emma, 128);
    inventory();
    security();
    guards();
    cooperation();
    exhaustion();
    morale();
    seniorenheim();
    printf("Job world checks passed, sizeof(Job) = %zu bytes\n", sizeof job);
}
