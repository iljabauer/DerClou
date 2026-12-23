// Host panel driver for continuing London trade and organization.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "agency.h"
#include "chapters.h"
#include "panel.h"
#include "travel.h"

static const char *script;
static char rows[10][41];
static unsigned short held, repeat;
static int seats, jaguar, abbey, declined, empty, result, unavailable;
static int pages, toolPages, carPages;
extern unsigned short shownPortrait;

// Chapter tests cover the actual destinations after Gludo's visits.
static int afraid;
unsigned short chaptersArrive(Campaign *c, unsigned short location)
{
    assert(c && marketDealer(location));
    return afraid ? LONDON_HOLLAND : location;
}

void travelScene(unsigned short location) { assert(location < LONDON_COUNT); }
void panelClear(void)
{
    for (unsigned y = 0; y < 10; ++y) memset(rows[y], ' ', 40);
}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    while (*text)
    {
        unsigned char glyph = *text++;
        assert(glyph >= 32 && glyph < PANEL_FONT_COUNT + 32);
        assert(rows[y][x] == ' ');
        rows[y][x++] = glyph;
    }
}
void panelShow(void)
{
    if (strstr(rows[0], "Mary Bolton"))
    {
        assert(shownPortrait == 136 && rows[1][1] != ' ');
        ++pages;
    }
    if (strstr(rows[0], "Mary / Werkzeuge"))
    {
        assert(strstr(rows[2], "Dietrich"));
        if (!toolPages) assert(strstr(rows[3], "$16") && strstr(rows[6], "Schl" OE "sser") && strstr(rows[6], "100"));
        else assert(strstr(rows[4], "Mauertor") && strstr(rows[4], "00:20"));
        ++toolPages;
    }
    if (strstr(rows[0], "Marc / Autos"))
    {
        assert(strstr(rows[2], "Fiat Topolino 1936"));
        if (!carPages) assert(strstr(rows[3], "$260") && strstr(rows[7], "2250000"));
        else assert(strstr(rows[3], "Gesamtzustand") && strstr(rows[3], "40"));
        ++carPages;
    }
    if (strstr(rows[8], "Zu wenige")) ++seats;
    if (strstr(rows[4], "Niemand verf")) ++unavailable;
    if (strstr(rows[8], "Jaguar")) ++jaguar;
    if (strstr(rows[8], "Fiat 634")) ++abbey;
    if (strstr(rows[7], "Kein Interesse")) ++declined;
    if (strstr(rows[4], "Keine Beute")) ++empty;
    if (strstr(rows[8], "Ausgezahlt")) ++result;
}
unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    if (repeat) { --repeat; return held; }
    if (held) return held = 0;
    repeat = 2;
    switch (*script++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'L': return held = PAD_LEFT;
        case 'R': return held = PAD_RIGHT;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'S': return held = PAD_START;
        default: fprintf(stderr, "Unexpected prompt: %s\n", rows[0]); assert(0); return 0;
    }
}

static void trade(Campaign *c, const char *keys)
{
    script = keys;
    agencyTrade(c);
    assert(!*script);
}

static CampaignCrew choose(Campaign *c, uint32_t building, const char *keys, int ok)
{
    CampaignCrew crew = {.building = 42};
    Campaign before = *c;
    script = keys;
    assert(agencyCrew(c, building, &crew) == ok && !*script);
    if (!ok) assert(crew.building == 42 && !memcmp(c, &before, sizeof(before)));
    else
    {
        assert(crew.building == building && !crew.mandatoryPlan && crew.people[0] == MARKET_MATT);
        assert(campaignCheck(c, building, crew.car, crew.driver) == CAMPAIGN_READY);
        assert(marketPerson(crew.driver)->ability[0]);
        assert(c->contacts.jobOffers == before.contacts.jobOffers);
        assert(c->contacts.popularity == before.contacts.popularity);
        assert(c->share == before.share);
        int n = 0, driving = 0;
        for (int i = 0; i < MARKET_PEOPLE; ++i)
        {
            if (!(c->contacts.people[i].flags & MARKET_CREW)) continue;
            assert(before.contacts.people[i].flags & MARKET_JOIN);
            assert(n < 4 && crew.people[n] == MARKET_MATT + i);
            if (crew.people[n] == crew.driver) driving = 1;
            ++n;
        }
        assert(driving && n <= marketCar(crew.car)->seats);
        while (n < 4) assert(!crew.people[n++]);
    }
    return crew;
}

