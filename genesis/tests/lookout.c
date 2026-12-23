// cc -std=c11 -Igenesis/src genesis/src/{crew,lookout}.c genesis/tests/lookout.c -o check-lookout
#include "lookout.h"
#include "job.h"
#include "campaign.h"
#include "random_game.h"
#include <assert.h>
#include <stdio.h>

static Crew crew;
static CrewJob job;
static CrewTrack tracks[5];
static uint8_t bytes[5][80];
static MarketPerson people[4];
static JobPlan plan;
static Lookout state;

static void reset(unsigned n)
{
    job = (CrewJob){.tracks = tracks, .burglars = n, .maxVolume = 255, .policeSeconds = 600};
    plan = (JobPlan){.tracks = tracks, .burglars = n};
    for (unsigned i = 0; i < 5; ++i)
        tracks[i] = (CrewTrack){.id = MARKET_MATT + i, .data = bytes[i]};
    for (unsigned i = 0; i < n; ++i)
    {
        people[i] = (MarketPerson){.mood = 140, .ability = {[5] = 50}};
        plan.people[i] = people + i;
    }
}

static void add(unsigned slot, uint8_t type, uint16_t ticks, uint32_t target)
{
    CrewTrack *t = tracks + slot;
    uint16_t size = crewWrite(bytes[slot] + t->size, sizeof bytes[slot] - t->size,
                              (CrewAction){type, ticks, target, 0});
    assert(size);
    t->size += size;
}

typedef struct { uint16_t limit, value; } Roll;
static const Roll *script;
static unsigned remaining, misses;

static uint16_t scripted(void *ctx, uint16_t limit)
{
    assert(ctx == &state);
    if (misses)
    {
        --misses;
        assert(limit == 255);
        return 50; // equality fails the strict > check, so no second draw
    }
    assert(remaining && script->limit == limit && script->value < limit);
    --remaining;
    return (script++)->value;
}

static void start(const Roll *rolls, unsigned count)
{
    assert(!remaining && !misses);
    assert(crewInit(&crew, &job));
    assert(lookoutInit(&state, &plan));
    script = rolls;
    remaining = count;
    state.randomBelow = scripted;
    state.context = &state;
}

#define START(rolls) start(rolls, sizeof(rolls) / sizeof *(rolls))

static unsigned step(void)
{
    assert(crew.result == CREW_RUNNING);
    crewTick(&crew);
    return lookoutTick(&state, &crew);
}

static void until(unsigned tick)
{
    while (crew.ticks < tick) assert(!step());
}

static void checkpoint(unsigned tick, unsigned warnings, unsigned deviation, unsigned mood)
{
    until(tick);
    assert(crew.ticks == tick && state.warningCount == warnings && state.deriTime == deviation);
    assert(state.mood == mood && !state.fled && !crew.flags && !crew.alarmSecond);
}

