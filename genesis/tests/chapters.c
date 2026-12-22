#include "chapters.h"
#include "panel.h"
#include "password.h"
#include "streets.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned shown, scenes[82], choice, nextButton, frame;
static unsigned pictures[256];
static const char *taps;
void streetObserve(int active) { (void)active; }
void streetStoryMusic(unsigned long scene) { assert(narrativeScene(scene)); }
void streetIllustration(unsigned short picture)
{
    assert(picture < 256);
    ++pictures[picture];
}
void travelScene(unsigned short location)
{
    assert(location < 82);
    ++scenes[location];
}
void panelClear(void) { }
void panelShow(void) { assert(++shown < 3000); }
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    assert(++frame < 20000);
    if (!(frame & 1)) return 0;
    if (taps)
    {
        char key = *taps++;
        assert(key == 'A' || key == 'B' || key == 'D');
        return key == 'D' ? PAD_DOWN : key == 'B' ? PAD_B : PAD_A;
    }
    unsigned key = nextButton;
    nextButton = 0;
    return key ? key : PAD_A;
}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)color;
    assert(x + strlen(text) <= 40 && y < 10);
    if (choice && x == 3 && (!strcmp(text, "Das kann ich nicht.") || strstr(text, "Dimensionsbrecher")))
    {
        nextButton = PAD_DOWN;
        choice = 0;
    }
}

static void checkpoint(Campaign *c)
{
    Campaign original = *c;
    char code[PASSWORD_MAX+1], again[PASSWORD_MAX+1];
    unsigned n = passwordEncode(c, code);
    assert(n && n == strlen(code));
    for (unsigned i = 0; i < n; ++i)
    {
        char ch = code[i];
        code[i] = ch == 'A' ? 'B' : 'A';
        assert(!passwordDecode(code, c) && !memcmp(c, &original, sizeof original));
        code[i] = ch;
    }
    memset(c, 0, sizeof *c);
    assert(passwordDecode(code, c));
    assert(passwordEncode(c, again) == n && !strcmp(code, again));
    assert(original.day == c->day && original.minute == c->minute && original.share == c->share);
    assert(!memcmp(&original.wallet, &c->wallet, sizeof c->wallet));
    assert(!memcmp(original.loot, c->loot, sizeof c->loot));
    assert(!memcmp(original.buildings, c->buildings, sizeof c->buildings));
    assert(!memcmp(&original.shop, &c->shop, sizeof c->shop));
    assert(!memcmp(original.taxi, c->taxi, sizeof c->taxi));
    assert(!memcmp(original.residents, c->residents, sizeof c->residents));
    assert(c->phase == original.phase && c->inLove == original.inLove && c->jewels == original.jewels);
    assert(c->room == original.room && c->identityCard == original.identityCard);
    assert(c->present == original.present && c->suitcase == original.suitcase);
    assert(c->downingDocument == original.downingDocument);
    assert(c->southStarted == original.southStarted && c->southMinutes == original.southMinutes &&
           c->southEvents == original.southEvents);
    assert(campaignPending(c) == campaignPending(&original));
    assert(!memcmp(&original.contacts, &c->contacts, sizeof c->contacts));
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
        if (narrativeScenes[i].location == -1)
            assert(c->history.count[i] == original.history.count[i]);
    printf("Password %u/%u: %u characters\n", c->burglaries, c->phase, n);
}

