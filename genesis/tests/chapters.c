#include "chapters.h"
#include "kiosk_trace.h"
#include "panel.h"
#include "password.h"
#include "password_reject.h"
#include "random_game.h"
#include "residents.h"
#include "streets.h"
#include "cues.h"
#include "effects.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned shown, scenes[82], choice, nextButton, frame;
uint32_t vtimer;
static unsigned pictures[256];
static unsigned dossiers[2];
static const char *taps;
void streetObserve(int active) { (void)active; }
static unsigned applause, cork, firstGuest, lastGuest, blasts;
void audioPlay(Music track) { (void)track; }
void effectsPlay(Effect cue)
{
    if (cue == SFX_BIRTHD2) { assert(pictures[172]); ++applause; firstGuest = shown; }
    if (cue == SFX_BIRTHD1) { ++cork; lastGuest = shown; }
    if (cue == SFX_BLAST) ++blasts;
}
void streetTimed(unsigned short picture, short ticks)
{
    assert(ticks);
    streetIllustration(picture);
    // The animation probe checks the actual renderer's flash and skip timing.
    if (picture == 176) effectsPlay(SFX_BLAST);
}
void streetIllustration(unsigned short picture)
{
    assert(picture < 256);
    ++pictures[picture];
}
void streetBackdrop(unsigned short location)
{
    assert(location < 82);
    ++scenes[location];
}
void travelScene(unsigned short location)
{
    cueLocation(location);
    streetBackdrop(location);
}
void panelClear(void) { }
void panelShow(void) { assert(++shown < 3000); }
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    ++vtimer;
    cueTick();
    assert(++frame < 20000);
    if (!(frame & 1)) return 0;
    if (taps)
    {
        char key = *taps++;
        if (key == 'C') return PAD_C;
        if (key == 'U') return PAD_UP;
        if (key == 'S') return PAD_START;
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
    if (y == 3 && x == 36 && !strcmp(text, "175")) ++dossiers[0];
    if (y == 3 && x == 36 && !strcmp(text, "255")) ++dossiers[1];
    if (choice && x == 3 && (!strcmp(text, "Das kann ich nicht.") || strstr(text, "Dimensionsbrecher")))
    {
        nextButton = PAD_DOWN;
        choice = 0;
    }
}

static unsigned checkpoint(Campaign *c)
{
    Campaign original = *c;
    char code[PASSWORD_MAX+1], again[PASSWORD_MAX+1];
    unsigned n = passwordEncode(c, code);
    assert(n && n == strlen(code) && n <= PASSWORD_MAX);
    assert(strchr(c->met[0] ? "QR" : "GHNP", code[0]));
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
    assert(!memcmp(original.placements, c->placements, sizeof c->placements));
    assert(!memcmp(original.cars, c->cars, sizeof c->cars));
    assert(!memcmp(original.skills, c->skills, sizeof c->skills));
    assert(!memcmp(original.met, c->met, sizeof c->met));
    assert(!memcmp(original.recognition, c->recognition, sizeof c->recognition));
    assert(!memcmp(original.carStrike, c->carStrike, sizeof c->carStrike));
    assert(c->phase == original.phase && c->inLove == original.inLove && c->jewels == original.jewels);
    assert(c->room == original.room && c->identityCard == original.identityCard);
    assert(c->present == original.present && c->suitcase == original.suitcase);
    assert(c->downingDocument == original.downingDocument);
    assert(c->southStarted == original.southStarted && c->southMinutes == original.southMinutes &&
           c->southEvents == original.southEvents);
    assert(c->burglaries == original.burglaries && c->milestone == original.milestone);
    assert(c->ending == original.ending && campaignPending(c) == campaignPending(&original));
    assert(!memcmp(&original.contacts, &c->contacts, sizeof c->contacts));
    assert(!memcmp(&original.history, &c->history, sizeof c->history));
    assert(!memcmp(&original.choices, &c->choices, sizeof c->choices));
    assert(c->rng && c->rng == original.rng);
    uint32_t live = original.rng, loaded = c->rng;
    static const uint16_t limits[] = {1, 6, 10, 255, 2500, 12750, UINT16_MAX};
    for (unsigned i = 0; i < sizeof limits / sizeof *limits; ++i)
    {
        assert(gameDraw(&live, limits[i]) == gameDraw(&loaded, limits[i]));
        assert(live && live == loaded);
    }
    printf("Password %u/%u: %u characters\n", c->burglaries, c->phase, n);
    return n;
}