static void commerce(void)
{
    Campaign c;
    campaignInit(&c);
    c.wallet.money = 18;
    marketSet(&c.shop.owned, 15, 1);
    trade(&c, "ADDD" "AADA" "BB"); // crowbar, duplicate, unaffordable battery
    assert(c.wallet.money == 12 && marketHas(&c.shop.owned, 9510));
    assert(c.rng == 0xe02e553eUL); // only two resident draws for the visit
    trade(&c, "ACABB");
    assert(c.wallet.money == 18 && !marketHas(&c.shop.owned, 9510));
    assert(c.rng == 0xf989d237UL); // two rolls from Mary's max macro, then two resident draws
    trade(&c, "DA" "CA" "CDDDABB"); // sell 1940 Fiat for 421 and buy 1936 Fiat for 260
    assert(c.wallet.money == 179 && marketHas(&c.shop.owned, 14) && marketHas(&c.shop.stock, 15));
    assert(c.minute == 543 + 18 + 108 + 7 + 9);
    assert(c.rng == 0xf918a8b4UL); // sale, purchase prompt and visit: residents only
    c.share = 53;
    campaignRetain(&c, 9602, 190);
    Campaign before = c;
    afraid = 1;
    trade(&c, "DDAB");
    assert(!narrativeCount(&c.history, londonSceneId(LONDON_MALOYA)));
    assert(!memcmp(&c, &before, sizeof c));
    afraid = 0;
    // Each visit draws once per loot category (even a refusal), then twice for residents.
    trade(&c, "UAABB"); // Parker refuses cash
    assert(declined && c.loot[2] == 190 && c.rng == 0x0c1870b8UL);
    trade(&c, "DDAAABB"); // Maloya, one sale even with an extra press
    assert(narrativeCount(&c.history, londonSceneId(LONDON_MALOYA)) == 1);
    assert(!c.loot[2] && c.wallet.stolen == 165 && c.wallet.myStolen == 87 && result == 1);
    assert(c.wallet.money == 266 && empty && c.rng == 0x761dc0deUL);
    campaignRetain(&c, 9633, 255);
    campaignRetain(&c, 9603, 255);
    trade(&c, "DDDAAABB"); // Pooly: common and named jewels at one frozen rate
    assert(c.wallet.stolen == 165 + 2 * 211 && c.wallet.myStolen == 87 + 2 * 111);
    assert(!c.loot[33] && !c.loot[3] && c.rng == 0x84d44cbfUL);
    assert(marketContact(&c.contacts, MARKET_POOLY)->known == 40);
    campaignRetain(&c, 9607, 100000);
    trade(&c, "UAABB"); // Parker buys historical art
    assert(!c.loot[7] && c.wallet.money == 48915 && c.wallet.stolen == 91959 && c.wallet.myStolen == 48736);
    assert(c.rng == 0x02e9f4a2UL);
    campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
    trade(&c, "DDABB");
    assert(c.downingDocument && campaignHotel(&c) == CAMPAIGN_PALACE_PLANS);
}

static void explanations(void)
{
    Campaign c;
    campaignInit(&c);
    c.wallet.money = 10000;
    c.shop.stock.tools = 0;
    for (unsigned id = MARKET_TOOL; id < MARKET_TOOL + MARKET_TOOLS; ++id)
    {
        if (id == 9501 || id == 9525) continue;
        marketSet(&c.shop.stock, id, 1);
        pages = 0;
        script = "SBB";
        agencyVisit(&c, LONDON_TOOLS);
        assert(!*script && pages == 1 && c.wallet.money == 10000 && !marketHas(&c.shop.owned, id));
        marketSet(&c.shop.stock, id, 0);
    }
    // The lock pick spans two pages. Preview the $16 resale offer without
    // consuming its rolls, then buy for $17 with just the normal visit charge.
    assert(c.rng == 0x5dfe0dfdUL); // 26 visits, two resident draws each
    c.shop.stock.tools = 3u << 1;
    uint16_t before = c.minute;
    pages = 0;
    script = "DSBU" "SABAA" "AS" "AB";
    agencyVisit(&c, LONDON_TOOLS);
    assert(!*script && pages == 5 && toolPages == 2 && c.minute == before + 9);
    assert(marketHas(&c.shop.owned, 9502) && c.wallet.money == 9983);
    assert(c.rng == 0x493f1344UL);

    // Both car pages return to the same entry. Only A buys and costs seven minutes.
    before = c.minute;
    script = "DDD" "SAS" "AB";
    agencyVisit(&c, LONDON_PARKING);
    assert(!*script && carPages == 2 && c.minute == before + 9 + 7);
    assert(marketHas(&c.shop.owned, 14) && c.wallet.money == 9983 - 260);
    assert(c.rng == 0x6ae429e5UL); // only residents for the car prompt and visit
}

static void shops(void)
{
    Campaign c;
    campaignInit(&c);
    c.wallet.money = 18;
    script = "DDDAB";
    agencyVisit(&c, LONDON_TOOLS);
    assert(!*script && c.wallet.money == 12 && marketHas(&c.shop.owned, 9510));
    assert(c.minute == 543 + 9 && (marketContact(&c.contacts, MARKET_MARY)->flags & MARKET_KNOWS));
    script = "B";
    agencyVisit(&c, LONDON_PARKING);
    assert(!*script && c.minute == 543 + 18);
    assert(marketContact(&c.contacts, MARKET_MARC)->flags & MARKET_KNOWS);
    unsigned shops = 0;
    for (unsigned nr = 0; nr < LONDON_COUNT; ++nr)
    {
        if (agencyCanVisit(nr))
        {
            ++shops;
            assert(londonLocation(nr)->actions & LONDON_TALK);
            if (nr == LONDON_TOOLS || nr == LONDON_PARKING) continue;
            const MarketDealer *dealer = marketDealer(nr);
            assert(dealer);
            script = "B";
            agencyVisit(&c, nr);
            assert(!*script && (marketContact(&c.contacts, dealer->person)->flags & MARKET_KNOWS));
        }
        else agencyVisit(&c, nr);
    }
    assert(shops == 5 && c.minute == 543 + 18 + 3 * (11 + 17));
    c.phase = CAMPAIGN_FLIGHT;
    agencyVisit(&c, LONDON_TOOLS);
    assert(c.minute == 645);
}