static void decline(void)
{
    memset(scenes, 0, sizeof(scenes));
    Campaign c = {.day = 1};
    GameState game;
    gameNew(&game);
    assert(!chaptersDecline(&c, &game));
    assert(gameAdvance(&game, 77) && gamePub(&game, 0) && game.minute == 627);
    // From the first whisky page, after the existing refusal panel. Cancel
    // on the final evil page and verify that no effects were committed.
    taps = "AAADAAAAB";
    assert(!chaptersDecline(&c, &game) && !*taps && c.day == 1);
    taps = "AAAAAAA";
    assert(!chaptersDecline(&c, &game) && !*taps);
    assert(c.ending == CAMPAIGN_MONASTERY && c.day == 712879 && c.minute == 13);
    assert(!c.loot[9634 - MARKET_LOOT] && scenes[60] == 2);
    taps = "AAADAAAAA";
    assert(chaptersDecline(&c, &game) && !*taps);
    taps = 0;
    assert(scenes[60] == 3 && scenes[LONDON_HOLLAND] == 1);
    assert(c.day == 712879 && c.minute == 558 && c.wallet.money == 3);
    assert(!c.ending && !c.burglaries && c.room == 2 && c.share == 100);
    assert(!campaignBuilding(&c, GAME_KIOSK)->has && !marketHas(&c.shop.owned, GAME_FIAT));
    assert(campaignTaxi(&c, 10) && campaignTaxi(&c, 12) && campaignTaxi(&c, 18));
    assert(campaignTaxi(&c, 20) && campaignTaxi(&c, 68) && !campaignTaxi(&c, 22));
    checkpoint(&c);
    assert(c.loot[9634 - MARKET_LOOT] == 320);
    assert(narrativeCount(&c.history, NARRATIVE_BRIGGS) == 1);
    assert(!narrativeEligible(&c.history, NARRATIVE_BRIGGS, LONDON_PUB));
    Campaign walk = c;
    taps = "B";
    assert(chaptersArrive(&walk, LONDON_TAXI) == LONDON_NONE);
    assert(!*taps && !memcmp(&walk, &c, sizeof c));
    taps = 0;
    assert(chaptersArrive(&walk, LONDON_TAXI) == LONDON_TAXI && walk.minute == 568);
    assert(marketContact(&walk.contacts, 9821)->flags & MARKET_KNOWS);
    checkpoint(&walk);
    assert(chaptersArrive(&walk, LONDON_TAXI) == LONDON_TAXI && walk.minute == 568);
    // Refuse the loan and meet Danner with only £3 after keeping the ring.
    taps = "DDDAAA";
    assert(chaptersArrive(&walk, LONDON_POLICE) == LONDON_WATLING);
    assert(!*taps && walk.identityCard && walk.wallet.money == 3 && walk.minute == 595);
    taps = 0;
    assert(chaptersArrive(&walk, LONDON_CARS) == LONDON_CARS);
    assert(walk.wallet.money == 23 && walk.minute == 631 && !campaignResident(&walk, 9817));
    checkpoint(&walk);
    assert(chaptersArrive(&walk, LONDON_CARS) == LONDON_CARS && walk.minute == 631);
    chaptersNext(&c, LONDON_ROOM);
    assert(narrativeCount(&c.history, 31457280) == 1); // Pooly calls about the ring
    assert(campaignInvestigate(&c, GAME_KIOSK, 128, 5));
    checkpoint(&c);
    assert(c.buildings[0].has && c.buildings[0].exactlyness == 128);
    assert(gameAccept(&game) && !chaptersDecline(&c, &game));
}