static void decline(void)
{
    memset(scenes, 0, sizeof(scenes));
    Campaign c = {.day = 1};
    GameState game;
    gameNew(&game);
    Opening o = {.rng = CAMPAIGN_INITIAL_RNG, .receptions = 1, .hotel = 1, .name = 2,
                 .visits = {[LONDON_STATION] = 1, [LONDON_HOLLAND] = 2, [LONDON_ROOM] = 1}};
    game.opening = &o;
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
    assert(c.choices.briggs == 2 && c.choices.monastery == 2 && !c.choices.sailor);
    assert(narrativeCount(&c.history, NARRATIVE_BRIGGS) == 1);
    assert(!narrativeEligible(&c.history, NARRATIVE_BRIGGS, LONDON_PUB));
    assert(chaptersNext(&c, 62) == LONDON_NONE); // Sabien's flat still locked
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
    assert(c.choices.pooly == 1);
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
    static Opening o;
    o = (Opening){.rng = CAMPAIGN_INITIAL_RNG, .receptions = 1, .hotel = 1, .name = 2, .hired = {9840}, .sailor = 2,
                  .balance = 12, .stockTools = marketInitial.stock.tools, .stockCars = marketInitial.stock.cars,
                  .visits = {[LONDON_STATION] = 1, [LONDON_HOLLAND] = 2, [LONDON_ROOM] = 1,
                             [LONDON_PUB] = 1, [LONDON_TOOLS] = 1, [LONDON_PARKING] = 1}};
    g.opening = &o;
    assert(gameAdvance(&g, 77) && gamePub(&g, 0) && gameAccept(&g) && g.minute == 660);
    MarketInventory items = {g.tools, g.cars};
    marketSet(&items, GAME_CROWBAR, 1);
    assert(gameOrganize(&g, 12, items.tools, items.cars, 9840, 53, 159));
    assert(registerReplay(&g) && g.minute == 622 && g.day == 712897);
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
    assert(!narrativeCount(&c->history, NARRATIVE_FREE_RIDE));
    assert(!narrativeCount(&c->history, narrativeLocation(LONDON_TAXI)->id));
    assert(narrativeCount(&c->history, narrativeLocation(LONDON_HOLLAND)->id) == 2);
    assert(c->choices.briggs == 1 && c->choices.hotel == 1 && c->choices.name == 2);
    assert(c->choices.sailor == 2 && !c->choices.kioskDealer);
    assert(!narrativeCount(&c->history, NARRATIVE_SEARCH));
    assert(narrativeCount(&c->history, 25165824) == 1 && narrativeCount(&c->history, 25427968) == 1);
    checkpoint(c);
    // Two synthetic quotes for the same payout: dealer identity and the
    // contact changes must follow the actual sale, even with a replaced hire.
    Opening other = o;
    other.hired[2] = 9851;
    other.dealer = LONDON_POOLY;
    other.rate = 255;
    openingVisit(&other, other.dealer);
    GameState pooly = g;
    pooly.opening = &other;
    assert(gameAdvance(&pooly, 8) && gameSettle(&pooly, 129));
    Campaign alternate;
    assert(chaptersResume(&alternate, &pooly));
    assert(alternate.choices.kioskDealer == 2 && alternate.contacts.jobOffers == 2);
    assert(marketContact(&alternate.contacts, 9851)->flags & MARKET_JOIN);
    assert(marketContact(&alternate.contacts, MARKET_POOLY)->known >
           marketContact(&c->contacts, MARKET_POOLY)->known);
    checkpoint(&alternate);
    assert(gameAdvance(&g, 8) && gameSettle(&g, 129));
    o.dealer = LONDON_MALOYA;
    o.rate = 255;
    openingVisit(&o, o.dealer);
    assert(chaptersResume(c, &g));
    assert(c->minute == 892 && c->wallet.money == 129 && !c->loot[2]);
    assert(c->wallet.stolen == 190 && c->wallet.myStolen == 117);
    assert(marketContact(&c->contacts, MARKET_MALOYA)->flags & MARKET_KNOWS);
    assert(c->choices.kioskDealer == 1);
    chaptersNext(c, 0);
    chaptersNext(c, 3);
    assert(!shown && c->minute == 892);
    checkpoint(c);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(c, code));
    printf("Justin/Maloya: %s\n", code);
    // A longer plan must survive the second review during London import.
    GameState planner = g;
    planner.ticks += 1200;
    planner.replay.people[0].wait = 1200;
    assert(chaptersResume(c, &planner));
    return g;
}

