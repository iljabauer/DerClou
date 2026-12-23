#include "panel.h"
#include "random_game.h"
#include "residents.h"
#include "b3_cases.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

// Match each prescribed SDL pair through the real gameplay RNG. Check its
// state afterwards as well, including when neither drawn person moves.
static uint32_t prescribe(Campaign *c, uint16_t first, uint16_t second)
{
    for (uint32_t seed = 1; seed < 1000000; ++seed)
    {
        uint32_t rng = seed;
        if (9802 + gameDraw(&rng, 57) != first) continue;
        if (9802 + gameDraw(&rng, 57) != second) continue;
        c->rng = seed;
        return rng;
    }
    assert(0);
    return 0;
}

static void checkHere(const Campaign *c, unsigned location, const uint16_t expected[4])
{
    uint16_t ids[4] = {0};
    assert(residentsValid(c));
    assert(residentsHere(c, location, ids, 4) < 4);
    assert(!memcmp(ids, expected, sizeof ids));
    for (unsigned i = 0; ids[i]; ++i) assert(residentsLocation(c, ids[i]) == location);
}

static void fixture(const B3Case *test)
{
    Campaign c;
    if (test->firstJob) assert(campaignCheckpoint(&c, 1, 0, CAMPAIGN_LONDON, 0, 1));
    else campaignInit(&c);
    assert(c.rng == CAMPAIGN_INITIAL_RNG);
    c.day = test->day;
    c.minute = test->minute;
    unsigned here = test->location;
    residentsMenu(&c, here);
    checkHere(&c, here, test->start);
    ResidentWait wait = {0};
    for (unsigned i = 0; i < test->stepCount; ++i)
    {
        const B3Step *s = &b3Steps[test->firstStep + i];
        uint32_t rng = prescribe(&c, s->person[0], s->person[1]);
        if (test->advance < 0)
        {
            unsigned result = residentsWait(&c, here, &wait);
            assert(result == (s->arrival * RESIDENT_ARRIVAL | s->cap * RESIDENT_LIMIT));
            assert(wait.hours == i + 1);
        }
        else campaignAdvance(&c, test->advance);
        assert(c.rng == rng && c.day == s->day && c.minute == s->minute);
        for (unsigned j = 0; j < 2; ++j)
            assert(residentsLocation(&c, s->person[j]) == (s->at[j] < 0 ? LONDON_NONE : s->at[j]));
        checkHere(&c, here, s->here);
    }
    if (test->stop == 'T')
    {
        Campaign before = c;
        assert(residentsWait(&c, here, &wait) == RESIDENT_LIMIT);
        assert(!memcmp(&c, &before, sizeof c));
    }
    uint32_t rng = c.rng;
    assert(!!residentsMenu(&c, here) == !!test->talk[0]);
    checkHere(&c, here, test->talk);
    assert(c.rng == rng);
}

static void data(void)
{
    Campaign c;
    campaignInit(&c);
    unsigned placed = 0, roaming = 0, likes = 0;
    for (uint16_t p = MARKET_MATT; p < MARKET_MATT + MARKET_PEOPLE; ++p)
    {
        placed += residentsLocation(&c, p) != LONDON_NONE;
        roaming += !!campaignResident(&c, p);
        for (unsigned i = 0; residentsPreference(p, i) != LONDON_NONE; ++i) ++likes;
    }
    assert(placed == 12 && roaming == 18 && likes == 138);
    assert(!campaignResident(&c, 9817) && residentsLocation(&c, 9817) == 19);
    assert(!residentsPlace(&c, MARKET_MATT, LONDON_WALRUS));
    assert(!residentsPlace(&c, 9859, LONDON_PUB));
    assert(!residentsPlace(&c, 9840, LONDON_NONE));
    assert(residentsPreference(9800, 0) == LONDON_NONE);
    assert(residentsLocation(&c, 9800) == LONDON_NONE);

    // Fill every slot, replace the oldest entry, truncate just the output
    // list and ensure duplicate people, gaps and invalid codes are rejected.
    for (uint16_t p = 9802; p <= 9858; ++p) assert(residentsPlace(&c, p, LONDON_WALRUS));
    assert(residentsValid(&c) && residentsHere(&c, LONDON_WALRUS, 0, 0) == 57);
    uint16_t ids[2] = {0};
    uint8_t old = c.placements[56];
    assert(residentsPlace(&c, 9802, RESIDENT_NIRVANA));
    assert(residentsHere(&c, LONDON_WALRUS, ids, 1) == 56 && ids[0] == 9858 && !ids[1]);
    assert(residentsValid(&c) && residentsLocation(&c, 9802) == RESIDENT_NIRVANA);
    c.placements[56] = old;
    assert(!residentsValid(&c));
    c.placements[56] = 255;
    assert(!residentsValid(&c));
    residentsInit(&c);
    c.placements[0] = 0;
    assert(!residentsValid(&c));
    residentsInit(&c);
    c.placements[11] = 0;
    assert(!residentsValid(&c));
}

