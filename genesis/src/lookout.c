#include "lookout.h"
#include "job.h"
#include "campaign.h"

static uint16_t draw(Lookout *s, uint16_t limit)
{
    if (s->randomBelow) return s->randomBelow(s->context, limit);
    return crewDraw(&s->seed, limit);
}

static void deviation(Lookout *s, uint32_t seconds)
{
    if (seconds > UINT32_MAX - s->deriTime) s->deriTime = UINT32_MAX;
    else s->deriTime += seconds;
}

// dataappl.c:tcIsPlanPerfect. The timer is whole seconds, not action ticks.
static int quality(const Lookout *s, uint32_t time)
{
    uint32_t total = time + 1;
    uint32_t good = s->deriTime < total ? total - s->deriTime : 0;
    int32_t perfect = 0;
    if (good <= UINT32_MAX / 255) perfect = (int32_t)(255 * good / total);
    else
    {
        // A missed signal can wait indefinitely. Divide 255 * good by
        // total a bit at a time. With good < total the largest intermediate
        // is 3 * total - 3; for good == total the remainder stays zero.
        uint32_t remainder = 0;
        for (unsigned i = 0; i < 8; ++i)
        {
            perfect *= 2;
            remainder = 2 * remainder + good;
            while (remainder >= total) { remainder -= total; ++perfect; }
        }
    }
    perfect += s->callValue;
    if (perfect > 255) perfect = 255;
    perfect -= 35 * (int32_t)s->warningCount;
    return perfect > 0 ? (int)perfect : 0;
}

// tcGetTeamMood and CalcValue, preserving both signed truncations.
static uint8_t teamMood(const Lookout *s, uint32_t time)
{
    int factor = quality(s, time) * 20 / 35;
    int change = (factor - 128) * 100 / 127;
    int mood = s->baseMood + s->baseMood * change / 100;
    return mood > 255 ? 255 : (uint8_t)mood;
}

int lookoutInit(Lookout *s, const JobPlan *plan, uint32_t seed)
{
    if (!s || !plan || !plan->burglars || plan->burglars > CREW_BURGLARS) return 0;
    *s = (Lookout){.seed = seed ? seed : 1};
    s->radio = (plan->tools & (1UL << (9527 - MARKET_TOOL))) != 0;
    unsigned sum = 0;
    for (unsigned i = 0; i < plan->burglars; ++i)
    {
        const MarketPerson *p = plan->people[i];
        if (!p) return 0;
        sum += p->mood;
        s->skill[i] = p->ability[5]; // Ability_Aufpassen (178); absent relations are zero
        s->nerves[i] = 255 - p->panic;
        s->known[i] = p->known;
    }
    s->baseMood = (uint8_t)(sum / plan->burglars);
    s->mood = teamMood(s, 0);
    return 1;
}

// player.c:plPlayer calls tcCalcCallValue before incrementing Search.CallCount.
// The count includes earlier ACTION_SIGNALs. Only those roll for interception.
int lookoutCall(Lookout *s, Crew *c, unsigned message, unsigned slot)
{
    unsigned count = c->job->burglars;
    if (!s->radio || s->fled || c->result != CREW_RUNNING || message >= CALL_COUNT ||
        slot >= count || (message >= CALL_HURRY && (count < 2 || (count > 2 && !slot)))) return 0;
    int perfect = quality(s, c->ticks / 3);
    int weight = c->calls < 9 ? 255 - 30 * c->calls : 0;
    int situation = (int32_t)perfect * weight / 255;
    int nerves = s->nerves[slot];
    int good = -15;
    switch (message)
    {
        case CALL_PRAISE:
            if (situation > 200) good = situation - 200;
            break;
        case CALL_PUSH:
            if (situation > 80 && situation < 200) good = 15;
            break;
        case CALL_HURRY:
            if (situation < 80 && nerves + situation > 235) good = nerves + situation - 235;
            break;
        case CALL_CALM:
            if (situation < 80 && nerves + situation < 180) good = 15;
            break;
        case CALL_GLUDO:
            if (perfect < 100 && nerves > 200) good = 50;
            // CalcValue(Known, 0, 255, 0, 20), even if the insult backfires.
            s->known[slot] -= s->known[slot] * 20 / 100;
            break;
    }
    if (good > 0 && message >= CALL_HURRY) s->known[slot] -= s->known[slot] * 6 / 100;
    int value = s->callValue + good;
    s->callValue = value < -500 ? -500 : value > 500 ? 500 : value;
    ++c->calls;
    return 1;
}