static void legacy(void)
{
    // V1 Justin/Maloya, Tower and Sabien/Starford checkpoints.
    static const char *const codes[] = {
        "CJAE8BG56EBH2ASFEZAAKT",
        "DSMCAB5GVYBZJCSPSGTFL23BEDCN659999UEQJTEJAGLCJBZCGEYT4A9JUAFEYAWJB9634ZSEM",
        "DSMCAB5KVZ5S567ALDHSCEXMDEEUGEH3Z9999EJ6TCJSANWESDQENKPDWB8TEALKNBJSD93F4234ZTY2SAK3"
    };
    Campaign c;
    for (unsigned i = 0; i < sizeof codes / sizeof *codes; ++i)
    {
        memset(&c, 0xff, sizeof c);
        assert(passwordDecode(codes[i], &c));
        assert(c.rng == CAMPAIGN_INITIAL_RNG && !memcmp(&c.choices, &(CampaignChoices){0}, sizeof c.choices));
        if (!i) assert(c.burglaries == 1 && c.wallet.money == 129 && c.minute == 892 && c.share == 62);
        else assert(c.burglaries == 9 && c.phase == (i == 1 ? CAMPAIGN_TOWER_JOB : CAMPAIGN_LAST_JOB));
        checkpoint(&c);
    }
}

