#include "campaign.h"
#include "panel.h"
#include <assert.h>
#include <stdio.h>

// Host link: campaign.c narrative.c market.c, with the generated ROM tables.
void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

typedef struct { Campaign *c; unsigned answers; } Responses;

static int opening(void *context, const NarrativeEvent *e)
{
    Responses *o = context;
    if (e->kind == NARRATIVE_CHOICE)
    {
        int answer = o->answers % 10;
        o->answers /= 10;
        return answer;
    }
    campaignOpening(o->c, e);
    return 0;
}

static void start(Campaign *c, unsigned answers)
{
    campaignInit(c);
    assert(campaignTaxi(c, 58) && campaignTaxi(c, 0) && !campaignTaxi(c, 10));
    assert(!campaignBuilding(c, 509020UL) && !campaignBuilding(c, 509100UL));
    Responses o = {c, 10}; // persuade the hotelier on credit (0,1)
    NarrativeFacts facts = {.money = 3};
    assert(narrativePlay(NARRATIVE_ARRIVAL, &facts, opening, &o) == NARRATIVE_START);
    assert(narrativePlay(NARRATIVE_HOTEL, &facts, opening, &o));
    assert(c->room == 2 && campaignTaxi(c, 1) && campaignTaxi(c, 2));
    assert(narrativePlay(NARRATIVE_MAMI, &facts, opening, &o));
    o.answers = answers;
    assert(narrativePlay(NARRATIVE_BRIGGS, &facts, opening, &o));
    assert(campaignTaxi(c, 10) && campaignTaxi(c, 68) && !campaignTaxi(c, 22));
}

// Use TCSTORY.PC's dispatch order, locations and exclusions, rather than
// forcing milestone numbers into a prepared history.
static uint8_t visit(Campaign *c, uint8_t at, uint32_t expected, unsigned choice)
{
    uint32_t scene = narrativeInterrupt(&c->history, narrativeLocation(at)->id, at, 0, 0);
    if (scene != expected) fprintf(stderr, "at %u: expected %u, got %u\n", at, expected, scene);
    assert(scene == expected);
    return campaignScene(c, scene, at, choice);
}

static const PoliceReport escaped = {.escape = POLICE_ESCAPED, .minutes = 90};

static void job(Campaign *c, uint32_t id, unsigned n, uint16_t car)
{
    assert(campaignCheck(c, id, car, 9801) == CAMPAIGN_READY);
    uint8_t at = campaignFinish(c, id, car, 9801, &escaped, 0);
    assert(at == (n == 3 ? 58 : 3));
    assert(campaignBuilding(c, id)->completed && !campaignBuilding(c, id)->has);
    assert(!campaignInvestigate(c, id, 255, 0));
    assert(c->burglaries == n && c->milestone == n - 1);
    uint32_t pending = campaignPending(c);
    assert(pending && narrativeCount(&c->history, NARRATIVE_SEARCH) == 1);
    assert(campaignScene(c, pending, 51, 0) == LONDON_NONE);
    assert(campaignFinish(c, id, car, 9801, &escaped, 0) == LONDON_NONE);
    assert(visit(c, at, pending, 0) == (n == 4 ? 7 : at));
    assert(!campaignPending(c) && c->milestone == n);
    assert(!narrativeCount(&c->history, NARRATIVE_SEARCH));
    assert(campaignScene(c, pending, at, 0) == LONDON_NONE);
}

