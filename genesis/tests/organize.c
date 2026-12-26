// Host pad/panel harness for the London approach and kiosk adapter.
#include "agency.h"
#include "chapters.h"
#include "investigate.h"
#include "kiosk_trace.h"
#include "mission.h"
#include "kiosk_result.h"
#include "opening_events.h"
#include "organize.h"
#include "panel.h"
#include "password.h"
#include "streets.h"
#include "travel.h"
#include "walk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Campaign c;
static const char *script;
static char rows[10][41];
static unsigned short held, scene;
static unsigned empty, result, refused;

void streetObserve(int active) { (void)active; }
void streetStoryMusic(unsigned long id) { assert(narrativeScene(id)); }
void streetIllustration(unsigned short picture) { assert(picture); }
void streetTimed(unsigned short picture, short ticks) { assert(picture && ticks); }
void streetInterior(unsigned short location, unsigned short knowledge)
{
    assert(knowledge <= 255);
    scene = location;
}
void investigate(unsigned long id) { (void)id; assert(0); }
void investigateInterior(unsigned long id, unsigned char n) { (void)id; (void)n; assert(0); }
void travelScene(unsigned short location) { scene = location; }

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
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
    if (strstr(rows[4], "Niemand verf")) ++empty;
    if (strstr(rows[7], "Kein Interesse")) { assert(scene == LONDON_PARKER); ++refused; }
    if (strstr(rows[0], "ABRECHNUNG")) ++result;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    if (held) return held = 0;
    switch (*script++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'L': return held = PAD_LEFT;
        case 'R': return held = PAD_RIGHT;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'Y': return held = PAD_Y;
        case 'S': return held = PAD_START;
        default:
            for (unsigned i = 0; i < 10; ++i) fprintf(stderr, "%s\n", rows[i]);
            assert(0); return 0;
    }
}

// At Victoria after the title sequence. Y Frank, question 0, two, yes.
#define FRANK "YAAAAAAB"
#define PUB "AAAD" "AAAAAAAAAA" "UUA" "AAAAAA" "AAAAAAA"
#define TAXI "ADA" "AAA"
#define HOME "AA" "AAAAAA" "B"
#define MARY "A" FRANK PUB TAXI "RA" "DDA" "DA"
#define RETURN "UA" "DA" "DDA" HOME
#define PARK "A" FRANK PUB TAXI "RUA" "DDDA" "UA" "DAAAB"
#define DRIVE "DA" "DA" "DDDA" HOME

static void arrive(const char *keys, unsigned minute, unsigned money, uint32_t rng)
{
    script = keys;
    campaignInit(&c);
    walkLondon(&c, openingArrive(&c, LONDON_STATION));
    assert(!*script && scene == LONDON_ROOM && c.minute == minute && c.day == 712878);
    assert(!c.burglaries && c.wallet.money == money && c.rng == rng);
    assert(c.choices.hotel == 1 && c.choices.name == 2 && c.choices.briggs == 1);
    assert(narrativeCount(&c.history, londonSceneId(LONDON_ROOM)) == 1);
    assert(narrativeCount(&c.history, 31457280UL) && narrativeCount(&c.history, 46399488UL));
}

static void restore(const char *expected)
{
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code));
    assert(c.met[0] && strchr("QR", code[0]));
    if (expected && expected[0] == 'G')
    {
        // The pre-E1 fixtures still pin every other field, including RNG.
        Campaign legacy = c;
        memset(legacy.met, 0, sizeof legacy.met);
        char prior[PASSWORD_MAX+1];
        assert(passwordEncode(&legacy, prior) && !strcmp(prior, expected));
        printf("Organization V7: %s\n", code);
    }
    else if (expected) assert(!strcmp(code, expected));
    Campaign before = c;
    memset(&c, 0xa5, sizeof c);
    assert(passwordDecode(code, &c));
    assert(c.minute == before.minute && c.day == before.day && c.rng == before.rng);
    assert(!memcmp(&c.history, &before.history, sizeof c.history));
    assert(!memcmp(&c.contacts, &before.contacts, sizeof c.contacts));
    assert(!memcmp(&c.shop, &before.shop, sizeof c.shop));
    assert(!memcmp(c.cars, before.cars, sizeof c.cars));
    assert(!memcmp(c.placements, before.placements, sizeof c.placements));
    assert(!memcmp(c.met, before.met, sizeof c.met));
    assert(!memcmp(&c.choices, &before.choices, sizeof c.choices));
    char again[PASSWORD_MAX+1];
    assert(passwordEncode(&c, again) && !strcmp(code, again));
}

static GameState game;
static Opening route;
static Mission plan;
static Job world;