static void interrupts(void)
{
    Campaign c;
    campaignInit(&c);
    narrativeRecord(&c.history, londonSceneId(LONDON_ROOM));
    narrativeRecord(&c.history, 28573696UL); // sixth job enables GeschenkImHotel
    // Same location and clock. The 36th candidate needs a roll <= 221.
    c.rng = 1116; // 222: miss, check all 52 candidates
    assert(chaptersArrive(&c, LONDON_HOTEL) == LONDON_HOTEL);
    assert(!c.present && c.rng == 0xb5c7be0aUL);
    c.rng = 273; // 221: select and stop
    assert(chaptersArrive(&c, LONDON_HOTEL) == LONDON_HOTEL);
    uint32_t rng = 0xde0fcc84UL; // after selecting the scene
    gameDraw(&rng, 57);
    gameDraw(&rng, 57);
    for (unsigned i = 0; i < 52; ++i) gameDraw(&rng, 255); // hotel after the present
    assert(c.present && c.rng == rng);

    campaignInit(&c);
    narrativeRecord(&c.history, 28835840UL); // seventh job enables the birthday
    Campaign guests = c;
    marketContact(&guests.contacts, MARKET_MARY)->flags |= MARKET_KNOWS;
    unsigned before = shown;
    applause = cork = 0;
    assert(chaptersArrive(&c, LONDON_WALRUS) == LONDON_WALRUS);
    assert(applause == 1 && cork == 1 && firstGuest == before && lastGuest < shown);
    unsigned pages = shown - before;
    unsigned greetingPages = lastGuest - firstGuest;
    before = shown;
    assert(chaptersArrive(&guests, LONDON_WALRUS) == LONDON_WALRUS);
    assert(applause == 2 && cork == 2 && firstGuest == before && lastGuest < shown);
    assert(lastGuest - firstGuest > greetingPages);
    assert(narrativeCount(&c.history, 38797312UL) && shown - before > pages);
    assert(c.rng != guests.rng); // attendance moves a real person
    assert(residentsLocation(&guests, MARKET_MARY) == LONDON_WALRUS);

    // Same acceptance pattern as the German E1 trace. Skip the five
    // excluded contacts before rolling; the three guests arrive newest
    // acquaintance first, so the oldest of those three heads the pub list.
    campaignInit(&c);
    narrativeRecord(&c.history, 28835840UL);
    const unsigned ids[] = {9844, 9824, 9822, 9825, 9814, 9840, 9846, 9805, 9823, 9847};
    for (unsigned i = 0; i < sizeof ids / sizeof *ids; ++i)
    {
        campaignKnow(&c, ids[i]);
        unsigned j = ids[i] - MARKET_MATT;
        c.residents[j/8] |= 1u << (j%8);
    }
    campaignKnow(&c, 9824);
    c.rng = 8; // [2,7,5,7,3] after the interrupt scan
    checkpoint(&c);
    Campaign saved = c;
    taps = "AB";
    assert(chaptersArrive(&c, LONDON_WALRUS) == LONDON_NONE && !*taps);
    assert(!memcmp(&c, &saved, sizeof c));
    taps = "AAAA";
    assert(chaptersArrive(&c, LONDON_WALRUS) == LONDON_WALRUS && !*taps);
    taps = NULL;
    uint16_t pub[3];
    assert(residentsHere(&c, LONDON_WALRUS, pub, 3) >= 3);
    assert(pub[0] == 9844 && pub[1] == 9825 && pub[2] == 9840);
    assert(!memcmp(saved.met, c.met, sizeof c.met));
    checkpoint(&c);
    puts("V7 Walrus: cancel, retry and restore preserve ordered guests 9840, 9825, 9844");

    // Both skips must stop at Gludo's question. B replays the approach
    // without another departure. After A it cannot undo the prison reply.
    campaignInit(&c);
    narrativeRecord(&c.history, NARRATIVE_FIRST_JOB);
    unsigned police = scenes[7], monastery = scenes[60];
    taps = "CCSB" "SABAA";
    assert(chaptersArrive(&c, LONDON_HOLLAND) == LONDON_NONE && !*taps);
    assert(c.ending == CAMPAIGN_PRISON && c.choices.sailor == 1 && c.day == 719792);
    chaptersEnding(&c);
    assert(scenes[7] == police + 1 && scenes[60] == monastery + 1);
    taps = 0;
}