static void failures(void)
{
    Campaign c;
    start(&c, 1);
    assert(c.ending == CAMPAIGN_MONASTERY);
    start(&c, 11);
    assert(!c.ending && c.loot[9634 - MARKET_LOOT] == 320 && !c.shop.owned.cars);
    assert(!campaignBuilding(&c, 509000UL)->has && campaignInvestigate(&c, 509000UL, 10, 0));
    assert(visit(&c, 3, 31457280UL, 2) == 3);

    start(&c, 0);
    PoliceReport report = {0};
    assert(campaignFinish(&c, 509000UL, 15, 9801, &report, 0) == LONDON_NONE);
    assert(!c.ending && campaignTaxi(&c, 10));
    report.escape = POLICE_NOT_ESCAPED;
    assert(campaignFinish(&c, 509000UL, 15, 9801, &report, 0) == LONDON_NONE);
    assert(c.ending == CAMPAIGN_PRISON && c.day == 719792UL && !c.burglaries && !campaignTaxi(&c, 10));
    start(&c, 0);
    report = escaped;
    report.caught = 1;
    assert(campaignFinish(&c, 509000UL, 15, 9801, &report, 0) == LONDON_NONE);
    assert(c.ending == CAMPAIGN_PRISON && c.burglaries == 1 && !campaignPending(&c));
    start(&c, 0);
    report = escaped;
    report.carFound = 1;
    assert(campaignFinish(&c, 509000UL, 15, 9801, &report, 0) == LONDON_NONE);
    assert(c.ending == CAMPAIGN_DEADLOCK && !c.shop.owned.cars && !campaignTaxi(&c, 22));
    start(&c, 0);
    MarketContact *p = marketContact(&c.contacts, 9836);
    p->flags |= MARKET_JOIN | MARKET_CREW;
    assert(campaignResident(&c, 9836));
    report = escaped;
    report.people[1].status = POLICE_FLED;
    report.people[1].known = 90;
    assert(campaignFinish(&c, 509000UL, 15, 9836, &report, 0) == 3);
    assert(!campaignResident(&c, 9836) && p->known == 90 && !(p->flags & MARKET_CREW));
}

static void firstFive(Campaign *c)
{
    start(c, 0);
    assert(c->wallet.money == 18 && marketHas(&c->shop.owned, 15));
    assert(campaignBuilding(c, 509000UL)->strike == 5 && campaignBuilding(c, 509000UL)->exactlyness == 255);
    assert(!campaignInvestigate(c, 509006UL, 128, 0));
    assert(!campaignResident(c, 9842) && campaignResident(c, 9822));
    job(c, 509000UL, 1, 15);
    assert(campaignResident(c, 9842) && campaignTaxi(c, 22) && campaignTaxi(c, 75) && !campaignTaxi(c, 10));
    assert(marketHas(&c->shop.stock, 9512));
    assert(visit(c, 3, 25427968UL, 0) == 3);
    assert(visit(c, 3, 31457280UL, 0) == 3);
    assert(visit(c, 3, 46399488UL, 0) == 3);
    Campaign sailor = *c;
    assert(visit(&sailor, 0, 25165824UL, 0) == LONDON_NONE && sailor.ending == CAMPAIGN_PRISON);
    assert(visit(c, 0, 25165824UL, 1) == 0 && !c->ending);
    assert(campaignInvestigate(c, 509006UL, 127, 254));
    assert(campaignCheck(c, 509006UL, 15, 9801) == CAMPAIGN_NO_KNOWLEDGE);
    assert(campaignInvestigate(c, 509006UL, 1, 2) && campaignBuilding(c, 509006UL)->strike == 255);
    assert(campaignCheck(c, 509006UL, 15, 0) == CAMPAIGN_NO_DRIVER);
    c->loot[CAMPAIGN_BONES - MARKET_LOOT] = 1300;
    job(c, 509006UL, 2, 15);
    assert(!campaignTaxi(c, 22) && campaignTaxi(c, 72) && !campaignHotel(c));
    c->contacts.people[9842 - MARKET_MATT].flags |= MARKET_KNOWS;
    c->share = 72;
    assert(campaignHotel(c) == CAMPAIGN_SOLD_BONES && !campaignHotel(c));
    assert(c->wallet.stolen == 2000 && c->wallet.myStolen == 1440 && !campaignResident(c, 9842));
    assert(campaignInvestigate(c, 509103UL, 255, 0));
    assert(campaignCheck(c, 509103UL, 15, 9801) == CAMPAIGN_NO_FIAT);
    assert(campaignInvestigate(c, 509002UL, 200, 1));
    job(c, 509002UL, 3, 15);
    assert(campaignTaxi(c, 74) && !campaignTaxi(c, 79));
    assert(campaignInvestigate(c, 509104UL, 255, 0));
    campaignRetain(c, CAMPAIGN_DOCUMENT, 0); // value zero on disk
    job(c, 509104UL, 4, 15);
    assert(visit(c, 7, 26738688UL, 0) == 7 && !c->ending);
    assert(campaignHotel(c) == CAMPAIGN_PALACE_PLANS && !campaignHotel(c));
    assert(!c->downingDocument && !campaignTaxi(c, 79));
    assert(!campaignInvestigate(c, 509107UL, 10, 0));
    assert(campaignBuilding(c, 509107UL)->strike == 5);
    job(c, 509107UL, 5, 15); // palace access via plans, not by taxi
    assert(visit(c, 52, 28311552UL, 0) == 2);
    assert(visit(c, 7, 27000832UL, 0) == 2);
    assert(!narrativeEligible(&c->history, 28311552UL, 52));
    Campaign dart = *c;
    assert(visit(&dart, 49, 30932992UL, 0) == 7);
    assert(visit(&dart, 7, 31195136UL, 0) == LONDON_NONE && dart.ending == CAMPAIGN_DART);
    c->identityCard = 1;
    assert(visit(c, 49, 30932992UL, 0) == 3);
    assert(visit(c, 7, 31195136UL, 0) == 7 && !c->ending);
}

