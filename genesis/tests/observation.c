#include "observation.h"
#include "observation_data.h"
#include "panel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Host link: observation, observation_data, campaign, residents, market, narrative, portrait.
void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

#define EMMA 509001UL

typedef struct {
    uint16_t minute, clock, draws;
    uint8_t knowledge;
    const char *text;
} Entry;

typedef struct {
    const Campaign *campaign;
    const CampaignBuilding *info;
    unsigned draws, stop, count, patrols;
    Entry log[200];
} Trace;

static uint16_t draw(void *context, uint16_t exclusive)
{
    Trace *t = context;
    assert(exclusive == 6);
    return t->draws++ % 6;
}

static int show(void *context, uint16_t minute, const char *text)
{
    Trace *t = context;
    assert(t->info->has && minute < 1440 && text && *text);
    assert(text != observationFullDay && text != observationPalace);
    assert(t->count < sizeof t->log / sizeof *t->log);
    t->log[t->count++] = (Entry){minute, t->campaign->minute, t->draws, t->info->exactlyness, text};
    if (text == observationPatrol) ++t->patrols;
    return t->count == t->stop;
}

static Trace start(Campaign *c, uint32_t id, uint16_t minute, unsigned stop)
{
    *c = (Campaign){.minute = minute, .day = 712897, .rng = CAMPAIGN_INITIAL_RNG};
    memset(c->taxi, 255, sizeof c->taxi);
    if (id == CAMPAIGN_TOWER)
    {
        c->phase = CAMPAIGN_TOWER_JOB;
        c->buildings[18].has = 1;
    }
    return (Trace){.campaign = c, .info = campaignBuilding(c, id), .stop = stop};
}

static void unavailable(void)
{
    Campaign c;
    campaignInit(&c);
    Trace t = {.campaign = &c};
    assert(!observeBuilding(NULL, EMMA, show, draw, &t));
    assert(!observeBuilding(&c, 509020UL, show, draw, &t));
    assert(!observeBuilding(&c, 509107UL, show, draw, &t));
    assert(!observeBuilding(&c, CAMPAIGN_STARFORD, show, draw, &t));
    assert(!observeBuilding(&c, CAMPAIGN_TOWER, show, draw, &t));
    assert(!observeBuilding(&c, EMMA, show, draw, &t)); // no taxi
    assert(c.minute == 543 && !campaignBuilding(&c, EMMA)->has);
    t = start(&c, EMMA, 1440, 0);
    assert(!observeBuilding(&c, EMMA, show, draw, &t));
    c.minute = 330;
    c.buildings[1].completed = 1;
    assert(!observeBuilding(&c, EMMA, show, draw, &t));
    assert(!t.draws && !t.count && !t.info->has && c.minute == 330);
    assert(c.rng == CAMPAIGN_INITIAL_RNG);
    t = start(&c, CAMPAIGN_TOWER, 160, 1);
    c.buildings[18].has = 0;
    assert(!observeBuilding(&c, CAMPAIGN_TOWER, show, draw, &t));
    assert(!t.draws && !t.count && !t.info->has && c.minute == 160);
}

static void cancellation(void)
{
    Campaign c;
    // At 15:13 the next patrol is at 15:15 (displayed 15:14), but
    // Investigate checks its result only after finding the 15:50 message.
    Trace t = start(&c, EMMA, 913, 1);
    assert(observeBuilding(&c, EMMA, show, draw, &t) == 1);
    assert(t.count == 1 && t.patrols == 1 && t.log[0].minute == 914 && t.log[0].clock == 915);
    assert(t.log[0].draws == 1 && !t.log[0].knowledge && t.draws == 38 && c.minute == 950);
    assert(t.info->exactlyness == 10 && t.info->strike == 7);
    assert(c.rng == 0x681719b7UL); // only residents: 37 advances, no advance on the match
    t = (Trace){.campaign = &c, .info = t.info, .stop = 1};
    assert(observeBuilding(&c, EMMA, show, draw, &t) == 1);
    assert(t.count == 1 && !strcmp(t.log[0].text, "Bobby macht Routinegang"));
    assert(t.log[0].knowledge == 10 && t.draws == 2 && c.minute == 951);
    assert(t.info->exactlyness == 20 && t.info->strike == 8);
    assert(c.rng == 0x29d754c0UL); // one more advance; injected strike rolls consume nothing

    // With live rolls the search draws for residents before each strike,
    // then checks once more at the matching minute (37 * 3 + 1 draws).
    t = start(&c, EMMA, 913, 1);
    assert(observeBuilding(&c, EMMA, show, NULL, &t) == 1);
    assert(c.minute == 950 && t.info->strike == 5 && c.rng == 0x7f5ed555UL);

    // 22:22: two patrols in the search, a third in the main loop, then
    // a scheduled line if the third patrol timed out instead of stopping.
    for (unsigned stop = 2; stop <= 4; ++stop)
    {
        t = start(&c, EMMA, 1341, stop);
        assert(observeBuilding(&c, EMMA, show, draw, &t) == 1);
        assert(t.count == stop && t.patrols == (stop < 4 ? stop : 3));
        assert(t.info->exactlyness == 10 * stop && t.info->strike == 1);
        assert(t.log[0].minute == 1341 && t.log[1].minute == 1342);
        assert(c.minute == (stop == 2 ? 1342 : 1343) && t.draws == (stop == 2 ? 2 : 3));
        if (stop == 4)
        {
            assert(t.log[2].minute == 1342 && t.log[3].minute == 1342);
            assert(t.log[2].draws == 2 && t.log[3].draws == 2);
            assert(t.log[3].knowledge == 30 && t.log[3].text == observationSchedule(EMMA)->events[9].text);
        }
    }
}

