#include "chapters.h"
#include "followup.h"
#include "observation_ui.h"
#include "panel.h"
#include "replay_effects.h"
#include "streets.h"
#include "travel.h"

enum { LISSON = 61, SABIEN = 62, SOUTH = 63, STARFORD = 66 };

// Rebuild the SDL opening without playing it twice. The short GameState
// saves the outcome but not the individual counts (reference/pc_story.json).
static int opening(void *context, const NarrativeEvent *e)
{
    if (e->kind == NARRATIVE_CHOICE)
        return e->text == narrativeText("HOTEL_MATT_2"); // reserve, Goldberg, accept Briggs
    campaignOpening(context, e);
    return 0;
}

static void record(Campaign *c, uint8_t location)
{
    narrativeRecord(&c->history, narrativeLocation(location)->id);
}

static int arrivalToPub(Campaign *c, unsigned char trip)
{
    campaignInit(c);
    if (!narrativePlay(NARRATIVE_ARRIVAL, 0, opening, c) ||
        !narrativePlay(NARRATIVE_HOTEL, 0, opening, c) ||
        !narrativePlay(NARRATIVE_MAMI, 0, opening, c)) return 0;
    // Restore one-shot events and their contacts on both Briggs branches.
    // Danner's residency depends on Matt's balance *at the meeting*. Room
    // payment and the optional police loan are already in the trip balance.
    if ((trip & GAME_FREE_RIDE) && !narrativePlay(NARRATIVE_FREE_RIDE, 0, opening, c)) return 0;
    if ((trip & GAME_BADGE) && !narrativePlay(NARRATIVE_GLUDO, 0, opening, c)) return 0;
    if (trip & GAME_DANNER)
    {
        NarrativeFacts facts = {.money = trip & GAME_GIFT ? 3 : 13};
        if (!narrativePlay(NARRATIVE_DANNER, &facts, opening, c)) return 0;
    }
    c->wallet.money = gameTripMoney(trip);
    record(c, LONDON_STATION);
    record(c, LONDON_HOLLAND);
    record(c, LONDON_ROOM);
    record(c, LONDON_HOLLAND);
    return 1;
}

typedef struct {
    Campaign *commit;
    int visible, evil;
} Refusal;

// The cartridge's existing pub pages already cover everything up to and
// including BRIGGS_BRIGGS_5. Only commit the stream after the last page:
// B can cancel even after Matt receives the ring, without a Campaign copy.
static int refusal(void *context, const NarrativeEvent *e)
{
    Refusal *r = context;
    if (e->kind == NARRATIVE_CHOICE && e->text == narrativeText("BRIGGS_MATT_3")) return 1;
    if (r->commit)
    {
        if (e->kind == NARRATIVE_CHOICE) return r->evil;
        campaignOpening(r->commit, e);
        return 0;
    }
    if (!r->visible && e->text == narrativeText("BRIGGS_MR_WHISKY")) r->visible = 1;
    if (!r->visible) return 0;
    if (e->kind == NARRATIVE_VISIT) travelScene(e->value);
    int answer = narrativePanel(0, e);
    if (e->kind == NARRATIVE_CHOICE) r->evil = answer;
    return answer;
}

int chaptersDecline(Campaign *c, const GameState *game)
{
    if (!c || !game || game->events != (GAME_ARRIVED | GAME_MET_BRIGGS | GAME_ADVENTURE) ||
        !gameValid(game)) return 0;
    Refusal r = {0};
    if (!narrativePlay(NARRATIVE_BRIGGS, 0, refusal, &r) || !arrivalToPub(c, game->trip)) return 0;
    c->day = game->day;
    c->minute = game->minute;
    c->wallet.money = game->money;
    r.commit = c;
    uint32_t next = narrativePlay(NARRATIVE_BRIGGS, 0, refusal, &r);
    if (next != narrativeLocation(LONDON_HOLLAND)->id) return 0;
    travelScene(LONDON_HOLLAND);
    return 1;
}

// Restore the learned totals, not just the original organization quote.
// policeKioskTeam returns a share, but its scratch contacts do not persist.
static void learned(Campaign *c, uint16_t person)
{
    const MarketPerson *p = marketPerson(person);
    MarketContact *contact = marketContact(&c->contacts, person);
    for (unsigned i = 0; i < 6; ++i)
    {
        unsigned skill = p->ability[i];
        if (!skill) continue;
        unsigned increase = person == MARKET_MATT && i == 1 ? 15 : 10;
        if (skill / 10 > increase) increase = skill / 10;
        contact->capability += skill + increase > 255 ? 255 - skill : increase;
    }
}

