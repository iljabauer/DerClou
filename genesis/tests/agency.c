// Host panel driver for continuing London trade and organization.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "agency.h"
#include "panel.h"
#include "residents.h"
#include "travel.h"

static int miguel;
static const char *script;
static char rows[10][41];
static unsigned short held, repeat;
static int seats, jaguar, abbey, declined, empty, result, unavailable;
static int pages, toolPages, carPages;
static int goodTool, duplicate, poor, noTool, noCar, sellHere, goodCar, pickCar;
static char toolOffer[41], carOffer[41], carValue[41], carAge[41];
static unsigned previewPrice = 260, previewState = 40;
extern unsigned short shownPortrait;

void travelScene(unsigned short location) { assert(location < LONDON_COUNT); }
void streetIllustration(unsigned short picture) { assert(picture == 3); }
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
    if (strstr(rows[2], "> Miguel Garcia"))
    {
        assert(strstr(rows[7], "Auto 100 Safe   0 Elekt.   0 Kampf 150"));
        assert(strstr(rows[8], "Schloss 210 Spreng.   0 Aufpassen  190"));
        ++miguel;
    }
    if (strstr(rows[0], "Mary Bolton"))
    {
        assert(shownPortrait == 136 && rows[1][1] != ' ');
        if (strstr(rows[1], "Viel Spass")) ++goodTool;
        else if (strstr(rows[1], "Im Moment haben")) ++duplicate;
        else if (strstr(rows[1], "Ich biete")) strcpy(toolOffer, rows[1]);
        else ++pages;
    }
    if (strstr(rows[0], "Matt Stuvysunt"))
    {
        assert(shownPortrait == 7);
        if (strstr(rows[1], "Tja, sieht")) ++poor;
        if (strstr(rows[1], "Ich besitze kein Werkzeug")) ++noTool;
        if (strstr(rows[1], "Mein Wagen steht")) ++pickCar;
    }
    if (strstr(rows[0], "Marc Smith"))
    {
        assert(shownPortrait == 59);
        if (strstr(rows[1], "Tur mir leid")) ++noCar;
        if (strstr(rows[1], "Falls Sie Ihr Auto")) ++sellHere;
        if (strstr(rows[1], "Viel Freude")) ++goodCar;
        if (strstr(rows[1], "Neu kostet"))
        {
            strcpy(carValue, rows[1]);
            strcpy(carAge, rows[2]);
            strcpy(carOffer, rows[3]);
        }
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
        char number[16];
        if (!carPages)
        {
            snprintf(number, sizeof number, "$%u", previewPrice);
            assert(strstr(rows[3], number) && strstr(rows[7], "2250000"));
        }
        else
        {
            snprintf(number, sizeof number, "%u", previewState);
            assert(strstr(rows[3], "Gesamtzustand") && strstr(rows[3], number));
        }
        ++carPages;
    }
    if (strstr(rows[8], "Zu wenige")) ++seats;
    if (strstr(rows[4], "Niemand verf")) ++unavailable;
    if (strstr(rows[8], "Jaguar")) ++jaguar;
    if (strstr(rows[8], "Fiat 634")) ++abbey;
    if (strstr(rows[1], "Womit handeln Sie?"))
    {
        assert(shownPortrait == 7 && strstr(rows[2], "Machen Sie mir ein Angebot..."));
        assert(strstr(rows[3], "Wiedersehen."));
    }
    if (strstr(rows[1], "Gut, akzeptiert."))
        assert(shownPortrait == 7 && strstr(rows[2], "Das ist mir zuwenig."));
    if (strstr(rows[2], "Tut mir leid, damit handle ich nicht.")) ++declined;
    if (strstr(rows[1], "Sie haben eigentlich nichts")) ++empty;
    if (strstr(rows[3], "Ich biete Ihnen 165 Pfund."))
    {
        assert(shownPortrait == 62 && strstr(rows[1], "Sie haben Geld"));
        assert(strstr(rows[2], "im Wert von 190 Pfund.") && strstr(rows[4], "Matt: $87"));
        ++result;
    }
    if (strstr(rows[1], "Oh! Die Kronjuwelen!"))
        assert(shownPortrait == 148 && strstr(rows[2], "211 Pfund.") && strstr(rows[3], "Matt: $111"));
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