static void choose(const char *keys, uint16_t car, uint16_t driver)
{
    Campaign before = c;
    CampaignCrew crew = {0};
    script = keys;
    assert(openingPlan(&c));
    assert(agencyCrew(&c, GAME_KIOSK, &crew) == !!driver && !*script);
    if (!driver)
    {
        assert(!crew.driver && !memcmp(&before, &c, sizeof c));
        return;
    }
    assert(crew.car == car && crew.driver == driver && crew.people[1] == driver);
    assert(!crew.people[2] && !crew.people[3]);
    marketContact(&before.contacts, driver)->flags |= MARKET_CREW;
    assert(!memcmp(&before, &c, sizeof c));
    assert(gameFromLondon(&game, &route, &c, crew.car, crew.driver) && gameValid(&game));
    assert(game.car == car && game.carState == c.cars[car - MARKET_CAR].state);
    assert(game.driver == driver && game.money == c.wallet.money && game.minute == c.minute);
    assert(game.share == marketMattShare(&c.contacts) && game.tools == c.shop.owned.tools);
    assert(missionPrepare(&plan, &c, &crew) && plan.plan.tools == game.tools);
    assert(plan.plan.rng == c.rng && plan.plan.people[0]->popularity == c.contacts.popularity);
    assert(plan.plan.people[1]->known == marketContact(&c.contacts, driver)->known);
    assert(!memcmp(&before, &c, sizeof c));
}

static void blocked(void)
{
    arrive("A" PUB "A" HOME, 722, 18, 0xa2b5c4aa);
    assert(!c.contacts.jobOffers);
    choose("SABSB", 0, 0); // Start redirects to the unavailable driver
    assert(empty && !(marketContact(&c.contacts, 9840)->flags & MARKET_JOIN));
    narrativeReset(&c.history, 46399488UL);
    script = "A";
    assert(!openingPlan(&c) && !*script);

    arrive("A" PUB "YAADAAADAAB" "A" HOME, 729, 18, 0x54378bad);
    MarketContact *richard = marketContact(&c.contacts, 9845);
    assert(richard->known == 112 && !(richard->flags & MARKET_JOIN));
    choose("DABB", 0, 0);
    arrive("A" PUB "YAADAAAAB" "A" HOME, 729, 18, 0x54378bad);
    assert(richard->flags & MARKET_JOIN);
    choose("DABB", 0, 0);
    assert(empty == 3);
    richard->flags |= MARKET_CREW;
    assert(!gameFromLondon(&game, &route, &c, 15, 9845)); // no driving ability
    choose("SB", 0, 0);

    arrive("A" FRANK PUB "YAADAAAAB" "A" HOME, 736, 18, 0x658dfbc2);
    assert(c.contacts.jobOffers == 2 && (richard->flags & MARKET_JOIN));
    choose("DAAS", 15, MARKET_MALOYA);
    restore(NULL);
    assert((richard->flags & (MARKET_JOIN | MARKET_CREW)) == MARKET_JOIN);
    richard->flags |= MARKET_CREW;
    assert(!gameFromLondon(&game, &route, &c, 15, MARKET_MALOYA)); // only two seats
    richard->flags &= ~MARKET_CREW;
    c.buildings[0].exactlyness = 127;
    CampaignCrew crew = {0};
    assert(!agencyCrew(&c, GAME_KIOSK, &crew));
    assert(!gameFromLondon(&game, &route, &c, 15, MARKET_MALOYA));
    c.buildings[0].exactlyness = 128;
    choose("DAAS", 15, MARKET_MALOYA);
    assert(plan.plan.uncertainty == 127 && (richard->flags & MARKET_JOIN));

    arrive("A" PUB TAXI "RUAA" "YAAAUUUUUAAAAB" "A" "DA" "DDDA" HOME, 805, 18, 0x9758040b);
    assert(!campaignResident(&c, MARKET_MARC));
    choose("DAAS", 15, MARKET_MARC);
    assert(game.share == 10); // office recruit, even though he is a traitor
    assert(jobInit(&world, &plan.plan) && jobTick(&world) == CREW_FINISHED);
    assert(!kioskFinishPlan(&game, &world)); // temporary failed-attempt policy
}