static void scripted(void)
{
    Campaign c;
    campaignInit(&c);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_RESIDENT, .value = 9817});
    assert(residentsLocation(&c, 9817) == RESIDENT_NIRVANA);
    assert(campaignCheckpoint(&c, 1, 0, CAMPAIGN_LONDON, 0, 1));
    assert(residentsPlace(&c, 9842, LONDON_PUB));
    c.contacts.people[9842 - MARKET_MATT].flags |= MARKET_KNOWS;
    campaignRetain(&c, CAMPAIGN_BONES, 1300);
    assert(campaignHotel(&c) == CAMPAIGN_SOLD_BONES);
    assert(!campaignResident(&c, 9842) && residentsLocation(&c, 9842) == RESIDENT_NIRVANA);
    assert(campaignCheckpoint(&c, 511, 0, CAMPAIGN_FLIGHT, 0, 1));
    assert(residentsLocation(&c, 9822) == RESIDENT_NIRVANA);
    assert(residentsLocation(&c, 9823) == RESIDENT_NIRVANA);
    assert(residentsLocation(&c, 9847) == RESIDENT_NIRVANA);

    // Check an uninterrupted sequence against repeated one-minute calls.
    campaignInit(&c);
    Campaign expected = c;
    for (unsigned i = 0; i < 793; ++i) campaignAdvance(&expected, 1);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_TIME, .value = 793});
    assert(c.rng == expected.rng && !memcmp(c.placements, expected.placements, sizeof c.placements));
    campaignAdvance(&expected, 1439);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_TIME, .value = 1439});
    assert(c.rng == expected.rng && c.day == expected.day && c.minute == expected.minute);
}

static void shops(void)
{
    Campaign c;
    campaignInit(&c);
    c.minute = 1000;
    assert(residentsPlace(&c, MARKET_MARY, LONDON_WALRUS));
    residentsShop(&c, LONDON_TOOLS, 1);
    assert(!campaignResident(&c, MARKET_MARY));
    prescribe(&c, MARKET_MARY, 9845);
    campaignAdvance(&c, 9);
    assert(residentsLocation(&c, MARKET_MARY) == LONDON_TOOLS);
    residentsShop(&c, LONDON_TOOLS, 0);
    assert(campaignResident(&c, MARKET_MARY));
    prescribe(&c, MARKET_MARY, 9845);
    campaignAdvance(&c, 9);
    assert(residentsLocation(&c, MARKET_MARY) == LONDON_WALRUS);
    residentsMenu(&c, LONDON_HOLLAND);
    residentsShop(&c, LONDON_PARKER, 1);
    prescribe(&c, MARKET_MALOYA, MARKET_POOLY);
    campaignAdvance(&c, 11);
    for (unsigned i = 0; i < MARKET_DEALERS; ++i)
    {
        const MarketDealer *d = &marketDealers[i];
        assert(!campaignResident(&c, d->person) && residentsLocation(&c, d->person) == d->location);
    }
    residentsShop(&c, LONDON_PARKER, 0);
    for (unsigned i = 0; i < MARKET_DEALERS; ++i) assert(campaignResident(&c, marketDealers[i].person));
}

int main(void)
{
    data();
    scripted();
    shops();
    for (unsigned i = 0; i < B3_CASE_COUNT; ++i) fixture(&b3Cases[i]);
    printf("Residents: %zu Profi SDL cases, %zu advances; placement, shop and story checks passed\n",
           B3_CASE_COUNT, sizeof b3Steps / sizeof *b3Steps);
    return 0;
}