static GameState importKiosk(Campaign *c)
{
    // reference/driver.json: the real two-person trace, including learning.
    GameState g;
    gameNew(&g);
    assert(gameAdvance(&g, 77) && gamePub(&g, 0) && gameAccept(&g) && g.minute == 660);
    MarketInventory items = {g.tools, g.cars};
    marketSet(&items, GAME_CROWBAR, 1);
    assert(gameOrganize(&g, 12, items.tools, items.cars, 9840, 53, 159));
    GameState planner = g;
    assert(gameFinish(&g, 190, 215) && g.minute == 622 && g.day == 712897);
    assert(!chaptersResume(c, &g));
    assert(gameClear(&g, 62, 58 + 17 + 150 + 10 + 27) && g.minute == 884);
    assert(chaptersResume(c, &g) && !shown);
    assert(c->wallet.money == 12 && !c->wallet.stolen && c->loot[2] == 190);
    assert(c->day == 712897 && c->minute == 884 && c->share == 62);
    assert(c->room == 2 && !c->identityCard && !c->ending);
    assert(c->burglaries == 1 && c->milestone == 1 && !campaignPending(c));
    assert(c->contacts.jobOffers == 1 && c->contacts.people[0].capability == 186);
    MarketContact *driver = marketContact(&c->contacts, 9840);
    assert(driver->flags == (MARKET_JOB | MARKET_KNOWS | MARKET_FILE));
    assert(marketShare(&c->contacts, 9840, 2) == 38);
    assert(campaignResident(c, 9842) && campaignResident(c, 9840));
    assert(campaignTaxi(c, 1) && campaignTaxi(c, 2) && !campaignTaxi(c, 10));
    assert(campaignTaxi(c, 16) && campaignTaxi(c, 22) && campaignTaxi(c, 75));
    assert(campaignBuilding(c, GAME_KIOSK)->completed && !campaignBuilding(c, GAME_KIOSK)->has);
    assert(marketHas(&c->shop.owned, 9510) && marketHas(&c->shop.owned, 15));
    assert(marketHas(&c->shop.stock, 9512) && !marketHas(&c->shop.stock, 9527));
    assert(narrativeCount(&c->history, NARRATIVE_FREE_RIDE) == 1);
    assert(narrativeCount(&c->history, narrativeLocation(8)->id) == 2);
    assert(!narrativeCount(&c->history, NARRATIVE_SEARCH));
    assert(narrativeCount(&c->history, 25165824) == 1 && narrativeCount(&c->history, 25427968) == 1);
    checkpoint(c);
    assert(gameAdvance(&g, 8) && gameSettle(&g, 129));
    assert(chaptersResume(c, &g));
    assert(c->minute == 892 && c->wallet.money == 129 && !c->loot[2]);
    assert(c->wallet.stolen == 190 && c->wallet.myStolen == 117);
    assert(marketContact(&c->contacts, MARKET_MALOYA)->flags & MARKET_KNOWS);
    chaptersNext(c, 0);
    chaptersNext(c, 3);
    assert(!shown && c->minute == 892);
    checkpoint(c);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(c, code) == 22 && !strcmp(code, "CJAE8BG56EBH2ASFEZAAKT"));
    // The full planner uses the same V1 defaults for this exact route.
    GameReplay replay = {.count = 2, .mood = 220, .known = {200, 20},
                         .people = {{130, 0, 84, 44, 174}, {0, 214, 0, 64, 174}}};
    assert(gameStageReplay(&planner, 190, 215, &replay));
    assert(gameClear(&planner, 62, 262) && gameAdvance(&planner, 8) && gameSettle(&planner, 129));
    assert(chaptersResume(c, &planner));
    assert(passwordEncode(c, code) == 22 && !strcmp(code, "CJAE8BG56EBH2ASFEZAAKT"));
    // A longer plan must survive the second review during London import.
    planner.ticks += 1200;
    planner.replay.people[0].wait = 1200;
    assert(chaptersResume(c, &planner));
    return g;
}