static void fullDay(void)
{
    Campaign c;
    // A later search patrol replaces the first answer. Start just before
    // midnight, find 05:30 the next morning, then observe for another day.
    Trace t = start(&c, EMMA, 1439, 1);
    assert(observeBuilding(&c, EMMA, show, draw, &t) == 2);
    assert(c.day == 712899 && c.minute == 330 && t.draws == 1772);
    assert(t.log[0].minute == 1439 && t.log[0].clock == 0);
    assert(t.log[6].minute == 330 && !strcmp(t.log[6].text, "Besitzerin kommt"));
    assert(t.patrols == 30 && t.count == 40 && t.info->exactlyness == 255 && t.info->strike == 255);

    // At the Tower, the second 02:40 entry stalls the cursor. A stop at
    // 08:59 on the final minute still earns the full-day result.
    t = start(&c, CAMPAIGN_TOWER, 540, 143);
    assert(observeBuilding(&c, CAMPAIGN_TOWER, show, draw, &t) == 2);
    assert(t.count == 143 && t.patrols == 131 && t.log[142].minute == 539);
    assert(t.draws == 1441 && t.info->strike == 240 && t.info->exactlyness == 255);
    assert(c.minute == 540 && c.day == 712898);
    // Searching at 02:40 selects the LAST matching entry instead.
    t = start(&c, CAMPAIGN_TOWER, 160, 1);
    assert(observeBuilding(&c, CAMPAIGN_TOWER, show, draw, &t) == 1);
    assert(!strcmp(t.log[0].text, "vom Gel" AE "nde") && t.info->exactlyness == 4);

    // Baker Street's 24:00 and Bulstrode's malformed time never match.
    // At Baker Street a full day can therefore earn only 25 * 9 knowledge.
    const uint32_t ids[] = {509101UL, 509108UL};
    const uint16_t times[] = {1310, 180};
    for (unsigned i = 0; i < 2; ++i)
    {
        t = start(&c, ids[i], times[i], 0);
        assert(observeBuilding(&c, ids[i], show, draw, &t) == 2);
        assert(t.draws == 1441 && t.count == t.patrols + 1 && c.minute == times[i]);
        assert(t.info->exactlyness == (i ? 255 : 225));
    }
}

static void threshold(void)
{
    // The jeweller pays eight points per report. Hit the exact boundary
    // from a fresh file with a car and driver available.
    const uint32_t jeweller = 509002;
    for (unsigned stop = 15; stop <= 16; ++stop)
    {
        Campaign c;
        Trace t = start(&c, jeweller, 450, stop);
        marketSet(&c.shop.owned, 15, 1);
        assert(!t.info->has && !t.info->exactlyness);
        assert(observeBuilding(&c, jeweller, show, draw, &t) == 1);
        assert(t.count == stop && t.info->exactlyness == stop * 8);
        assert(campaignCheck(&c, jeweller, 15, 9802) ==
               (stop == 16 ? CAMPAIGN_READY : CAMPAIGN_NO_KNOWLEDGE));
    }
}

int main(void)
{
    unavailable();
    cancellation();
    fullDay();
    threshold();
    Campaign c;
    Trace t = start(&c, EMMA, 330, 0);
    Campaign repeat = c;
    assert(observeBuilding(&c, EMMA, show, NULL, &t) == 2);
    assert(observeBuilding(&repeat, EMMA, NULL, NULL, NULL) == 2);
    // One search roll, then 1440 strike rolls each followed by two resident draws.
    assert(t.info->strike == 228 && campaignBuilding(&repeat, EMMA)->strike == 228);
    assert(c.rng == 0x897f0c1dUL && repeat.rng == c.rng);
    puts("Observation: initial search, patrols, stops, strike, knowledge and full days passed");
    return 0;
}