static void sale(Campaign *c, const GameState *game)
{
    // settle() stores the balance, not the dealer. Match its fixed draws
    // against the retained equipment budget; prefer the reference Maloya
    // sale if intervening trades make the dealer ambiguous.
    uint32_t *cash = &c->loot[GAME_CASH - MARKET_LOOT];
    uint8_t type = marketLoot(GAME_CASH)->type;
    MarketQuote quote = {0};
    for (unsigned i = 0; i < MARKET_DEALERS; ++i)
    {
        const MarketDealer *dealer = &marketDealers[i];
        int reference = dealer->person == MARKET_MALOYA;
        MarketQuote q = marketQuote(&c->contacts, dealer->location, type, dealer->base[type] / (reference ? 4 : 8));
        unsigned offer = marketLootOffer(*cash, q.rate);
        if (!offer) continue;
        if (reference) quote = q;
        if (c->wallet.money + marketPayout(offer, game->share) == game->money)
        {
            quote = q;
            break;
        }
    }
    if (marketSellLoot(&c->contacts, &c->wallet, quote, GAME_CASH, cash, game->share))
    {
        marketContact(&c->contacts, marketDealer(quote.location)->person)->flags |= MARKET_KNOWS;
        record(c, LONDON_HOLLAND);
        record(c, quote.location);
    }
}

int chaptersResume(Campaign *c, const GameState *game)
{
    if (!c || !game || !(game->events & GAME_CLEARED) || !gameValid(game)) return 0;
    static PoliceReport report;
    uint8_t share = game->share;
    if (policeKioskResult(&report, game, &share) != POLICE_ESCAPED || report.caught) return 0;

    if (!arrivalToPub(c, game->trip)) return 0;
    static const uint32_t story[] = {NARRATIVE_BRIGGS, 31457280UL, 46399488UL};
    for (unsigned i = 0; i < sizeof(story) / sizeof(*story); ++i)
        if (!narrativePlay(story[i], 0, opening, c)) return 0;
    if (!(game->trip & GAME_FREE_RIDE) && !narrativePlay(NARRATIVE_FREE_RIDE, 0, opening, c)) return 0;
    static const uint8_t route[] = {4, 0, 8, 2, 6, 2, 8, 0, 48, 3};
    for (unsigned i = 0; i < sizeof(route); ++i) record(c, route[i]);

    c->shop.owned = (MarketInventory){game->tools, game->cars};
    c->shop.stock.cars &= ~game->cars;
    for (uint16_t id = MARKET_TOOL; id < MARKET_TOOL + MARKET_TOOLS; ++id)
        if (marketHas(&c->shop.owned, id) && marketHas(&c->shop.stock, id))
            c->wallet.money -= marketTool(id)->value;
    if (!marketRecruit(&c->contacts, game->driver, 1)) return 0;
    marketContact(&c->contacts, game->driver)->flags |= MARKET_CREW;
    learned(c, MARKET_MATT);
    learned(c, game->driver);
    uint16_t cash = game->replay.count ? game->replay.cash : 190;
    if (cash) campaignRetain(c, GAME_CASH, cash);
    if (game->cigars) campaignRetain(c, GAME_CIGARS, game->cigars);
    if (campaignFinish(c, GAME_KIOSK, GAME_FIAT, game->driver, &report, 0) != LONDON_ROOM ||
        campaignScene(c, NARRATIVE_FIRST_JOB, LONDON_ROOM, 0) != LONDON_ROOM ||
        campaignScene(c, 25427968UL, LONDON_ROOM, 0) != LONDON_ROOM) return 0;
    record(c, LONDON_ROOM);
    if (campaignScene(c, 25165824UL, LONDON_HOLLAND, 1) != LONDON_HOLLAND) return 0;
    c->share = game->share;
    if (game->events & GAME_SETTLED) sale(c, game);
    // The tutorial is authoritative for trades and elapsed time. The
    // replay above is solely to reconstruct the missing campaign relations.
    c->wallet.money = game->money;
    c->day = game->day;
    c->minute = game->minute;
    return c->loot[GAME_CASH - MARKET_LOOT] == game->loot &&
           c->loot[GAME_CIGARS - MARKET_LOOT] == game->cigars;
}