static void passwordLimits(Campaign c, GameState game)
{
    Campaign original = c;
    char code[PASSWORD_MAX+2];
    memset(code, 'A', sizeof code - 1);
    code[sizeof code - 1] = 0;
    assert(!passwordDecode(code, &c) && !passwordDecode("", &c));
    assert(!passwordDecode("CJAE8BG56EBH2ASFEZAAK", &c));
    assert(!passwordDecode("CJAE8BG56EBH2ASFEZ0AKT", &c));
    assert(!memcmp(&c, &original, sizeof c));
    campaignInit(&c);
    assert(!passwordEncode(&c, code));

    // A different driver, a later hire and a full set of possible loot IDs
    // exercise the differences from the tutorial defaults and multi-page codes.
    game.driver = 9851;
    assert(chaptersResume(&c, &game));
    assert(marketRecruit(&c.contacts, 9840, 1));
    checkpoint(&c);
    c.wallet = (MarketWallet){UINT32_MAX, 0x12345678, 0xabcdef};
    c.shop.owned.tools = (1UL << MARKET_TOOLS) - 1;
    c.shop.owned.cars = (1UL << MARKET_CARS) - 1;
    c.shop.stock = (MarketInventory){0};
    for (unsigned i = 0; i < MARKET_LOOTS; ++i) c.loot[i] = UINT32_MAX - i;
    assert(passwordEncode(&c, code) > 140);
    checkpoint(&c);
    c.minute = 1440;
    assert(!passwordEncode(&c, code));
}

static void job(Campaign *c, uint32_t id, unsigned number)
{
    assert(campaignInvestigate(c, id, 200, 1));
    assert(marketRecruit(&c->contacts, 9840, 1));
    marketContact(&c->contacts, 9840)->flags |= MARKET_CREW;
    const PoliceReport report = {.escape = POLICE_ESCAPED, .minutes = 90};
    uint8_t at = campaignFinish(c, id, number == 9 ? 10 : 15, 9840, &report, 0);
    assert(at == (number == 3 ? 58 : 3));
    uint32_t pending = campaignPending(c);
    assert(pending);
    if (number == 2 || number == 3)
    {
        nextButton = PAD_B;
        chaptersNext(c, at);
        assert(campaignPending(c) == pending);
        checkpoint(c);
        at = LONDON_ROOM; // career menu retry, including job 3 at Victoria
    }
    chaptersNext(c, at);
    assert(!campaignPending(c) && c->milestone == number && !narrativeCount(&c->history, NARRATIVE_SEARCH));
    assert(narrativeCount(&c->history, pending) == 1);
    if (!c->ending) checkpoint(c);
}

static void throughFive(Campaign *c)
{
    job(c, 509006, 2);
    assert(marketHas(&c->shop.stock, 9527));
    job(c, 509002, 3);
    assert(scenes[58]);
    campaignRetain(c, CAMPAIGN_DOCUMENT, 0);
    job(c, 509104, 4);
    assert(narrativeCount(&c->history, 26738688) && !c->ending);
    chaptersNext(c, 3);
    assert(campaignBuilding(c, 509107)->has && !c->downingDocument);
    job(c, 509009, 5);
    assert(campaignTaxi(c, 61) && !c->inLove);
    Campaign walk = *c;
    assert(chaptersArrive(&walk, LONDON_MALOYA) == LONDON_HOLLAND);
    assert(chaptersArrive(&walk, LONDON_POOLY) == LONDON_HOLLAND);
    assert(chaptersArrive(&walk, LONDON_PARKER) == LONDON_WATLING);
    assert(chaptersArrive(&walk, LONDON_POLICE) == LONDON_WATLING);
    assert(chaptersArrive(&walk, LONDON_MALOYA) == LONDON_MALOYA);
    assert(chaptersArrive(&walk, 61) == 61 && !narrativeCount(&walk.history, 32243712UL));
    assert(chaptersArrive(&walk, 62) == 61 && narrativeCount(&walk.history, 32243712UL));
    chaptersNext(c, LONDON_POLICE);
    assert(narrativeCount(&c->history, 27000832));
}