static void enter(void)
{
    // Frank at Victoria, hotel, Briggs, free taxi, Mary, Pooly; newest first.
    static const uint8_t meetings[MARKET_PEOPLE-1] = {24, 23, 20, 4, 43, 13};
    arrive(MARY "DDDAAUUUAADAADAAB" RETURN, 819, 3, 0x25154169);
    assert(!memcmp(c.met, meetings, sizeof c.met));
    assert(c.contacts.jobOffers == 1 && c.contacts.popularity == 65);
    assert(marketHas(&c.shop.owned, 9506) && marketHas(&c.shop.owned, 9503) &&
           marketHas(&c.shop.owned, 9504) && marketHas(&c.shop.owned, GAME_CROWBAR));
    restore("GAEUTLSMKFABAAESESJSPE3E47G4KZK2LVMTAABVGAG3ABWCECDFKF2AKY6FKCCZTBNJSK7TXRJKLLTJE2T7ESQXFU666HSPL");
    assert(!gameFromLondon(&game, &route, &c, 15, MARKET_MALOYA));
    choose("ABDAAB", 0, 0); // cancel car, choose Frank, cancel organization
    choose("AAAAS", 15, MARKET_MALOYA);
    assert(game.share == 10 && game.carState == 80);
    restore("GAEUTLSMKFABAAESESJSPE3E47G4KZK2LVMTAABVGAG3ABWCECDFKF2AKZ6FKCCZTBNJSK7TXRJKLLTJE2T7ESQXFU666HSUZ");
    choose("DACSABB", 0, 0); // remove, Start blocked, cancel without changing prior choice
    choose("S", 15, MARKET_MALOYA);
    GameState invalid = game;
    invalid.tools ^= 1;
    assert(!gameValid(&invalid));
    invalid = game;
    invalid.car = 14;
    assert(!gameValid(&invalid));
    assert(!gameFromLondon(&invalid, &route, &c, 14, MARKET_MALOYA));
    marketContact(&c.contacts, MARKET_MALOYA)->flags &= ~MARKET_JOIN;
    assert(!gameValid(&game));
    choose("SB", 0, 0);
}

static PoliceReport report(void)
{
    PoliceReport r;
    uint8_t share = game.share;
    assert(policeKioskResult(&r, &game, &share) == POLICE_ESCAPED && !r.caught);
    return r;
}