// Isolate the business conversation. Street tests cover travel, refusals
// at the door, and recording the scene on departure.
static void trade(Campaign *c, unsigned location, const char *keys)
{
    script = keys;
    residentsShop(c, location, 1);
    agencyVisit(c, location);
    residentsShop(c, location, 0);
    assert(!*script);
}

static CampaignCrew choose(Campaign *c, uint32_t building, const char *keys, int ok)
{
    CampaignCrew crew = {.building = 42};
    Campaign before = *c;
    script = keys;
    assert(agencyCrew(c, building, &crew) == ok && !*script);
    assert(!memcmp(c, &before, sizeof before));
    if (!ok) assert(crew.building == 42 && !memcmp(c, &before, sizeof(before)));
    else
    {
        assert(crew.building == building && !crew.mandatoryPlan && crew.people[0] == MARKET_MATT);
        assert(campaignCheck(c, building, crew.car, crew.driver) == CAMPAIGN_READY);
        assert(marketPerson(crew.driver)->ability[0]);
        assert(c->contacts.jobOffers == before.contacts.jobOffers);
        assert(c->contacts.popularity == before.contacts.popularity);
        assert(c->share == before.share);
        // The tests below call campaignFinish/marketForgetCrew directly.
        // Assign membership here as missionFinish would at settlement.
        for (int i = 0; i < MARKET_PEOPLE; ++i) c->contacts.people[i].flags &= ~MARKET_CREW;
        for (int i = 0; i < 4 && crew.people[i]; ++i)
            marketContact(&c->contacts, crew.people[i])->flags |= MARKET_CREW;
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
    trade(&c, LONDON_TOOLS, "DDD" "AA" "AA" "DAA" "B"); // crowbar, duplicate, unaffordable battery
    assert(goodTool == 1 && duplicate == 1 && poor == 1);
    assert(c.wallet.money == 12 && marketHas(&c.shop.owned, 9510));
    assert(c.rng == 0xe02e553eUL); // only two resident draws for the visit
    trade(&c, LONDON_TOOLS, "CAAAB");
    assert(strstr(toolOffer, "6 Pfund"));
    assert(c.wallet.money == 18 && !marketHas(&c.shop.owned, 9510));
    assert(c.rng == 0xf989d237UL); // two rolls from Mary's max macro, then two resident draws
    trade(&c, LONDON_PARKING, "DAAA" "ADDD" "ADAA" "DA"); // sell Fiat 1940, buy Fiat 1936
    assert(strstr(carValue, "1700 Pfund") && strstr(carAge, "13 Jahre") && strstr(carOffer, "421 Pfund"));
    assert(goodCar == 1);
    assert(c.wallet.money == 179 && marketHas(&c.shop.owned, 14) && marketHas(&c.shop.stock, 15));
    assert(c.minute == 543 + 18 + 108 + 7 + 9);
    assert(c.rng == 0x472f513cUL); // 97, 11, 7 and 9 minutes: two draws each
}

static void dealerSales(void)
{
    Campaign c;
    campaignInit(&c);
    c.wallet.money = 179;
    // Keep the dealer fixtures independent of the preceding shop draws.
    c.rng = 0xf918a8b4UL;
    c.share = 53;
    campaignRetain(&c, 9602, 190);
    // Each requested round draws once per category (even a refusal); exit moves residents.
    trade(&c, LONDON_PARKER, "DAAB"); // Parker refuses cash
    assert(declined && c.loot[2] == 190 && c.rng == 0x0c1870b8UL);
    trade(&c, LONDON_MALOYA, "DAAAB"); // Maloya, preview and accept
    assert(!c.loot[2] && c.wallet.stolen == 165 && c.wallet.myStolen == 87 && result == 1);
    assert(c.wallet.money == 266 && !empty && c.rng == 0x761dc0deUL);
    campaignRetain(&c, 9633, 255);
    campaignRetain(&c, 9603, 255);
    trade(&c, LONDON_POOLY, "DA" "AAAA" "B"); // Pooly: common and named jewels at one frozen rate
    assert(c.wallet.stolen == 165 + 2 * 211 && c.wallet.myStolen == 87 + 2 * 111);
    assert(!c.loot[33] && !c.loot[3] && c.rng == 0x84d44cbfUL);
    assert(marketContact(&c.contacts, MARKET_POOLY)->known == 40);
    campaignRetain(&c, 9607, 100000);
    trade(&c, LONDON_PARKER, "DAAAB"); // Parker buys historical art
    assert(!c.loot[7] && c.wallet.money == 48915 && c.wallet.stolen == 91959 && c.wallet.myStolen == 48736);
    assert(c.rng == 0x02e9f4a2UL);
    campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
    trade(&c, LONDON_MALOYA, "DAB"); // Zero-value document alone: no offer, no empty fee.
    assert(!empty && c.rng == 0x318ec249UL);
    assert(c.downingDocument && campaignHotel(&c) == CAMPAIGN_PALACE_PLANS);
}

static void dealers(void)
{
    // Controlled German Profi tcDealerDlg cases: same starting contacts,
    // xorshift draws, Matt's share and clock as the desktop comparison.
    Campaign c;
    campaignInit(&c);
    c.minute = 720;
    c.share = 37;
    c.wallet.money = 0;
    c.rng = 42;
    Campaign start = c;
    trade(&c, LONDON_POOLY, "AA" "DAA" "DAA" "UA"); // Pooly, specialties and two empty requests
    assert(empty == 2 && c.minute == 765 && c.rng == 0x55ea99b6UL);
    assert(marketContact(&c.contacts, MARKET_POOLY)->flags & MARKET_KNOWS);
    campaignRetain(&start, 9602, 255);
    c = start;
    trade(&c, LONDON_MALOYA, "AA" "UA"); // Maloya, specialties then goodbye
    assert(c.minute == 731 && c.rng == 0xa90a34acUL && c.loot[2] == 255);
    c = start;
    trade(&c, LONDON_MALOYA, "DAADA" "DAAA" "B"); // decline £207, accept £246
    assert(c.minute == 731 && c.rng == 0xd970c3c0UL && !c.loot[2]);
    assert(c.wallet.money == 91 && c.wallet.stolen == 246 && c.wallet.myStolen == 91);
    assert(marketContact(&c.contacts, MARKET_MALOYA)->known == 31);
    assert(marketContact(&c.contacts, MARKET_POOLY)->known == 29);
    assert(marketContact(&c.contacts, MARKET_PARKER)->known == 59);
    c = start;
    trade(&c, LONDON_MALOYA, "DAB" "DAAB" "B"); // cancel on the price, then on the answer
    assert(c.minute == 731 && c.rng == 0xd970c3c0UL && c.loot[2] == 255);
    assert(!c.wallet.money && !c.wallet.stolen && marketContact(&c.contacts, MARKET_MALOYA)->known == 30);
    c = start;
    campaignRetain(&c, 9604, 255);
    campaignRetain(&c, 9610, 1234);
    int before = declined;
    trade(&c, LONDON_PARKER, "AA" "DA" "AA" "B"); // Parker refuses cash and both delicacies
    assert(declined == before + 2 && c.loot[2] && c.loot[4] && c.loot[10]);
    assert(c.minute == 731 && c.rng == 0xd970c3c0UL);
    c.loot[2] = 0;
    c.rng = 42;
    campaignRetain(&c, 9605, 255);
    trade(&c, LONDON_POOLY, "DA" "AAAAAA" "B"); // one rate for both, then sympathy affects statue
    assert(c.minute == 742 && c.rng == 0xd970c3c0UL && !c.loot[4] && !c.loot[5] && !c.loot[10]);
    assert(c.wallet.money == 205 && c.wallet.stolen == 559 && c.wallet.myStolen == 205);
    assert(marketContact(&c.contacts, MARKET_POOLY)->known == 42);
    c = start;
    c.loot[2] = 0;
    campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
    campaignRetain(&c, 9608, 255);
    trade(&c, LONDON_MALOYA, "DA" "AAAA" "B"); // document included only with other goods of this type
    assert(c.wallet.money == 67 && c.wallet.stolen == 180 && !c.loot[8] && !c.downingDocument);
    assert(c.minute == 731 && c.rng == 0x1c67af03UL && marketContact(&c.contacts, MARKET_MALOYA)->known == 41);
    c = start;
    trade(&c, LONDON_MALOYA, "DAAA" "DAA" "B"); // after a sale, an empty request costs its own 17 minutes
    assert(c.wallet.money == 76 && c.wallet.stolen == 207 && !c.loot[2]);
    assert(empty == 3 && c.minute == 748 && c.rng == 0xe01ccbc4UL);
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
    script = "DSBU" "SABAA" "AS" "AAB";
    agencyVisit(&c, LONDON_TOOLS);
    assert(!*script && pages == 5 && toolPages == 2 && c.minute == before + 9);
    assert(marketHas(&c.shop.owned, 9502) && c.wallet.money == 9983);
    assert(c.rng == 0x493f1344UL);

    // Both car pages return to the same entry. Only the purchase prompt costs seven minutes.
    before = c.minute;
    script = "ADDD" "SAS" "ADAA" "DA";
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
    script = "DDDAAB";
    agencyVisit(&c, LONDON_TOOLS);
    assert(!*script && c.wallet.money == 12 && marketHas(&c.shop.owned, 9510));
    assert(c.minute == 543 + 9 && (marketContact(&c.contacts, MARKET_MARY)->flags & MARKET_KNOWS));
    script = "AB";
    agencyVisit(&c, LONDON_PARKING);
    assert(!*script && c.minute == 543 + 18);
    assert(!(marketContact(&c.contacts, MARKET_MARC)->flags & MARKET_KNOWS));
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
            script = "DAAB"; // explicitly request an offer with no loot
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

static void visit(Campaign *c, unsigned location, const char *keys)
{
    script = keys;
    agencyVisit(c, location);
    assert(!*script);
}

static void transactions(void)
{
    Campaign c, expected;
    campaignInit(&c);
    visit(&c, LONDON_TOOLS, "CAB"); // hands and feet are never listed
    assert(noTool == 1 && c.minute == 552 && c.rng == 0xe02e553eUL);
    campaignInit(&c);
    marketSet(&c.shop.owned, 9518, 1);
    visit(&c, LONDON_TOOLS, "CAADAB"); // ask Mary, refuse the £19 offer
    assert(strstr(toolOffer, "19 Pfund") && c.wallet.money == 3 && marketHas(&c.shop.owned, 9518));
    assert(c.minute == 552 && c.rng == 0x0183a8b5UL);
    campaignInit(&c);
    marketSet(&c.shop.owned, 9518, 1);
    visit(&c, LONDON_TOOLS, "CABAAAB"); // cancel the first offer, accept the new £18
    assert(strstr(toolOffer, "18 Pfund") && c.wallet.money == 21 && !marketHas(&c.shop.owned, 9518));
    assert(c.minute == 552 && c.rng == 0xf989d237UL);

    campaignInit(&c);
    expected = c;
    visit(&c, LONDON_PARKING, "B");
    visit(&c, LONDON_PARKING, "DAA"); // no car to sell
    assert(sellHere == 1 && !memcmp(&c, &expected, sizeof c));
    marketSet(&c.shop.owned, 14, 1);
    marketSet(&c.shop.stock, 14, 0);
    marketSet(&c.shop.owned, 15, 1);
    expected = c;
    visit(&c, LONDON_PARKING, "DAABA"); // cancel multi-car selection
    assert(sellHere == 2 && pickCar == 1 && !memcmp(&c, &expected, sizeof c));
    c.minute = 1400;
    expected = c;
    campaignAdvance(&expected, 97);
    campaignAdvance(&expected, 11);
    visit(&c, LONDON_PARKING, "DAADAA" "DA" "B"); // pick 1940, refuse, midnight rollover
    assert(strstr(carOffer, "421 Pfund") && !memcmp(&c, &expected, sizeof c));

    campaignInit(&c);
    visit(&c, LONDON_PARKING, "A" "AA" "AUA"); // look again, then leave
    assert(c.minute == 543 + 7 + 7 + 9 && c.rng == 0xf989d237UL && !c.shop.owned.cars);
    int before = poor;
    visit(&c, LONDON_PARKING, "AADAA" "DA"); // insufficient funds, still asks whether to continue
    assert(poor == before + 1 && c.minute == 582 && c.wallet.money == 3 && !c.shop.owned.cars);
    c.shop.stock.cars = 0;
    visit(&c, LONDON_PARKING, "AA");
    assert(noCar == 1 && c.minute == 591);

    // A repaired Fiat keeps its price, condition and color across a sale,
    // Start preview and exact-money repurchase. Marc's Known affects his bid.
    campaignInit(&c);
    c.shop.stock.cars = 0;
    marketSet(&c.shop.owned, 14, 1);
    marketContact(&c.contacts, MARKET_MARC)->known = 255;
    c.cars[14 - MARKET_CAR].state = 204;
    c.cars[14 - MARKET_CAR].color = 4;
    visit(&c, LONDON_PARKING, "DAAAB");
    assert(c.minute == 651 && c.rng == 0x0183a8b5UL && !c.shop.owned.cars);
    assert(strstr(carOffer, "1315 Pfund") && c.wallet.money == 1318);
    previewPrice = c.wallet.money = 1360;
    previewState = 204;
    carPages = 0;
    visit(&c, LONDON_PARKING, "ASAB" "ADAA" "AA"); // keep looking: Marc is out of cars
    assert(carPages == 2 && noCar == 2 && !c.wallet.money && marketHas(&c.shop.owned, 14));
    assert(c.minute == 667 && c.rng == 0xfcfbedbfUL && c.cars[14 - MARKET_CAR].color == 4);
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
    Campaign recruited = c;
    assert(marketRecruit(&recruited.contacts, 9809, 1));
    choose(&recruited, id, "DABB", 0);
    choose(&recruited, id, "DDABB", 0);
    assert(miguel == 2); // both driver and accomplice lists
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
    Campaign saved = c;
    CampaignCrew again;
    script = "S";
    assert(agencyCrewFrom(&saved, id, &again, &crew) && !*script);
    assert(!memcmp(crew.people, again.people, sizeof crew.people) &&
           again.driver == 9840 && again.car == 1 && !memcmp(&saved, &c, sizeof c));
    marketSet(&saved.shop.owned, 1, 0);
    script = "SB";
    assert(!agencyCrewFrom(&saved, id, &again, &crew) && !*script && strstr(rows[8], "Fluchtwagen fehlt"));
    saved = c;
    marketContact(&saved.contacts, 9840)->flags &= ~MARKET_JOIN;
    script = "SB";
    assert(!agencyCrewFrom(&saved, id, &again, &crew) && !*script && strstr(rows[8], "Fahrer fehlt"));
    assert(strstr(rows[4], marketPerson(MARKET_MALOYA)->name));
    saved = c;
    marketContact(&saved.contacts, MARKET_MALOYA)->flags &= ~MARKET_JOIN;
    script = "S";
    assert(agencyCrewFrom(&saved, id, &again, &crew) && !*script);
    assert(again.car == 1 && again.driver == 9840 && again.people[1] == 9840 &&
           again.people[2] == crew.people[3] && !again.people[3]);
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
    trade(&c, LONDON_PARKING, "");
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
    trade(&c, LONDON_TOOLS, "DDDAAB");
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
            trade(&c, LONDON_PARKING, "A" "RDDDA" "DAA" "DA");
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
    dealerSales();
    dealers();
    commerce();
    explanations();
    shops();
    transactions();
    teams();
    nine();
    puts("Agency: trades, crew validation and nine campaign organizations passed");
    return 0;
}