static void teams(void)
{
    Campaign c;
    campaignInit(&c);
    const uint32_t id = 509000UL;
    marketSet(&c.shop.owned, 15, 1);
    c.buildings[0] = (CampaignBuilding){127, 0, 1, 0};
    choose(&c, id, "", 0); // insufficient knowledge
    ++c.buildings[0].exactlyness;
    choose(&c, id, "AAAB" "SB", 0); // no one has accepted yet
    assert(unavailable);
    assert(!campaignResident(&c, MARKET_MARC));
    assert(marketRecruit(&c.contacts, MARKET_MARC, 1));
    assert(choose(&c, id, "AAAAS", 1).driver == MARKET_MARC);
    marketForgetCrew(&c.contacts);
    assert(marketRecruit(&c.contacts, MARKET_MALOYA, 1));
    assert(marketRecruit(&c.contacts, 9840, 1));
    assert(marketRecruit(&c.contacts, 9851, 1));
    choose(&c, id, "AAAAB", 0); // return after choosing driver
    choose(&c, id, "AAAA" "DAA" "SB", 0);
    assert(seats); // no third seat in the Topolino
    marketSet(&c.shop.owned, 1, 1);
    CampaignCrew crew = choose(&c, id, "AA" "ADA" "DAA" "DAA" "S", 1);
    assert(crew.driver == 9840 && crew.people[1] == MARKET_MALOYA && crew.people[3]);
    assert(c.contacts.jobOffers == 4 && crew.car == 1);
    crew = choose(&c, id, "AAADA" "DAA" "AC" "S", 1);
    assert(crew.driver == 9840 && !crew.people[2] && c.contacts.jobOffers == 4);
    marketForgetCrew(&c.contacts);
    assert(marketContact(&c.contacts, MARKET_MALOYA)->flags & MARKET_JOIN);
    assert(!(marketContact(&c.contacts, 9840)->flags & MARKET_JOIN));
    c.buildings[22] = (CampaignBuilding){255, 0, 1, 0};
    marketSet(&c.shop.owned, 26, 1);
    crew = choose(&c, 509103UL, "AAAAS" "AUA" "S", 1);
    assert(abbey && crew.car == 26);
    c.phase = CAMPAIGN_FLIGHT;
    choose(&c, id, "", 0);
    trade(&c, "");
}

static int opening(void *context, const NarrativeEvent *event)
{
    campaignOpening(context, event);
    return 0;
}

static void nine(void)
{
    // Real campaign unlocks; substitute only the investigation gain and the
    // police result. Every driver, vehicle and purchase uses controller input.
    static const uint32_t stops[] = {
        509000, 509006, 509002, 509104, 509107, 509008, 509013, 509017, 509007
    };
    Campaign c;
    campaignInit(&c);
    assert(narrativePlay(NARRATIVE_BRIGGS, 0, opening, &c));
    trade(&c, "ADDDABB");
    assert(c.wallet.money == 12 && marketHas(&c.shop.owned, 9510));
    const PoliceReport report = {.escape = POLICE_ESCAPED, .minutes = 90};
    for (int i = 0; i < 9; ++i)
    {
        uint32_t id = stops[i];
        if (i == 4) assert(campaignHotel(&c) == CAMPAIGN_PALACE_PLANS);
        else if (i) assert(campaignInvestigate(&c, id, 255, 0));
        if (i == 8)
        {
            assert(campaignScene(&c, 39321600UL, LONDON_ROOM, 0) == LONDON_ROOM);
            assert(c.wallet.money >= 15000);
            trade(&c, "DA" "RDDDA" "BB");
            assert(marketHas(&c.shop.owned, 10));
        }
        assert(marketRecruit(&c.contacts, 9840, 1));
        CampaignCrew crew = choose(&c, id, i == 8 ? "ADA" "AA" "S" "AUA" "S" : "AAAAS", 1);
        assert(crew.car == (i == 8 ? 10 : 15));
        if (i == 3) campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
        uint8_t next = campaignFinish(&c, id, crew.car, crew.driver, &report, 0);
        assert(next != LONDON_NONE && campaignPending(&c));
        assert(campaignScene(&c, campaignPending(&c), next, 0) != LONDON_NONE);
        assert(c.milestone == i + 1);
    }
    assert(jaguar && c.phase == CAMPAIGN_FLIGHT && c.burglaries == 9);
}

int main(void)
{
    commerce();
    explanations();
    shops();
    teams();
    nine();
    puts("Agency: trades, crew validation and nine campaign organizations passed");
    return 0;
}