static void badge(void)
{
    Campaign c;
    GameState g;
    gameNew(&g);
    unsigned trip = GAME_FREE_RIDE | GAME_BADGE | GAME_DANNER | GAME_PAID_ROOM;
    assert(gameAdvance(&g, 257) && gamePub(&g, trip | GAME_GIFT) && g.money == 13);
    taps = "AAADAAAAA";
    assert(chaptersDecline(&c, &g) && !*taps);
    taps = 0;
    checkpoint(&c);
    assert(c.identityCard && c.wallet.money == 13 && c.loot[9634 - MARKET_LOOT] == 320);
    assert(narrativeCount(&c.history, NARRATIVE_FREE_RIDE) == 1);
    assert(marketContact(&c.contacts, 9822)->flags & MARKET_KNOWS);

    assert(gameAccept(&g) && g.money == 28);
    MarketInventory items = {g.tools, g.cars};
    marketSet(&items, GAME_CROWBAR, 1);
    assert(!gameOrganize(&g, 23, items.tools, items.cars, 9840, 53, 159));
    assert(gameOrganize(&g, 22, items.tools, items.cars, 9840, 53, 159));
    assert(gameFinish(&g, 190, 215) && gameClear(&g, 62, 270) && gameSettle(&g, 139));
    assert(chaptersResume(&c, &g));
    checkpoint(&c);
    assert(c.identityCard && c.wallet.money == 139 && c.wallet.myStolen == 117);
    assert(narrativeCount(&c.history, NARRATIVE_FREE_RIDE) == 1);
    assert(narrativeCount(&c.history, NARRATIVE_GLUDO) == 1);
    assert(narrativeCount(&c.history, NARRATIVE_DANNER) == 1);
    assert(!campaignResident(&c, 9817) && (marketContact(&c.contacts, 9817)->flags & MARKET_KNOWS));
    throughFive(&c);
    chaptersNext(&c, LONDON_WALRUS);
    assert(!c.ending && narrativeCount(&c.history, 30932992) && !narrativeCount(&c.history, 31195136));

    // Visiting Danner with the loan still in hand leaves him in London.
    gameNew(&g);
    assert(gamePub(&g, trip | GAME_LOAN) && g.money == 3);
    taps = "AAADAAAAA";
    assert(chaptersDecline(&c, &g) && !*taps);
    taps = 0;
    checkpoint(&c);
    assert(c.identityCard && campaignResident(&c, 9817));
}

static void throughEight(Campaign *c, int romance)
{
    if (romance)
    {
        chaptersNext(c, 62);
        chaptersNext(c, 3);
        chaptersNext(c, 58);
        chaptersNext(c, 49);
        assert(narrativeCount(&c->history, 30932992) && narrativeCount(&c->history, 31195136));
        assert(c->ending == CAMPAIGN_DART);
        return;
    }
    job(c, 509008, 6);
    job(c, 509013, 7);
    uint32_t before = c->wallet.money;
    job(c, 509017, 8);
    assert(c->wallet.money == before + 15000);
    chaptersNext(c, 3);
    assert(c->wallet.money == before + 15000);
    assert(marketBuy(&c->shop, &c->wallet.money, 10, marketCar(10)->state) == MARKET_OK);
}