static void trade(void)
{
    // Same approach, without the stop at Mary's.
    static const uint8_t meetings[MARKET_PEOPLE-1] = {24, 20, 4, 43, 13};
    arrive(PARK DRIVE, 918, 439, 0x93d21a1e);
    assert(!c.shop.owned.cars);
    restore(NULL);
    Campaign before = c;
    script = "A";
    assert(!openingPlan(&c) && !*script && !memcmp(&before, &c, sizeof c));
    CampaignCrew crew = {0};
    assert(!agencyCrew(&c, GAME_KIOSK, &crew));

    arrive(PARK "AADDDADAADA" DRIVE, 934, 179, 0x4ca672f4);
    assert(!memcmp(c.met, meetings, sizeof c.met));
    restore("GAFGLN6ZWFABAAESBEBEDKGBGKGZKZK2LVMTAAB4NMG3ABWCAFWZAKY6FKCC2TAWDDUBM4CMPLLBGERKCVSPNZHHB6E2");
    choose("DAAS", 14, MARKET_MALOYA);
    assert(game.carState == 40 && !gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(game.tools == marketInitial.owned.tools && !gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(jobInit(&world, &plan.plan) && jobTick(&world) == CREW_FINISHED);
    assert(kioskFinishPlan(&game, &world));
    PoliceReport r = report();
    assert(r.people[1].known == 36 && r.carStrike == 90);
    uint8_t share = game.share;
    assert(policeKioskResult(&r, &game, &share) == POLICE_ESCAPED);
    assert(gameClear(&game, share, 245 + r.minutes));
    route.sailor = 2;
    assert(chaptersResume(&c, &game) && c.wallet.money == 179 && c.burglaries == 1);
    assert(!marketHas(&c.shop.owned, 15) && marketHas(&c.shop.owned, 14));
    assert(c.cars[14 - MARKET_CAR].state == 40 && c.contacts.jobOffers == 1);
    restore(NULL);
}

static void registerJob(void)
{
    assert(registerPlan(&world, &plan.plan, 10));
    while (jobTick(&world) == CREW_RUNNING) assert(world.crew.ticks < 215);
    assert(kioskFinishPlan(&game, &world) && game.loot == 190 && game.ticks == 215);
}

static void sale(void)
{
    arrive(MARY "DDDAAB" RETURN, 819, 12, 0x25154169);
    choose("DAAS", 15, MARKET_MALOYA);
    registerJob();
    PoliceReport r = report();
    uint16_t speed = r.speed;
    uint8_t share = game.share;
    assert(policeKioskResult(&r, &game, &share) == POLICE_ESCAPED);
    assert(gameClear(&game, share, 245 + r.minutes));
    route.sailor = 2;
    script = "UAB"; // Parker refuses cash, B leaves the loot intact
    settle(&game);
    assert(!*script && refused && game.loot == 190);
    script = "DUAA";
    settle(&game);
    settle(&game);
    assert(!*script && result == 1 && game.money > 12 && !game.loot && gameValid(&game));
    assert(chaptersResume(&c, &game) && c.wallet.money == game.money && c.burglaries == 1);
    assert(c.contacts.jobOffers == 1 && !(marketContact(&c.contacts, MARKET_MALOYA)->flags & MARKET_JOIN));
    restore(NULL);

    // Same sequence and plan; isolate a serviced engine's effect on the chase.
    arrive(MARY "DDDAAB" RETURN, 819, 12, 0x25154169);
    c.cars[GAME_FIAT - MARKET_CAR].motor = 255;
    c.cars[GAME_FIAT - MARKET_CAR].state = (255 + 70 + 90) / 3;
    restore(NULL);
    choose("DAAS", 15, MARKET_MALOYA);
    registerJob();
    assert(report().speed > speed);
}

static void fullCrew(void)
{
    // Synthetic stock and contact: a four-seat Morris and Justin in
    // addition to the two recruits met during the opening.
    arrive("A" FRANK PUB "YAADAAAAB" "A" HOME, 736, 18, 0x658dfbc2);
    assert(marketRecruit(&c.contacts, 9840, 1));
    choose("DAADAA" "SB", 0, 0); // Matt, Frank and Justin cannot fit in the Fiat
    marketSet(&c.shop.owned, 15, 0);
    marketSet(&c.shop.owned, 17, 1);
    marketSet(&c.shop.stock, 15, 1);
    marketSet(&c.shop.stock, 17, 0);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code));
    printf("Four-seat kiosk fixture: %s\n", code);
    restore(code);
    CampaignCrew crew = {0};
    script = "DADA" "DAA" "DAA" "S"; // Justin drives; Frank sorts before him
    assert(agencyCrew(&c, GAME_KIOSK, &crew) && !*script);
    assert(crew.car == 17 && crew.driver == 9840 && crew.people[1] == MARKET_MALOYA &&
           crew.people[2] == crew.driver && crew.people[3] == 9845);
    // Two members can drive. The checkpoint alone cannot resolve the role.
    CampaignCrew recalled = {0};
    Campaign selected = c;
    script = "SB";
    assert(!agencyCrew(&c, GAME_KIOSK, &recalled) && !*script);
    script = "S";
    assert(agencyCrewFrom(&c, GAME_KIOSK, &recalled, &crew) && !*script);
    assert(recalled.driver == 9840 && recalled.car == 17 &&
           !memcmp(recalled.people, crew.people, sizeof crew.people) && !memcmp(&selected, &c, sizeof c));
    assert(missionPrepare(&plan, &c, &crew) && plan.plan.burglars == CREW_BURGLARS);
    assert(gameFromLondon(&game, &route, &c, crew.car, crew.driver) && gameValid(&game));
    assert(!memcmp(game.people, crew.people, sizeof game.people));
    uint8_t wait[3];
    plan.slots[3].data = wait;
    plan.slots[3].size = crewWrite(wait, sizeof wait, (CrewAction){CREW_WAIT, 3, 0, 0});
    assert(jobInit(&world, &plan.plan));
    while (jobTick(&world) == CREW_RUNNING) assert(world.crew.ticks < 4);
    world.tracks[3].id = 9840;
    assert(!kioskFinishPlan(&game, &world) && route.rng == c.rng);
    world.tracks[3].id = 9845;
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(game.replay.count == 4 && game.replay.people[3].wait == 3 && !game.replay.people[2].wait);
    PoliceReport r = report();
    assert(!r.people[2].trail[POLICE_WAIT] && r.people[3].trail[POLICE_WAIT]);
    uint8_t share;
    assert(policeKioskResult(&r, &game, &share) == POLICE_ESCAPED);
    assert(gameClear(&game, share, 245 + r.minutes));
    route.sailor = 2;
    assert(chaptersResume(&c, &game) && c.burglaries == 1 && c.share == share);
    for (unsigned i = 1; i < CREW_BURGLARS; ++i)
    {
        MarketContact *p = marketContact(&c.contacts, crew.people[i]);
        assert(p->known == r.people[i].known && !(p->flags & (MARKET_JOIN | MARKET_CREW)));
    }
}

int main(void)
{
    blocked();
    enter();
    trade();
    sale();
    fullCrew();
    puts("Kiosk: London offers, car exchange, live tools, restore, seat limits and four tracks passed");
}