static void exactHistory(Campaign c)
{
    // Goldberg on foot, Briggs accepted. No free ride, Pooly or letter.
    // First exercise the save before organization or any completed job.
    Campaign opening;
    assert(campaignCheckpoint(&opening, 0, 0, CAMPAIGN_LONDON, 0, 1));
    opening.choices = (CampaignChoices){.hotel = 1, .name = 2, .briggs = 1};
    marketSet(&opening.shop.owned, GAME_FIAT, 1);
    assert(opening.buildings[0].has && !narrativeCount(&opening.history, NARRATIVE_FREE_RIDE));
    checkpoint(&opening);
    assert(!narrativeCount(&opening.history, NARRATIVE_FREE_RIDE));

    // A synthetic checkpoint without the room interrupts or their contacts.
    c.choices = opening.choices;
    narrativeReset(&c.history, NARRATIVE_FREE_RIDE);
    narrativeReset(&c.history, 31457280UL);
    narrativeReset(&c.history, 46399488UL);
    narrativeReset(&c.history, narrativeLocation(LONDON_TAXI)->id);
    marketContact(&c.contacts, 9821)->flags &= ~MARKET_KNOWS;
    marketContact(&c.contacts, MARKET_POOLY)->flags &= ~MARKET_KNOWS;
    memset(c.met, 0, sizeof c.met); // legacy state without meeting order
    checkpoint(&c);
    assert(!narrativeCount(&c.history, NARRATIVE_FREE_RIDE));

    // Exercise every answer field, repeatable interrupts and a zero
    // overriding the scripted room visit. These are synthetic inputs.
    narrativeReset(&c.history, narrativeLocation(LONDON_ROOM)->id);
    narrativeRecord(&c.history, NARRATIVE_HOTEL);
    narrativeRecord(&c.history, 28049408UL); // repeatable Maloya refusal
    narrativeRecord(&c.history, 28049408UL);
    c.rng = 0x81234567UL;
    c.choices = (CampaignChoices){.hotel = 5, .name = 4, .gludo = 3, .danner = 2, .sailor = 2,
                                  .briggs = 1, .monastery = 2, .pooly = 3, .raid = 1,
                                  .dart = 2, .confession = 1, .kioskDealer = 3};
    c.taxi[81/8] ^= 1u << (81%8);
    checkpoint(&c);

    // Exercise both sides of the index/bitmap crossover and every counter
    // prefix. The last count tests the highest legal narrative index.
    campaignInit(&c);
    c.room = 1;
    for (unsigned i = 0; i < 14; ++i) c.history.count[i] = i + 1;
    unsigned sparse = checkpoint(&c);
    c.history.count[NARRATIVE_SCENES-1] = UINT16_MAX;
    unsigned dense = checkpoint(&c);
    assert(dense > sparse && dense <= sparse + 5);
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
    assert(c.rng == CAMPAIGN_INITIAL_RNG && checkpoint(&c));
    unsigned n = passwordEncode(&c, code);
    assert(!strcmp(code, "GACRDQ8P3AAAAAAAACD6APUAAAAAASG"));
    // Empty completed mask: 13 header bits, RNG, answers, room, history.
    reject(&original, code, 0, 4, 8); // unrecognized version
    reject(&original, code, 0, 4, 4); // V4 with an empty car list
    reject(&original, code, 13, 32, 0);
    reject(&original, code, 45, 3, 6); // invalid hotel answer
    reject(&original, code, 72, 2, 3); // invalid room
    reject(&original, code, 87, 11, 1440);
    reject(&original, code, (n-2)*5 - 1, 1, 1); // nonzero padding
    code[n-2] = code[n] = 'A';
    code[n+1] = 0;
    reject(&original, code, 0, 0, 0); // whole extra symbol
    code[n-3] = 0;
    reject(&original, code, 0, 0, 0); // valid checksum, short payload
    c.history.count[0] = c.history.count[1] = 1;
    assert(passwordEncode(&c, code));
    reject(&original, code, 76, 8, NARRATIVE_SCENES);
    reject(&original, code, 86, 8, 0); // duplicate index
    c.history.count[0] = 5;
    assert(passwordEncode(&c, code));
    reject(&original, code, 87, 16, 1); // noncanonical long-form counter
    c.rng = 0;
    assert(!passwordEncode(&c, code));
    c.rng = 1;
    c.choices.sailor = 3;
    assert(!passwordEncode(&c, code));

    // A different driver, a later hire and a full set of possible loot IDs
    // exercise the differences from the tutorial defaults and multi-page codes.
    game.people[1] = game.driver = 9851;
    game.replay.known[1] = marketPerson(game.driver)->known;
    Opening o = *game.opening;
    game.opening = &o;
    o.hired[0] = game.driver;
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
    // Stress all variable-length lists and the full-width history together.
    c.day = c.rng = UINT32_MAX;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i) c.history.count[i] = UINT16_MAX;
    for (unsigned i = 0; i < 28; ++i) c.buildings[i].strike = 254;
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
        c.contacts.people[i] = (MarketContact){1531, 254, 31};
    c.taxi[0] ^= 1;
    assert(checkpoint(&c) > 1400);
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
        uint32_t rng = c->rng;
        assert(chaptersNext(c, at) == LONDON_NONE);
        assert(campaignPending(c) == pending && c->rng == rng);
        checkpoint(c);
        at = LONDON_ROOM; // career menu retry, including job 3 at Victoria
    }
    unsigned stop = chaptersNext(c, at);
    if (number == 3) assert(stop == LONDON_STATION);
    if (number == 4) assert(stop == LONDON_POLICE);
    if (number == 9) assert(stop == LONDON_ROOM && c->phase == CAMPAIGN_FLIGHT && c->minute == 559);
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
    unsigned shownPalace = dossiers[1];
    chaptersNext(c, 3);
    assert(dossiers[1] == shownPalace + 1);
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
    Opening o = {.rng = CAMPAIGN_INITIAL_RNG, .receptions = 2, .hotel = 2, .gludo = 4, .danner = 1,
                 .visits = {[LONDON_ROOM] = 1, [LONDON_TAXI] = 3}};
    g.opening = &o;
    unsigned trip = GAME_FREE_RIDE | GAME_BADGE | GAME_DANNER | GAME_PAID_ROOM;
    assert(gameAdvance(&g, 257) && gamePub(&g, trip | GAME_GIFT) && g.money == 13);
    taps = "AAADAAAAA";
    assert(chaptersDecline(&c, &g) && !*taps);
    taps = 0;
    checkpoint(&c);
    assert(c.identityCard && c.wallet.money == 13 && c.loot[9634 - MARKET_LOOT] == 320);
    assert(c.choices.gludo == 4 && c.choices.danner == 1 && !c.choices.name);
    assert(narrativeCount(&c.history, NARRATIVE_HOTEL) == 2);
    assert(narrativeCount(&c.history, NARRATIVE_FREE_RIDE) == 1);
    assert(marketContact(&c.contacts, 9822)->flags & MARKET_KNOWS);

    assert(gameAccept(&g) && g.money == 28);
    MarketInventory items = {g.tools, g.cars};
    marketSet(&items, GAME_CROWBAR, 1);
    assert(!gameOrganize(&g, 23, items.tools, items.cars, 9840, 53, 159));
    assert(gameOrganize(&g, 22, items.tools, items.cars, 9840, 53, 159));
    assert(registerReplay(&g) && gameClear(&g, 62, 270) && gameSettle(&g, 139));
    o.hired[0] = 9840;
    o.balance = 22;
    o.stockCars = marketInitial.stock.cars;
    o.stockTools = marketInitial.stock.tools;
    o.dealer = LONDON_MALOYA;
    o.rate = 255;
    o.sailor = 2;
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
    o.gludo = 1;
    o.danner = 0;
    g.opening = &o;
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