static void forced(Campaign *c, int romance)
{
    assert(c->phase == CAMPAIGN_TOWER_JOB && c->southEvents == 15 && c->southMinutes > 2100);
    assert(campaignForced(c)->building == CAMPAIGN_TOWER && !marketHas(&c->shop.owned, 10));
    assert(narrativeCount(&c->history, 40108032) == 1);
    assert(narrativeCount(&c->history, 41418752) == !romance);
    assert(narrativeCount(&c->history, 44040192) == romance);
    Campaign visit = *c;
    for (unsigned i = 0; i < 2; ++i)
    {
        uint32_t start = visit.day * 1440 + visit.minute;
        chaptersTowerSurvey(&visit, 0);
        uint32_t elapsed = visit.day * 1440 + visit.minute - start;
        assert(elapsed >= 1180 && elapsed <= 1718);
        assert(campaignBuilding(&visit, CAMPAIGN_TOWER)->strike == 5 * (i+1));
        assert(campaignBuilding(&visit, CAMPAIGN_TOWER)->exactlyness == (romance || i ? 255 : 128));
        checkpoint(&visit);
    }
    visit = *c;
    uint32_t start = visit.day * 1440 + visit.minute;
    taps = "BA"; // end the timed visit, acknowledge its summary
    chaptersTowerSurvey(&visit, 1);
    assert(!*taps && scenes[47]);
    taps = 0;
    uint32_t elapsed = visit.day * 1440 + visit.minute - start;
    assert(elapsed >= 1120 && elapsed < 1658 + 1440);
    assert(campaignBuilding(&visit, CAMPAIGN_TOWER)->exactlyness >
           campaignBuilding(c, CAMPAIGN_TOWER)->exactlyness);
    checkpoint(&visit);
    Campaign crown = *c;
    campaignRetain(&crown, CAMPAIGN_CROWN, 500000);
    assert(campaignFinal(&crown, CAMPAIGN_TOWER, POLICE_ESCAPED, 0));
    checkpoint(&crown);
    assert(crown.jewels && crown.loot[CAMPAIGN_CROWN - MARKET_LOOT] == 500000);
    unsigned before = shown;
    chaptersNext(c, 3);
    assert(shown == before);
    assert(campaignFinal(c, CAMPAIGN_TOWER, POLICE_ESCAPED, 0));
    unsigned briefings = pictures[168];
    chaptersNext(c, 66);
    assert(pictures[168] == briefings + 1);
    assert(shown > before && scenes[25] && scenes[66] && campaignForced(c)->mandatoryPlan);
    checkpoint(c);
    Campaign failed = *c;
    chaptersTowerSurvey(&failed, 0);
    chaptersTowerSurvey(&failed, 1);
    assert(!memcmp(&failed, c, sizeof failed));
    assert(campaignFinal(&failed, CAMPAIGN_STARFORD, POLICE_ESCAPED, 0));
    before = shown;
    chaptersEnding(&failed);
    assert(shown > before && scenes[60]);
    assert(campaignFinal(c, CAMPAIGN_STARFORD, POLICE_ESCAPED, 1));
    before = shown;
    chaptersEnding(c);
    assert(shown == before && c->ending == (romance ? CAMPAIGN_WITH_SABIEN : CAMPAIGN_ALONE));
}

int main(void)
{
    Campaign c;
    GameState game = importKiosk(&c);
    passwordLimits(c, game);
    ++game.loot;
    assert(!chaptersResume(&c, &game));
    throughFive(&c);
    Campaign dart = c;
    throughEight(&dart, 1);
    Campaign solo = c;
    throughEight(&solo, 0);
    job(&solo, 509007, 9);
    forced(&solo, 0);

    // Without Gludo's badge, decline Dart's offer before meeting Sabien.
    chaptersNext(&c, 61);
    chaptersNext(&c, 3);
    chaptersNext(&c, 58);
    choice = 1;
    chaptersNext(&c, 49);
    assert(!c.ending && !choice);
    chaptersNext(&c, 49);
    assert(narrativeCount(&c.history, 35913728) && pictures[157] == 1);
    job(&c, 509008, 6);
    assert(c.present);
    chaptersNext(&c, 7);
    assert(campaignBuilding(&c, CAMPAIGN_TOWER)->exactlyness == 175);
    job(&c, 509013, 7);
    chaptersNext(&c, 61);
    job(&c, 509017, 8);
    chaptersNext(&c, 61);
    assert(c.inLove && pictures[165] == 1);
    assert(marketBuy(&c.shop, &c.wallet.money, 10, marketCar(10)->state) == MARKET_OK);
    Campaign family = c;
    choice = 1;
    job(&family, 509007, 9);
    assert(family.ending == CAMPAIGN_FAMILY && !family.southStarted);
    assert(pictures[152] == 1);
    job(&c, 509007, 9);
    assert(pictures[152] == 1);
    forced(&c, 1);
    decline();
    badge();
    puts("Chapters: kiosk, London jobs, Dart, family, Tower, Starford and both monastery branches passed");
    return 0;
}