static void tower(void)
{
    // reference/tower_lookout.json and longplay_gx.json. Combine uninterrupted
    // walking segments; the scheduler test has no map or collision callbacks.
    reset(4);
    job.building = CAMPAIGN_TOWER;
    tracks[1].id = 9805;
    tracks[2].id = 9812;
    tracks[3].id = 9832;
    people[0].mood = 210;
    people[3].mood = 70;
    people[1].ability[5] = 200; // inactive track must never roll
    people[2].ability[5] = people[3].ability[5] = 0;
    add(0, CREW_WAIT, 495, 0);
    add(0, CREW_GO, 237, CREW_RIGHT);
    add(0, CREW_USE, 24, 420144);
    add(0, CREW_GO, 77, CREW_LEFT);
    add(0, CREW_OPEN, 15, 430188);
    add(0, CREW_USE, 174, 430188);
    add(0, CREW_CLOSE, 15, 430188);
    add(0, CREW_GO, 63, CREW_RIGHT);
    add(0, CREW_WAIT, 720, 0);
    add(0, CREW_USE, 24, 430178);
    add(0, CREW_GO, 275, CREW_RIGHT);
    // SDL scene draws 3867..3886 for lookout checks at 1715..1721.
    // Other waits use forced misses. The callback takes zero-based rolls.
    const Roll rolls[] = {
        {255, 176}, {2500, 497}, {255, 1}, {255, 231}, {2500, 1654},
        {255, 161}, {2500, 1}, {10 - 6, 9 - 6},
        {255, 26}, {255, 95}, {2500, 2487}, {255, 100}, {2500, 70}
    };
    START(rolls);
    checkpoint(0, 0, 0, 158);
    misses = 495 + 614;
    checkpoint(1717, 0, 0, 158);
    assert(crew.actors[0].waitTicks == 1112);
    assert(step() == 1 && !state.quietMask);
    checkpoint(1718, 1, 63, 158);
    until(1721);
    assert(!remaining);
    misses = 99;
    checkpoint(1724, 1, 63, 158);
    checkpoint(1725, 1, 63, 121);
    checkpoint(1934, 1, 63, 121);
    checkpoint(1935, 1, 63, 122);
    checkpoint(2009, 1, 63, 122);
    checkpoint(2010, 1, 63, 124);
    checkpoint(2120, 1, 63, 124);
    assert(!misses && crew.result == CREW_FINISHED && !crew.calls);
    assert(crew.actors[0].waitTicks == 1215 && crew.actors[0].walkTicks == 652 &&
           crew.actors[0].workTicks == 252);
    assert(!lookoutTick(&state, &crew) && state.warningCount == 1);
}

static uint16_t intercept(void *ctx, uint16_t limit)
{
    assert(limit == 2500);
    ++*(unsigned *)ctx;
    return 0;
}

static void radio(void)
{
    reset(4);
    plan.tools = 1UL << (9527 - MARKET_TOOL);
    unsigned draws = 0;
    job.context = &draws;
    job.randomBelow = intercept;
    job.radioGuarding = 1;
    job.guards = 1;
    add(0, CREW_WAIT_SIGNAL, 1, tracks[1].id);
    add(1, CREW_SIGNAL, 3, tracks[0].id);
    add(2, CREW_WAIT, 2, 0);
    add(3, CREW_WAIT, 2, 0);
    people[3].ability[5] = 0;
    add(4, CREW_WAIT, 2, 0);
    const Roll rolls[] = {
        {255, 254}, {2500, 1}, {4, 0},             // before interception
        {200, 15}, {200, 15}, {200, 19}, {40, 1}, {4, 0},
        {200, 15}, {200, 15}, {200, 20}           // equal sum: no fourth draw
    };
    START(rolls);
    assert(step() == 5 && state.quietMask == 4 && state.warningCount == 2);
    // At time zero, two warnings leave 185. Paul's planned signal counts
    // first: 185 * 225 / 255 = 163. A manual call leaves his signal intact.
    assert(!state.callValue && crew.calls == 1 && crew.actors[1].sending);
    assert(lookoutCall(&state, &crew, CALL_PUSH, 0));
    assert(state.callValue == 15 && crew.calls == 2 && crew.actors[1].sending);
    assert(crew.ticks == 1 && crew.actors[0].elapsed == 0 && draws == 2);
    assert(!step() && !remaining && draws == 2 && crew.calls == 2);
    assert(crew.actors[0].waitTicks == 1 && crew.actors[0].elapsed == 1);
    assert(!state.deriTime && state.callValue == 15);
}

