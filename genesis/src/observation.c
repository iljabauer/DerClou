#include "observation.h"
#include "observation_data.h"

enum { DAY = 1440 };

typedef struct {
    Campaign *campaign;
    uint32_t building;
    int (*show)(void *, uint16_t, const char *);
    uint16_t (*draw)(void *, uint16_t);
    void *context;
    uint16_t seed;
    uint8_t gain;
} Watch;

static int report(Watch *w, uint16_t minute, const char *text)
{
    int stop = w->show && w->show(w->context, minute, text);
    campaignInvestigate(w->campaign, w->building, w->gain, 0);
    return stop;
}

static void checkStrike(Watch *w)
{
    uint16_t roll;
    if (w->draw) roll = w->draw(w->context, 6);
    else
    {
        // Same generator as mission.c, independent of the burglary sequence.
        w->seed = (uint16_t)(w->seed * 25173u + 13849u);
        roll = (uint32_t)w->seed * 6 >> 16;
    }
    if (roll == 1) campaignInvestigate(w->campaign, w->building, 0, 1);
}

int observeBuilding(Campaign *c, uint32_t building,
                    int (*show)(void *context, uint16_t minute, const char *text),
                    uint16_t (*draw)(void *context, uint16_t exclusive), void *context)
{
    if (!c || c->minute >= DAY) return 0;
    const ObservationSchedule *s = observationSchedule(building);
    if (!s || !s->events) return 0;

    // invest.c scans every line each minute, retaining the last match. Find
    // that index once, including across midnight, and bound a missing match.
    unsigned wait = DAY, next = 0;
    for (unsigned i = 0; i < s->count; ++i)
    {
        const ObservationEvent *e = &s->events[i];
        if (e->minute >= DAY || !e->text || !*e->text) continue;
        unsigned delay = (e->minute + DAY - c->minute) % DAY;
        if (delay <= wait) { wait = delay; next = i; }
    }
    if (wait == DAY || !campaignInvestigate(c, building, 0, 0)) return 0;

    unsigned period = (270 - s->guarding) / 4 + 1;
    Watch watch = {c, building, show, draw, context,
                   (uint16_t)(c->day ^ (c->minute * 257UL) ^ building),
                   255 / ((DAY - 1) / period + s->count + 1) + 3};
    int stop = 0;
    // The search tests patrols AFTER advancing but prints the old time.
    // The matching iteration also checks patrol and strike, without advancing.
    for (unsigned i = 0; i <= wait; ++i)
    {
        uint16_t minute = c->minute;
        if (i < wait) campaignAdvance(c, 1);
        if (c->minute % period == 0) stop = report(&watch, minute, observationPatrol);
        checkStrike(&watch);
    }

    unsigned elapsed = 0;
    while (!stop && elapsed < DAY)
    {
        // Bubble's timeout (INP_TIME, bit 11) is lost in the byte returned by
        // GetExtBubbleActionInfo. A timed-out patrol permits a same-minute line.
        if (c->minute % period == 0) stop = report(&watch, c->minute, observationPatrol);
        const ObservationEvent *e = &s->events[next];
        if (!stop && e->minute == c->minute && e->text && *e->text)
        {
            stop = report(&watch, c->minute, e->text);
            // Follow source order. Duplicate and malformed times can block
            // later lines until the day ends, just like SDL's nextMsg cursor.
            if (++next == s->count) next = 0;
        }
        checkStrike(&watch);
        campaignAdvance(c, 1);
        ++elapsed;
    }
    return elapsed == DAY ? 2 : 1;
}