static void throughNinth(Campaign *c, int romance)
{
    if (romance)
    {
        assert(visit(c, 3, 31981568UL, 0) == 3 && campaignTaxi(c, 61));
        assert(visit(c, 62, 32243712UL, 0) == 61);
        assert(visit(c, 3, 35127296UL, 0) == 3);
        assert(visit(c, 58, 35389440UL, 0) == 58);
        assert(visit(c, 49, 35913728UL, 0) == 49);
    }
    assert(campaignInvestigate(c, 509008UL, 255, 0));
    job(c, 509008UL, 6, 15);
    assert(campaignTaxi(c, 79) && campaignResident(c, 9857));
    assert(!narrativeEligible(&c->history, 32243712UL, 62));
    if (romance)
    {
        assert(visit(c, 3, 36175872UL, 0) == 49);
        assert(visit(c, 49, 36438016UL, 0) == 49 && c->present);
    }
    assert(visit(c, 7, 36962304UL, 0) == (romance ? 2 : 7));
    assert(campaignBuilding(c, CAMPAIGN_TOWER)->exactlyness == (romance ? 175 : 0));
    assert(!campaignBuilding(c, CAMPAIGN_TOWER)->has && !marketHas(&c->shop.stock, 10));
    assert(campaignInvestigate(c, 509013UL, 255, 0));
    job(c, 509013UL, 7, 15);
    assert(marketHas(&c->shop.stock, 10) && campaignResident(c, 9812));
    if (romance)
    {
        assert(visit(c, 3, 38010880UL, 0) == 3);
        assert(visit(c, 62, 38273024UL, 0) == 61);
    }
    assert(campaignInvestigate(c, 509017UL, 255, 0));
    job(c, 509017UL, 8, 15);
    if (romance) assert(visit(c, 61, 39059456UL, 0) == 61);
    assert(c->inLove == romance && campaignTaxi(c, 25));
    uint32_t before = c->wallet.money;
    assert(visit(c, 3, 39321600UL, 0) == 3 && c->wallet.money == before + 15000);
    assert(campaignScene(c, 39321600UL, 3, 0) == LONDON_NONE && c->wallet.money == before + 15000);
    assert(campaignCheck(c, 509103UL, 27, 9801) == CAMPAIGN_NO_JAGUAR);
    assert(marketBuy(&c->shop, &c->wallet.money, 10, marketCar(10)->state) == MARKET_OK);
    assert(campaignCheck(c, 509103UL, 10, 9801) == CAMPAIGN_READY);
    if (romance)
    {
        assert(campaignInvestigate(c, 509007UL, 255, 0));
        c->loot[CAMPAIGN_CASE - MARKET_LOOT] = 200000;
    }
    job(c, romance ? 509007UL : 509103UL, 9, 10);
    assert(c->suitcase == romance && c->minute == 559 && c->phase == CAMPAIGN_FLIGHT);
    assert(campaignActions(c, 1023) == 3 && !campaignResident(c, 9822));
    for (unsigned i = 0; i < LONDON_COUNT; ++i)
        assert(campaignTaxi(c, i) == (i == 1 || (romance && i == 61)));
    assert(visit(c, 0, 44302336UL, 0) == 0);
    if (romance) assert(visit(c, 0, 40370176UL, 0) == 0);
    assert(visit(c, 51, 40108032UL, 0) == 1 && !marketHas(&c->shop.owned, 10));
    if (romance)
    {
        Campaign family = *c;
        assert(visit(&family, 62, 40632320UL, 1) == LONDON_NONE && family.ending == CAMPAIGN_FAMILY);
        assert(visit(c, 62, 40632320UL, 0) == 63);
        assert(visit(c, 63, 44040192UL, 0) == 63);
    }
    else assert(visit(c, 1, 41418752UL, 0) == 63);
    assert(campaignActions(c, 1023) == 1023);
}