static void encouragement(void)
{
    reset(3);
    start(NULL, 0);
    assert(!lookoutCall(&state, &crew, CALL_PRAISE, 0)); // no radio
    plan.tools = 1UL << (9527 - MARKET_TOOL);
    start(NULL, 0);
    assert(!lookoutCall(&state, &crew, CALL_COUNT, 0));
    assert(!lookoutCall(&state, &crew, CALL_HURRY, 0)); // Matt excluded for 3+
    assert(!lookoutCall(&state, &crew, CALL_HURRY, 3));
    assert(!crew.calls && !state.callValue);

    // tcCalcCallValue: exact thresholds and signed fallback, before the
    // five-second mood sample. At second 254, perfect = 255 - DeriTime.
    static const struct {
        unsigned message, perfect, calls, nerves;
        int good, known;
    } cases[] = {
        {CALL_PRAISE, 255, 0, 0, 55, 127}, {CALL_PRAISE, 255, 1, 0, 25, 127},
        {CALL_PRAISE, 255, 2, 0, -15, 127}, {CALL_PRAISE, 200, 0, 0, -15, 127},
        {CALL_PUSH, 200, 0, 0, -15, 127}, {CALL_PUSH, 199, 0, 0, 15, 127},
        {CALL_PUSH, 81, 0, 0, 15, 127}, {CALL_PUSH, 80, 0, 0, -15, 127},
        {CALL_HURRY, 80, 0, 255, -15, 127}, {CALL_HURRY, 79, 0, 156, -15, 127},
        {CALL_HURRY, 79, 0, 157, 1, 120}, {CALL_HURRY, 255, 9, 255, 20, 120},
        {CALL_CALM, 79, 0, 101, -15, 127}, {CALL_CALM, 79, 0, 100, 15, 120},
        {CALL_CALM, 80, 0, 0, -15, 127}, {CALL_CALM, 255, UINT16_MAX, 0, 15, 120},
        {CALL_GLUDO, 100, 9, 255, -15, 102}, {CALL_GLUDO, 99, 0, 200, -15, 102},
        {CALL_GLUDO, 99, 0, 201, 50, 96}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i)
    {
        people[2].known = 127;
        people[2].panic = 255 - cases[i].nerves;
        start(NULL, 0);
        crew.ticks = 764;
        state.deriTime = 255 - cases[i].perfect;
        crew.calls = cases[i].calls;
        assert(lookoutCall(&state, &crew, cases[i].message, 2));
        assert(state.callValue == cases[i].good && crew.calls == (uint16_t)(cases[i].calls + 1));
        assert(state.known[2] == cases[i].known && people[2].known == 127);
        assert(crew.ticks == 764 && !crew.flags && state.mood == 158);
    }

    start(NULL, 0);
    state.callValue = 490;
    assert(lookoutCall(&state, &crew, CALL_PRAISE, 0) && state.callValue == 500);
    state.callValue = -490;
    assert(lookoutCall(&state, &crew, CALL_PRAISE, 0) && state.callValue == -500);
    assert(!step() && crew.result == CREW_FINISHED);
    assert(!lookoutCall(&state, &crew, CALL_CALM, 2) && crew.calls == 2);
    start(NULL, 0);
    assert(!crew.calls && !state.callValue && state.known[2] == 127);
}

static int blocked(void *ctx, const CrewActor *a, uint16_t x, uint16_t y)
{
    (void)ctx; (void)a; (void)x; (void)y;
    return 1;
}

static uint16_t locked(void *ctx, uint32_t id)
{
    (void)ctx; (void)id;
    return 0;
}

static void stalls(void)
{
    reset(4);
    job.blocked = blocked;
    job.inspect = locked;
    add(0, CREW_GO, 1, CREW_RIGHT);
    add(1, CREW_OPEN, 1, 123);
    add(2, CREW_CLOSE, 1, 123);
    add(3, CREW_WAIT_SIGNAL, 1, tracks[0].id);
    start(NULL, 0);
    misses = 14 * 4;
    until(14);
    assert(!state.warningCount && state.deriTime == 14 * 9 && !state.fled);
    assert(!step() && state.fled && !state.mood && !crew.flags && !remaining && !misses);
}