typedef struct {
    uint16_t seed;
    int choice;
} Visit;

static uint16_t draw(void *context, uint16_t limit)
{
    Visit *visit = context;
    visit->seed = (uint16_t)(visit->seed * 25173U + 13849U);
    return (uint32_t)visit->seed * limit >> 16;
}

static uint8_t probability(void *context) { return draw(context, 255); }
static uint8_t guest(void *context) { return draw(context, 10); }

void chaptersTowerSurvey(Campaign *c, int timed)
{
    // tcDoneSouthhampton charges a journey in each direction. Start the
    // observation clock only once Matt has arrived at the Tower.
    if (!c || !campaignInvestigate(c, CAMPAIGN_TOWER, timed ? 0 : 128, timed ? 0 : 5)) return;
    Visit visit = {(uint16_t)(c->day ^ c->minute ^ SOUTH), 0};
    campaignAdvance(c, 560 + draw(&visit, 270));
    if (timed) observationVisit(c, CAMPAIGN_TOWER);
    else campaignAdvance(c, 60);
    campaignEnterSouth(c, draw, &visit);
}

// Presentation pass only. campaignScene subsequently applies the effects
// once, using the choice we actually showed. VISIT is a temporary backdrop.
static int display(void *context, const NarrativeEvent *e)
{
    Visit *visit = context;
    if (e->kind == NARRATIVE_VISIT) travelScene(e->value);
    if (e->kind == NARRATIVE_PICTURE) streetIllustration(e->value);
    if (e->kind == NARRATIVE_PRESENT && e->value == CAMPAIGN_TOWER) travelScene(47);
    replayStoryEffect(e);
    int answer = narrativePanel(0, e);
    if (e->kind == NARRATIVE_CHOICE) visit->choice = answer;
    return answer;
}

static int play(const Campaign *c, uint32_t scene, const FollowupView *view)
{
    int result = followupPlay(c, scene, view);
    if (result != FOLLOWUP_UNHANDLED) return result;
    Visit *visit = view->context;
    visit->choice = 0;
    NarrativeFacts facts = {c->wallet.money, c->room, c->identityCard, c->loot[9634 - MARKET_LOOT] != 0};
    if (!narrativePlay(scene, &facts, display, visit)) return -1;
    // The three names in the Walrus raid are cosmetic. The actual branch
    // depends on the police badge, not on the selected name.
    return scene == 30932992UL ? 0 : visit->choice;
}

static void hotel(Campaign *c)
{
    unsigned events = campaignHotel(c);
    if (!events) return;
    travelScene(LONDON_ROOM);
    if (events & CAMPAIGN_SOLD_BONES) narrativeRead("KARL_MARX");
    if (events & CAMPAIGN_PALACE_PLANS)
    {
        // INVESTID.TXT, BuckinghamPlansFound (tcCheckForDowning).
        static const NarrativeText plans = {"BuckinghamPlansFound", "Matt Stuvysunt (Erz" AE "hler)",
            "Der Einbruch in Downing Street 10\nhatte sich ausgezahlt. Ich fand\n"
            "geheime Dokumente, die mir die genaue\nPl" AE "ne des Buckingham Palace verrieten.\n"
            "So konnte ich mir eine gef" AE "hrliche\nBeobachtung sparen!", 125, 0};
        narrativePanel(0, &(NarrativeEvent){NARRATIVE_SAY, &plans, 0, 0});
    }
}

static void south(Campaign *c, const FollowupView *view)
{
    // First visit: the three time-consuming SouthhamptonMenu actions all
    // advance the same random interval. Show each threshold just once.
    static const NarrativeText menu = {"SouthhamptonMenu", "SOUTHAMPTON",
        "Spazieren gehen\0Schlafen\0Fischen", 0, 3};
    travelScene(SOUTH);
    if (!c->southStarted) campaignEnterSouth(c, draw, view->context);
    while (c->phase == CAMPAIGN_SOUTH)
    {
        if (narrativePanel(0, &(NarrativeEvent){NARRATIVE_CHOICE, &menu, 0, 0}) < 0) return;
        unsigned bits = campaignSouth(c, 180 + draw(view->context, 120));
        followupSouth(c, bits, view);
    }
}