static void finale(Campaign *c, int romance)
{
    campaignEnterSouth(c, 0, 0);
    assert(c->day >= 713518UL && c->day < 713547UL);
    assert(!campaignSouth(c, 300) && !c->southMinutes);
    for (unsigned i = 1; i <= 10; ++i)
    {
        unsigned bits = campaignSouth(c, 210);
        assert(bits == (i == 3 ? 1u : i == 5 ? 2u : i == 8 ? 4u : 0u));
    }
    assert(!campaignForced(c) && campaignSouth(c, 180) == 8);
    const CampaignCrew *crew = campaignForced(c);
    assert(crew && crew->people[2] == 9812 && crew->driver == 9832 && !crew->mandatoryPlan);
    assert(c->share == 25 && marketHas(&c->shop.owned, 5) && marketHas(&c->shop.owned, 9527));
    assert(!marketHas(&c->shop.owned, 9528) && campaignBuilding(c, CAMPAIGN_TOWER)->has);
    MarketCar car = *marketCar(5);
    MarketPerson people[4] = {0};
    people[0].ability[1] = 230;
    campaignPrepare(crew, people, &car);
    assert(people[0].ability[1] == 230 && people[0].ability[4] == 251);
    assert(people[2].ability[6] == 255 && people[3].ability[0] == 255 && car.body == 180 && car.strike == 80);
    assert(!campaignFinal(c, CAMPAIGN_TOWER, 0, 0));
    assert(!campaignFinal(c, CAMPAIGN_STARFORD, 2, 1));
    if (romance) c->loot[CAMPAIGN_CROWN - MARKET_LOOT] = 850000;
    assert(campaignFinal(c, CAMPAIGN_TOWER, POLICE_NOT_ESCAPED, 0));
    crew = campaignForced(c);
    assert(c->jewels == romance && c->burglaries == 9 && crew->mandatoryPlan);
    assert(crew->people[1] == 9803 && crew->people[2] == 9805 && crew->people[3] == 9832);
    assert(!(marketContact(&c->contacts, 9812)->flags & MARKET_CREW));
    assert(marketContact(&c->contacts, 9812)->flags & MARKET_JOIN);
    assert(marketContact(&c->contacts, 9803)->flags & MARKET_CREW);
    // Starford car (284,257). Both axes inclusive, Matt outside, others inside.
    CrewActor actors[4] = {{.x=243,.y=257},{.x=244,.y=217},{.x=324,.y=297},{.x=284,.y=257}};
    assert(!campaignStarfordOK(64, 64, 1, actors, 284, 257));
    assert(!campaignStarfordOK(0, 0, 1, actors, 284, 257));
    assert(!campaignStarfordOK(0, 64, 0, actors, 284, 257));
    actors[0].x++;
    assert(!campaignStarfordOK(0, 64, 1, actors, 284, 257));
    actors[0].x--;
    actors[2].y++;
    assert(!campaignStarfordOK(0, 64, 1, actors, 284, 257));
    actors[2].y--;
    int ok = campaignStarfordOK(0, 64, 1, actors, 284, 257);
    assert(ok);
    Campaign bad = *c;
    assert(campaignFinal(&bad, CAMPAIGN_STARFORD, POLICE_ESCAPED, 0) && bad.ending == CAMPAIGN_PRISON);
    assert(campaignFinal(c, CAMPAIGN_STARFORD, POLICE_NOT_ESCAPED, ok));
    assert(c->ending == (romance ? CAMPAIGN_WITH_SABIEN : CAMPAIGN_ALONE));
    assert(!campaignFinal(c, CAMPAIGN_STARFORD, 2, 1));
}

int main(void)
{
    failures();
    Campaign first;
    firstFive(&first);
    for (int romance = 0; romance <= 1; ++romance)
    {
        Campaign c = first;
        throughNinth(&c, romance);
        finale(&c, romance);
    }
    printf("Campaign: nine milestones, both final jobs and all endings passed (%zu bytes)\n", sizeof(Campaign));
    return 0;
}