static unsigned go(Campaign *c, unsigned from, unsigned to)
{
    assert(from == LONDON_TAXI ? campaignTaxi(c, to) : londonCanGo(from, to, c->minute));
    narrativeRecord(&c->history, londonSceneId(from));
    campaignAdvance(c, londonLocation(from)->minutes);
    return chaptersArrive(c, to);
}

// Clocks and taxi lists from desktop/e1.tsv through the first Southampton
// arrival. The remainder uses the live cartridge draws.
static void flight(Campaign *c, int retire)
{
    assert(!narrativeCount(&c->history, 44302336UL));
    narrativeRecord(&c->history, NARRATIVE_FREE_RIDE);
    narrativeRecord(&c->history, NARRATIVE_DANNER);
    for (unsigned i = 0; i < LONDON_COUNT; ++i)
        assert(!!campaignTaxi(c, i) == (i == 1 || (c->inLove && i == 61)));
    ResidentWait wait = {0};
    residentsWait(c, 3, &wait);
    assert(c->minute == 619 && go(c, 3, 0) == 0);
    assert(c->minute == 635 + c->inLove * 2);
    assert(go(c, 0, 8) == 8 && go(c, 8, 1) == 1 && c->minute == 663 + c->inLove * 2);
    assert(marketHas(&c->shop.owned, 10));
    blasts = 0;
    if (!c->inLove)
    {
        taps = "CCB"; // explosion, departure, interrupt before first action
        assert(go(c, 1, 51) == LONDON_NONE);
    }
    else
    {
        assert(go(c, 1, 51) == 1 && c->minute == 674);
        assert(go(c, 1, 8) == 8 && go(c, 8, 61) == 61 && c->minute == 699);
        taps = retire ? "CCDAC" : "CCACB"; // repeated C cannot answer
        assert(go(c, 61, 62) == LONDON_NONE);
    }
    assert(!*taps && !marketHas(&c->shop.owned, 10) && blasts == 1);
    taps = 0;
    if (retire) { assert(c->minute == 766); return; }
    assert(c->phase == CAMPAIGN_SOUTH && !c->southMinutes);
    uint32_t rng = c->rng;
    gameDraw(&rng, 120);
    uint16_t minute = c->minute;
    taps = "UABB"; // Information, exit, pause again
    chaptersNext(c, LONDON_ROOM);
    assert(!*taps && c->rng == rng && c->minute == minute && !c->southMinutes);
    taps = 0;
    checkpoint(c);
    chaptersNext(c, LONDON_ROOM);
}