int lookoutClock(Lookout *s, const Crew *c)
{
    if (s->fled || c->ticks == s->ticks) return s->fled;
    // Time clocks are the only audible alarm checked before the mood test.
    if ((c->flags & CREW_TIMECLOCK) && !(s->flags & CREW_TIMECLOCK))
    {
        deviation(s, c->ticks / 3 / (1 + draw(s, 2)));
        s->flags |= CREW_TIMECLOCK;
    }
    if (c->job->building != CAMPAIGN_STARFORD && c->ticks % 15 == 0)
    {
        s->mood = teamMood(s, c->ticks / 3);
        s->fled = s->mood < 40;
    }
    return s->fled;
}

// player.c:CheckSurrounding and dataappl.c:tc[Wrong]WatchDogWarning.
// Only a quiet alarm selects the detection branch, even with a siren.
static int warning(Lookout *s, unsigned skill, int quiet)
{
    if (!skill) return 0;
    if (!quiet) return draw(s, 255) > skill && draw(s, (uint16_t)(skill * 50)) == 1;
    unsigned sum = draw(s, 200);
    sum += draw(s, 200);
    sum += draw(s, 200);
    return skill > sum && draw(s, 40) == 1;
}

// An ignored action jumps to its end without a work tick. A missed guard
// has a different penalty. Compare successful USE extensions with the
// immutable 11-byte crewWrite record; live editor actions have no record.
static void workDeviation(Lookout *s, const Crew *c, unsigned slot, int worked)
{
    const CrewActor *a = &c->actors[slot];
    const CrewJob *j = c->job;
    if (!worked && a->elapsed == a->action.ticks)
    {
        if (a->action.type == CREW_USE)
            for (unsigned i = j->burglars; i < j->burglars + j->guards; ++i)
                if (a->action.target == j->tracks[i].id)
                {
                    deviation(s, c->ticks / 3 / (4 + draw(s, 4)));
                    return;
                }
        deviation(s, c->ticks / 3 / (15 + draw(s, 5)));
    }
    else if (worked && a->action.type == CREW_USE && a->elapsed == 1 && a->next >= 11)
    {
        const CrewTrack *track = j->tracks + slot;
        if (!track->data || a->next > track->size) return;
        const uint8_t *record = track->data + (a->next - 11);
        unsigned planned = (unsigned)record[1] << 8 | record[2];
        if (a->action.ticks > planned) deviation(s, (uint32_t)(a->action.ticks - planned) * 5 / 3);
    }
}

uint8_t lookoutTick(Lookout *s, const Crew *c)
{
    s->quietMask = 0;
    if (c->ticks == s->ticks || lookoutClock(s, c)) return 0;
    s->ticks = c->ticks;
    uint16_t fresh = c->flags & ~s->flags;
    s->flags = c->flags;
    // Loudness, patrol and timer precede all handlers. Radio starts inside
    // a handler. If several send simultaneously the snapshot only tells us
    // that one was intercepted; use the first sender in slot order.
    int quiet = c->flags & CREW_QUIET;
    if ((fresh & CREW_QUIET) && (fresh & CREW_RADIO) &&
        !(fresh & (CREW_LOUD | CREW_PATROL | CREW_TIMER))) quiet = 0;
    uint8_t mask = 0;
    for (unsigned i = 0; i < c->job->burglars; ++i)
    {
        const CrewActor *a = &c->actors[i];
        if (a->ended) continue;
        unsigned type = a->action.type;
        if ((fresh & CREW_RADIO) && type == CREW_SIGNAL && a->elapsed == 1) quiet = 1;
        if (a->waitTicks != s->waitTicks[i])
        {
            s->waitTicks[i] = a->waitTicks;
            // UnableToWork is not called for generic busy USE/TAKE/DROP retries.
            int blocked = type == CREW_GO || type == CREW_OPEN || type == CREW_CLOSE;
            if (!blocked && type != CREW_WAIT && type != CREW_WAIT_SIGNAL) continue;
            if (warning(s, s->skill[i], quiet))
            {
                uint8_t bit = (uint8_t)(1u << i);
                mask |= bit;
                if (quiet) s->quietMask |= bit;
                deviation(s, c->ticks / 3 / (6 + draw(s, 4)));
                if (s->warningCount < UINT16_MAX) ++s->warningCount;
            }
            if (blocked) deviation(s, 3);
        }
        else if (type >= CREW_USE && type <= CREW_CLOSE)
        {
            workDeviation(s, c, i, a->workTicks != s->workTicks[i]);
            s->workTicks[i] = a->workTicks;
        }
    }
    // Other audible sources arise during handlers, after this tick's mood
    // sample. Only the first alarm of each kind adds PLANING_DERI_ALARM.
    unsigned alarms = fresh & (CREW_TOUCH | CREW_POWER | CREW_MICRO | CREW_GUARD);
    while (alarms)
    {
        deviation(s, c->ticks / 3 / (1 + draw(s, 2)));
        alarms &= alarms - 1;
    }
    return mask;
}