static void clocks(void)
{
    reset(1);
    CrewClock clock = {.period = 5};
    job.clocks = &clock;
    job.clockCount = 1;
    add(0, CREW_WAIT, 40, 0);
    const Roll alarm[] = {{2, 0}};
    START(alarm);
    misses = 14;
    until(14);
    crewTick(&crew);
    assert(lookoutClock(&state, &crew) && state.mood < 40 && state.deriTime == 5);
    assert(!lookoutTick(&state, &crew) && !remaining);

    // Praise while still on schedule banks 55 points. The very same alarm
    // then leaves enough morale to stay, with no change to dispatch timing.
    plan.tools = 1UL << (9527 - MARKET_TOOL);
    START(alarm);
    misses = 14;
    until(14);
    assert(lookoutCall(&state, &crew, CALL_PRAISE, 0) && state.callValue == 55);
    assert(state.mood == 158 && crew.ticks == 14);
    crewTick(&crew);
    assert(!lookoutClock(&state, &crew) && state.mood == 61 && state.deriTime == 5);
    assert(crew.alarmSecond == 5 && crew.calls == 1 && !remaining);

    // Starford still checks clocks and waiting lookouts. A timeclock alone
    // is audible, so it does not switch the lookout to the quiet branch.
    job.building = CAMPAIGN_STARFORD;
    const Roll rolls[] = {{2, 0}, {255, 100}, {2500, 1}, {4, 0}};
    START(rolls);
    misses = 14;
    until(14);
    crewTick(&crew);
    assert(!lookoutClock(&state, &crew));
    assert(lookoutTick(&state, &crew) == 1 && !state.quietMask);
    misses = 15;
    until(30);
    assert(!remaining && state.deriTime == 5 && state.mood == 158 && !state.fled);

    reset(1);
    add(0, CREW_GO, 20, CREW_RIGHT);
    for (unsigned base = 35; base <= 36; ++base)
    {
        people[0].mood = base;
        start(NULL, 0);
        until(14);
        assert(!state.fled);
        assert(!step() && state.mood == base + 4 && state.fled == (base == 35));
    }
}

static int work(void *ctx, Crew *c, uint8_t slot)
{
    (void)ctx;
    CrewActor *a = c->actors + slot;
    if (slot != 0) return CREW_SKIP;
    if (a->elapsed == 1) a->action.ticks += 6;
    return CREW_OK;
}

static void deviations(void)
{
    reset(3);
    job.guards = 1;
    job.work = work;
    for (unsigned i = 0; i < 3; ++i) add(i, CREW_GO, 179, CREW_RIGHT);
    add(0, CREW_USE, 258, 123);
    add(1, CREW_USE, 3, tracks[3].id);
    add(2, CREW_TAKE, 3, 123);
    const Roll rolls[] = {{4, 1}, {5, 0}, {2, 1}, {2, 0}};
    START(rolls);
    until(180);
    assert(state.deriTime == 10 + 12 + 4 && state.mood == 158);
    crew.flags |= CREW_ALARM | CREW_TOUCH | CREW_POWER;
    until(183);
    assert(!remaining && state.deriTime == 26 + 30 + 60 && !state.fled);
    until(195);
    assert(state.fled);
}

static void replay(void)
{
    reset(1);
    add(0, CREW_WAIT, 6000, 0);
    for (unsigned run = 0; run < 2; ++run)
    {
        plan.rng = 42;
        plan.context = &plan.rng;
        plan.randomBelow = gameDrawBelow;
        assert(crewInit(&crew, &job) && lookoutInit(&state, &plan));
        assert(state.randomBelow && !state.warningCount && !state.deriTime && !state.fled);
        until(1129);
        assert(step() == 1 && state.deriTime == 47);
        until(6001);
        assert(state.warningCount == 1 && plan.rng == 548281309 && !crew.flags);
    }
    assert(lookoutInit(&state, &plan));
    state.callValue = 500;
    state.warningCount = 1;
    crew.ticks = 6015;
    assert(!lookoutClock(&state, &crew) && state.mood == 138); // cap before warning
    state.callValue = -500;
    crew.ticks += 15;
    assert(lookoutClock(&state, &crew) && !state.mood);
    assert(lookoutInit(&state, &plan));
    crew.ticks = UINT32_MAX;
    state.deriTime = 1;
    assert(!lookoutClock(&state, &crew) && state.mood == 158);
    plan.people[0] = NULL;
    assert(!lookoutInit(&state, &plan));
}

int main(void)
{
    tower();
    radio();
    encouragement();
    stalls();
    clocks();
    deviations();
    replay();
    puts("Lookout checks passed");
    return 0;
}