static void forced(Campaign *c, int romance)
{
    assert(c->phase == CAMPAIGN_TOWER_JOB && c->southEvents == 15 && c->southMinutes > 2100);
    assert(campaignForced(c)->building == CAMPAIGN_TOWER && !marketHas(&c->shop.owned, 10));
    assert(narrativeCount(&c->history, 40108032) == 1);
    assert(narrativeCount(&c->history, 41418752) == !romance);
    assert(narrativeCount(&c->history, 44040192) == romance);
    Campaign visit = *c;
    uint32_t roll = visit.rng;
    gameDraw(&roll, 120);
    taps = "UAB";
    assert(!chaptersSouthAction(&visit) && !*taps && visit.minute == c->minute && visit.rng == roll);
    unsigned nap = 180 + gameDraw(&roll, 120);
    taps = "DA";
    assert(!chaptersSouthAction(&visit) && !*taps && visit.minute == (c->minute + nap) % 1440);
    assert(visit.southMinutes == c->southMinutes && visit.southEvents == 15);
    taps = 0;
    visit = *c;
    const CampaignBuilding *tower = campaignBuilding(&visit, CAMPAIGN_TOWER);
    assert(tower->has && !tower->completed && !tower->strike && tower->exactlyness == (romance ? 175 : 0));
    // Same starting time and generator as the V1 Southampton password.
    // Arrive at 02:14; B on the first patrol also dismisses the second.
    // Both award four points before the search ends at 02:40.
    visit.day = 713521;
    visit.minute = 771;
    visit.rng = CAMPAIGN_INITIAL_RNG;
    Campaign start = visit;
    for (unsigned completed = 0; completed <= 1; ++completed)
    {
        Campaign invalid = start;
        invalid.buildings[18].has = completed;
        invalid.buildings[18].completed = completed;
        visit = invalid;
        chaptersObserveTower(&visit);
        assert(!memcmp(&visit, &invalid, sizeof visit));
    }
    visit = start;
    for (unsigned i = 0; i < 2; ++i)
    {
        taps = "BA";
        chaptersObserveTower(&visit);
        assert(!*taps && scenes[47]);
        taps = 0;
        assert(visit.day == 713522 + i && visit.minute == (i ? 931 : 988));
        assert(visit.rng == (i ? 0xf0cba129UL : 0x6032c036UL));
        assert(tower->strike == (i ? 7 : 3) && tower->exactlyness == (romance ? 175 : 0) + 8 * (i + 1));
        assert(narrativeCount(&visit.history, londonSceneId(47)) == i + 1);
        assert(narrativeCount(&visit.history, londonSceneId(63)) == i + 1);
        checkpoint(&visit);
    }
    visit = start;
    taps = "CAA";
    chaptersObserveTower(&visit);
    assert(!*taps && visit.day == 713523 && visit.minute == 759 && visit.rng == 0x3e3b33c7UL);
    taps = 0;
    assert(tower->exactlyness == 255 && tower->strike == 219);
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
    uint32_t rng = c->rng;
    chaptersNext(c, 66);
    assert(c->rng == rng); // briefing with no scene selection
    assert(pictures[168] == briefings + 1);
    assert(shown > before && scenes[25] && scenes[66] && campaignForced(c)->mandatoryPlan);
    checkpoint(c);
    Campaign failed = *c;
    chaptersObserveTower(&failed);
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

static void liveKiosk(void)
{
    Campaign c;
    GameState game;
    Opening route;
    campaignInit(&c);
    assert(!gameFromLondon(&game, &route, &c, GAME_FIAT, 9840));
    assert(campaignCheckpoint(&c, 0, 0, CAMPAIGN_LONDON, 0, 1));
    c.choices = (CampaignChoices){.briggs = 1, .hotel = 1, .name = 2};
    c.minute = 722;
    c.rng = 0xa2b5c4aaUL;
    c.wallet.money = 18;
    marketSet(&c.shop.owned, GAME_FIAT, 1);
    assert(marketBuy(&c.shop, &c.wallet.money, GAME_CROWBAR, 0) == MARKET_OK);
    assert(marketRecruit(&c.contacts, 9840, 1));
    narrativeRecord(&c.history, londonSceneId(LONDON_PUB));
    for (unsigned i = 0; i < 3; ++i) narrativeRecord(&c.history, londonSceneId(LONDON_HOLLAND));
    assert(!gameFromLondon(&game, &route, &c, GAME_FIAT, 9840));
    marketContact(&c.contacts, 9840)->flags |= MARKET_CREW;
    assert(gameFromLondon(&game, &route, &c, GAME_FIAT, 9840) && gameValid(&game));
    assert(game.money == 12 && game.minute == 722 && game.tools == c.shop.owned.tools);
    route.sailor = 2;
    assert(game.driver == 9840 && game.share == 53);
    assert(registerReplay(&game) && gameClear(&game, 62, 262));
    assert(chaptersResume(&c, &game));
    assert(c.contacts.jobOffers == 1 && c.loot[2] == 190);
    assert(narrativeCount(&c.history, NARRATIVE_BRIGGS) == 1);
    assert(narrativeCount(&c.history, londonSceneId(LONDON_HOLLAND)) == 3);
    assert(narrativeCount(&c.history, londonSceneId(LONDON_PUB)) == 1);
    assert(!narrativeCount(&c.history, londonSceneId(LONDON_TOOLS)));
    checkpoint(&c);
}

int main(void)
{
    liveKiosk();
    Campaign c;
    GameState game = importKiosk(&c);
    legacy();
    interrupts();
    exactHistory(c);
    passwordLimits(c, game);
    ++game.loot;
    assert(!chaptersResume(&c, &game));
    throughFive(&c);
    Campaign dart = c;
    throughEight(&dart, 1);
    Campaign solo = c;
    throughEight(&solo, 0);
    job(&solo, 509007, 9);
    flight(&solo, 0);
    forced(&solo, 0);

    // Without Gludo's badge, decline Dart's offer before meeting Sabien.
    assert(chaptersNext(&c, 61) == 61 && !narrativeCount(&c.history, 32243712UL));
    chaptersNext(&c, 62);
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
    assert(dossiers[0] && campaignBuilding(&c, CAMPAIGN_TOWER)->exactlyness == 175);
    job(&c, 509013, 7);
    chaptersNext(&c, 62);
    job(&c, 509017, 8);
    chaptersNext(&c, 61);
    assert(c.inLove && pictures[165] == 1);
    assert(marketBuy(&c.shop, &c.wallet.money, 10, marketCar(10)->state) == MARKET_OK);
    Campaign family = c;
    job(&family, 509007, 9);
    flight(&family, 1);
    assert(family.ending == CAMPAIGN_FAMILY && !family.southStarted);
    assert(family.choices.confession == 2);
    assert(pictures[152] == 1);
    job(&c, 509007, 9);
    flight(&c, 0);
    assert(c.choices.confession == 1);
    assert(pictures[152] == 1);
    forced(&c, 1);
    decline();
    badge();
    puts("Chapters: kiosk, London jobs, Dart, family, Tower, Starford and both monastery branches passed");
    return 0;
}