// During flight only GO/WAIT survive. Follow the remaining route from
// history, including on re-entry after B. Never visit Sabien without the
// walk, the decision in Holland Street, and the newly permitted taxi stop.
static uint8_t flightStop(const Campaign *c)
{
    if (!narrativeCount(&c->history, 44302336UL)) return LONDON_HOLLAND;
    int together = narrativeCount(&c->history, 40370176UL) != 0;
    if (c->inLove && !together) return LONDON_HOLLAND;
    if (!narrativeCount(&c->history, 40108032UL))
        return campaignTaxi(c, LONDON_CARS) ? LONDON_PARKING : LONDON_NONE;
    if (!together) return LONDON_CARS;
    if (narrativeCount(&c->history, 40632320UL)) return SOUTH;
    return campaignTaxi(c, LISSON) ? SABIEN : LONDON_NONE;
}

static unsigned short interrupt(Campaign *c, unsigned short location, uint32_t scene,
                                const FollowupView *view)
{
    travelScene(location);
    streetStoryMusic(scene);
    int answer = play(c, scene, view);
    if (answer < 0) return LONDON_NONE;
    return campaignScene(c, scene, location, answer);
}

unsigned short chaptersArrive(Campaign *c, unsigned short location)
{
    if (!c || c->ending || c->phase != CAMPAIGN_LONDON || campaignPending(c) ||
        location >= LONDON_COUNT) return LONDON_NONE;
    const NarrativeScene *place = narrativeLocation(location);
    if (!place) return LONDON_NONE;
    Visit visit = {(uint16_t)(c->day ^ c->minute ^ location), 0};
    FollowupView view = {display, &visit, guest};
    // PlayStory disables further interrupts until the returned scene finishes.
    // Lisson Grove and Sabien's flat have distinct menus on the walking route.
    uint32_t scene = narrativeInterrupt(&c->history, place->id, location, probability, &visit);
    if (scene) location = interrupt(c, location, scene, &view);
    if (location == LONDON_ROOM) hotel(c);
    return location;
}

void chaptersNext(Campaign *c, unsigned short location)
{
    if (!c || c->ending || location >= LONDON_COUNT) return;
    Visit visit = {(uint16_t)(c->day ^ c->minute ^ location), 0};
    FollowupView view = {display, &visit, guest};
    if (c->phase == CAMPAIGN_LAST_JOB && location == STARFORD)
    {
        travelScene(SOUTH);
        followupTower(c, &view);
        travelScene(STARFORD);
        return;
    }
    // The career menu can resume an interrupted result from the hotel. Job
    // three still takes place at Victoria; select there in normal PC order.
    uint32_t pending = campaignPending(c);
    if (pending) location = narrativeScene(pending)->at;
    // The travel menu stops at Lisson Grove. Its GO exit is Sabien's flat;
    // enter only for a real visit or reunion, and only after the taxi unlock.
    if (c->phase == CAMPAIGN_LONDON && (location == LISSON || location == SABIEN))
    {
        if (!campaignTaxi(c, LISSON)) return;
        if (narrativeEligible(&c->history, 32243712UL, SABIEN) ||
            narrativeEligible(&c->history, 38273024UL, SABIEN)) location = SABIEN;
    }
    // Resolve only actual interrupts at this stop and their direct returns.
    // The caller decides which optional London locations to visit next.
    while (!c->ending && c->phase <= CAMPAIGN_FLIGHT)
    {
        if (c->phase == CAMPAIGN_FLIGHT) location = flightStop(c);
        const NarrativeScene *place = narrativeLocation(location);
        if (!place) return;
        uint32_t scene = narrativeInterrupt(&c->history, place->id, location, probability, &visit);
        if (!scene)
        {
            if (location == LONDON_ROOM) hotel(c);
            return;
        }
        unsigned next = interrupt(c, location, scene, &view);
        if (next == LONDON_NONE) return;
        if (next == location && narrativeScene(scene)->limit == 65535) return;
        location = next;
    }
    if (!c->ending && c->phase == CAMPAIGN_SOUTH) south(c, &view);
}

void chaptersEnding(Campaign *c)
{
    if (!c || (c->ending != CAMPAIGN_PRISON && c->ending != CAMPAIGN_DEADLOCK)) return;
    int starford = c->phase == CAMPAIGN_LAST_JOB;
    travelScene(starford ? STARFORD : LONDON_POLICE_OFFICE);
    const FollowupView view = {display, 0, 0};
    followupEnding(c, starford, &view);
}
