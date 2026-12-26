#include "chapters.h"
#include "cues.h"
#include "followup.h"
#include "information.h"
#include "observation_ui.h"
#include "panel.h"
#include "random_game.h"
#include "residents.h"
#include "streets.h"
#include "travel.h"

enum { LISSON = 61, SABIEN = 62, SOUTH = 63, STARFORD = 66 };

// Apply only the effects of completed scenes. The travel panels have
// already collected each answer and charged the actual elapsed time.
typedef struct {
    Campaign *campaign;
    const Opening *route;
} Arrival;

static int opening(void *context, const NarrativeEvent *e)
{
    Arrival *a = context;
    if (e->kind == NARRATIVE_CHOICE)
    {
        const Opening *o = a->route;
        if (e->text == narrativeText("HOTEL_MATT_1")) return (int)o->hotel - 1;
        if (e->text == narrativeText("HOTEL_MATT_2")) return (int)o->name - 1;
        if (e->text == narrativeText("POLI_MATT_1")) return (int)o->gludo - 1;
        if (e->text == narrativeText("DANNER_2")) return (int)o->danner - 1;
        return e->text == narrativeText("BRIGGS_MATT_3") ? 0 : -1;
    }
    campaignOpening(a->campaign, e);
    return 0;
}

static int arrivalToPub(Campaign *c, const GameState *game)
{
    const Opening *o = game->opening;
    if (!o || !o->receptions) return 0;
    unsigned trip = game->trip;
    Arrival a = {c, o};
    campaignInit(c);
    if (o->rng) c->rng = o->rng;
    c->choices.hotel = o->hotel;
    c->choices.name = o->name;
    c->choices.gludo = o->gludo;
    c->choices.danner = o->danner;
    if (!narrativePlay(NARRATIVE_ARRIVAL, 0, opening, &a)) return 0;
    if (o->hotel && !narrativePlay(NARRATIVE_HOTEL, 0, opening, &a)) return 0;
    if ((trip & GAME_FREE_RIDE) && !narrativePlay(NARRATIVE_FREE_RIDE, 0, opening, &a)) return 0;
    if ((trip & GAME_BADGE) && !narrativePlay(NARRATIVE_GLUDO, 0, opening, &a)) return 0;
    if (trip & GAME_DANNER)
    {
        NarrativeFacts facts = {.money = trip & GAME_GIFT ? 3 : 13};
        if (!narrativePlay(NARRATIVE_DANNER, &facts, opening, &a)) return 0;
    }
    if (trip & GAME_PAID_ROOM)
    {
        NarrativeFacts facts = {.money = c->wallet.money, .room = c->room};
        if (!narrativePlay(NARRATIVE_HOTEL, &facts, opening, &a)) return 0;
    }
    if (c->room != 2 || c->wallet.money != gameTripMoney(trip) ||
        !narrativePlay(NARRATIVE_MAMI, 0, opening, &a)) return 0;
    c->history.count[narrativeScene(NARRATIVE_HOTEL) - narrativeScenes] = o->receptions;
    for (unsigned i = 0; i < LONDON_COUNT; ++i)
    {
        if (!o->visits[i]) continue;
        const NarrativeScene *place = narrativeScene(londonSceneId(i));
        if (!place || place->location != (int)i) return 0;
        c->history.count[place - narrativeScenes] = o->visits[i];
    }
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
    if (e->kind == NARRATIVE_PICTURE && e->value == 170)
    {
        streetIllustration(170);
        r->visible = 1;
    }
    if (!r->visible) return 0;
    if (e->kind == NARRATIVE_VISIT) streetBackdrop(e->value);
    int answer = narrativePanel(0, e);
    if (e->kind == NARRATIVE_CHOICE) r->evil = answer;
    return answer;
}

int chaptersDecline(Campaign *c, const GameState *game)
{
    if (!c || !game || game->events != (GAME_ARRIVED | GAME_MET_BRIGGS | GAME_ADVENTURE) ||
        !gameValid(game)) return 0;
    Refusal r = {0};
    if (!narrativePlay(NARRATIVE_BRIGGS, 0, refusal, &r) || !arrivalToPub(c, game)) return 0;
    c->day = game->day;
    c->minute = game->minute;
    c->wallet.money = game->money;
    r.commit = c;
    uint32_t next = narrativePlay(NARRATIVE_BRIGGS, 0, refusal, &r);
    c->choices.briggs = 2;
    c->choices.monastery = r.evil + 1;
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

static int sale(Campaign *c, const GameState *game)
{
    const Opening *o = game->opening;
    uint32_t *cash = &c->loot[GAME_CASH - MARKET_LOOT];
    MarketQuote quote = {o->dealer, marketLoot(GAME_CASH)->type, o->rate};
    if (!marketSellLoot(&c->contacts, &c->wallet, quote, GAME_CASH, cash, game->share)) return 0;
    const MarketDealer *dealer = marketDealer(quote.location);
    campaignKnow(c, dealer->person);
    c->choices.kioskDealer = 1 + (dealer - marketDealers);
    return 1;
}

int chaptersResume(Campaign *c, const GameState *game)
{
    if (!c || !game || !(game->events & GAME_CLEARED) || !gameValid(game)) return 0;
    static PoliceReport report;
    uint8_t share = game->share;
    if (policeKioskResult(&report, game, &share) != POLICE_ESCAPED || report.caught) return 0;

    const Opening *o = game->opening;
    if (o && o->live)
    {
        if (o->live != c) return 0;
        c->rng = o->rng;
        for (unsigned i = 0; i < LONDON_COUNT; ++i)
            for (unsigned n = 0; n < o->visits[i]; ++n)
                narrativeRecord(&c->history, londonSceneId(i));
    }
    else
    {
        if (!arrivalToPub(c, game)) return 0;
        Arrival a = {c, o};
        static const uint32_t story[] = {NARRATIVE_BRIGGS, 31457280UL, 46399488UL};
        for (unsigned i = 0; i < sizeof(story) / sizeof(*story); ++i)
            if (!narrativePlay(story[i], 0, opening, &a)) return 0;
        c->choices.briggs = 1;
        // Standalone legacy imports only. In London the live inventory,
        // accepted offers and agency selection already belong to c.
        c->shop.owned = (MarketInventory){game->tools, game->cars};
        c->shop.stock = (MarketInventory){o->stockTools, o->stockCars};
        c->wallet.money = o->balance;
        if (o->visits[LONDON_TOOLS]) campaignKnow(c, MARKET_MARY);
        for (unsigned i = 0; i < sizeof(o->hired) / sizeof(*o->hired); ++i)
        {
            if (!o->hired[i]) continue;
            campaignKnow(c, o->hired[i]);
            MarketContact *hire = marketContact(&c->contacts, o->hired[i]);
            if (!hire || (!(hire->flags & MARKET_JOIN) && !marketRecruit(&c->contacts, o->hired[i], 1))) return 0;
        }
        if (!(marketContact(&c->contacts, game->driver)->flags & MARKET_JOIN)) return 0;
        marketContact(&c->contacts, game->driver)->flags |= MARKET_CREW;
    }
    for (unsigned i = 0; i < game->replay.count; ++i) learned(c, game->people[i]);
    uint16_t cash = game->replay.cash;
    if (cash) campaignRetain(c, GAME_CASH, cash);
    if (game->cigars) campaignRetain(c, GAME_CIGARS, game->cigars);
    uint8_t states[MARKET_CARS];
    for (unsigned i = 0; i < MARKET_CARS; ++i) states[i] = c->cars[i].state;
    if (campaignFinish(c, GAME_KIOSK, game->car, game->driver, &report, states) != LONDON_ROOM ||
        campaignScene(c, NARRATIVE_FIRST_JOB, LONDON_ROOM, 0) != LONDON_ROOM ||
        campaignScene(c, 25427968UL, LONDON_ROOM, 0) != LONDON_ROOM) return 0;
    narrativeRecord(&c->history, londonSceneId(LONDON_ROOM));
    if (!o->sailor || campaignScene(c, 25165824UL, LONDON_HOLLAND, o->sailor - 1) != LONDON_HOLLAND) return 0;
    c->share = game->share;
    if ((game->events & GAME_SETTLED) && !sale(c, game)) return 0;
    if (c->wallet.money != game->money) return 0;
    c->day = game->day;
    c->minute = game->minute;
    return c->loot[GAME_CASH - MARKET_LOOT] == game->loot &&
           c->loot[GAME_CIGARS - MARKET_LOOT] == game->cigars;
}

typedef struct {
    uint32_t rng;
    int choice;
    uint8_t committed, brief, skip;
    uint8_t guests[MARKET_PEOPLE - 1], count;
} Visit;

static uint16_t draw(void *context, uint16_t limit)
{
    return gameDraw(context, limit);
}

static uint8_t probability(void *context) { return gameDraw(context, 255); }
static uint8_t guest(void *context) { return gameDraw(&((Visit *)context)->rng, 10); }

static void towerJourney(Campaign *c, uint8_t from, uint8_t to)
{
    // PlayStory records the scene and charges its duration on exit (7/5
    // minutes). GetStoryScene still rolls at each destination; by this
    // point the Southampton arrival interrupt is no longer eligible.
    narrativeRecord(&c->history, londonSceneId(from));
    campaignAdvance(c, londonLocation(from)->minutes);
    narrativeInterrupt(&c->history, londonSceneId(to), to, probability, &c->rng);
}

void chaptersObserveTower(Campaign *c)
{
    if (!c || c->ending || !c->southStarted || c->phase != CAMPAIGN_TOWER_JOB) return;
    const CampaignBuilding *tower = campaignBuilding(c, CAMPAIGN_TOWER);
    if (!tower->has || tower->completed) return;
    // tcDoneSouthhampton rolls actionTime even for Gehen, but does not
    // charge it. The two travel rolls occur on opposite sides of Done.
    gameDraw(&c->rng, 120);
    campaignAdvance(c, 560 + gameDraw(&c->rng, 270));
    towerJourney(c, SOUTH, 47);
    observationVisit(c, CAMPAIGN_TOWER);
    towerJourney(c, 47, SOUTH);
    campaignEnterSouth(c, draw, &c->rng);
}

// Presentation pass only. campaignScene subsequently applies the effects
// once, using the choice we actually showed. VISIT is a temporary backdrop.
static int display(void *context, const NarrativeEvent *e)
{
    Visit *visit = context;
    if (e->kind == NARRATIVE_SAY && e->value >= MARKET_MATT && e->value < MARKET_MATT + MARKET_PEOPLE)
    {
        if (visit->count < sizeof visit->guests) visit->guests[visit->count++] = e->value - MARKET_MATT;
    }
    if (e->kind == NARRATIVE_VISIT) streetBackdrop(e->value);
    if (e->kind == NARRATIVE_PICTURE)
    {
        if (e->amount) streetTimed(e->value, e->amount);
        else cuePicture(e->value);
    }
    int answer = narrativeStory(e, &visit->skip, visit->brief);
    if (e->kind == NARRATIVE_CHOICE && answer >= 0)
    {
        visit->choice = answer;
        visit->committed = 1;
    }
    // At the first page of a reply B can dismiss the text, but cannot
    // undo the confirmed answer or an already committed job transition.
    if (e->kind == NARRATIVE_SAY && answer < 0 && visit->committed) return 0;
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
    return visit->choice;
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
        informationPresent(c, 509107UL);
    }
}

int chaptersSouthAction(Campaign *c)
{
    static const NarrativeText menu = {"SouthhamptonMenu", "SOUTHAMPTON",
        "Spazieren gehen\0Schlafen\0Fischen\0Nachdenken (Information)", 0, 4};
    int action = narrativePanel(0, &(NarrativeEvent){NARRATIVE_CHOICE, &menu, 0, 0});
    if (action < 0) return -1;
    // Both SDL menus roll even for the free Information action.
    unsigned minutes = 180 + gameDraw(&c->rng, 120);
    if (action == 3) { information(c); return 0; }
    return campaignSouth(c, minutes);
}

static void south(Campaign *c, const FollowupView *view)
{
    travelScene(SOUTH);
    if (!c->southStarted)
    {
        // PlayStory scans the ordinary SouthHampton scene after either
        // arrival interrupt. Neither route can trigger it a second time.
        narrativeInterrupt(&c->history, londonSceneId(SOUTH), SOUTH, probability, &c->rng);
        campaignEnterSouth(c, draw, &c->rng);
    }
    while (c->phase == CAMPAIGN_SOUTH)
    {
        int bits = chaptersSouthAction(c);
        if (bits < 0) return;
        ((Visit *)view->context)->skip = 0;
        followupSouth(c, bits, view);
    }
}

static unsigned short interrupt(Campaign *c, unsigned short location, const FollowupView *view,
                                uint32_t *scene)
{
    const NarrativeScene *place = narrativeLocation(location);
    if (!place) return LONDON_NONE;
    // Stage the selection until the player accepts the scene. B must
    // leave a pending interrupt replayable with the same probability.
    Visit *visit = view->context;
    *scene = narrativeInterrupt(&c->history, place->id, location, probability, &visit->rng);
    if (!*scene)
    {
        c->rng = visit->rng;
        return location;
    }
    travelScene(location);
    visit->brief = *scene == NARRATIVE_FIRST_JOB || *scene == NARRATIVE_CALL || *scene == NARRATIVE_SAILOR;
    int answer;
    do
    {
        // Back at Gludo's question replays his approach. The trip from
        // the hotel is already paid; don't dispatch or draw a second time.
        visit->skip = 0;
        answer = play(c, *scene, view);
    } while (answer < 0 && *scene == NARRATIVE_SAILOR);
    if (answer < 0) return LONDON_NONE;
    // Birthday guests move in the same order as their greetings. Publish
    // the attendance draws and moves together only after the final page.
    c->rng = visit->rng;
    if (*scene == 38797312UL)
        for (unsigned i = 0; i < visit->count; ++i)
            residentsPlace(c, MARKET_MATT + visit->guests[i], LONDON_WALRUS);
    unsigned next = campaignScene(c, *scene, location, answer);
    // The disguise grants 175 knowledge before Present, without adding
    // the Tower to Matt's list. The story returns directly to Watling.
    if (*scene == 36962304UL && next == LONDON_WATLING) informationPresent(c, CAMPAIGN_TOWER);
    return next;
}

unsigned short chaptersArrive(Campaign *c, unsigned short location)
{
    if (!c || c->phase > CAMPAIGN_FLIGHT || campaignPending(c)) return LONDON_NONE;
    // PlayStory re-enables interrupts after the story scene's Done.
    // Resolve its successor too (e.g. the Walrus raid sends Matt to Dart).
    return chaptersNext(c, location);
}

unsigned short chaptersNext(Campaign *c, unsigned short location)
{
    if (!c || c->ending || location >= LONDON_COUNT) return LONDON_NONE;
    // Scene successors run in the loop below, never recursively. Reuse
    // the attendance list so it doesn't sit under every speech callback.
    static Visit visit;
    static const FollowupView view = {display, &visit, guest};
    visit = (Visit){.committed = 1};
    if (c->phase == CAMPAIGN_LAST_JOB && location == STARFORD)
    {
        streetBackdrop(SOUTH);
        followupTower(c, &view);
        travelScene(STARFORD);
        return STARFORD;
    }
    // The career menu can resume an interrupted result from the hotel. Job
    // three still takes place at Victoria; select there in normal PC order.
    uint32_t pending = campaignPending(c);
    if (pending) location = narrativeScene(pending)->at;
    if (c->phase <= CAMPAIGN_FLIGHT && (location == LISSON || location == SABIEN) &&
        !campaignTaxi(c, LISSON)) return LONDON_NONE;
    // Resolve only actual interrupts at this stop and their direct returns.
    // The caller decides which optional London locations to visit next.
    while (!c->ending && c->phase <= CAMPAIGN_FLIGHT)
    {
        // Once the milestone commits there is no pending password to
        // resume. Finish any compulsory continuation at the real stop.
        visit = (Visit){.rng = c->rng,
                        .committed = (pending && !campaignPending(c)) || location == SOUTH ||
                                     (location == LONDON_CARS && narrativeCount(&c->history, 40108032UL))};
        uint32_t scene;
        unsigned next = interrupt(c, location, &view, &scene);
        if (next == LONDON_NONE) return LONDON_NONE;
        if (!scene)
        {
            if (location == LONDON_ROOM) hotel(c);
            return location;
        }
        if (next == location && narrativeScene(scene)->limit == 65535) return next;
        location = next;
    }
    if (!c->ending && c->phase == CAMPAIGN_SOUTH) south(c, &view);
    return LONDON_NONE;
}

void chaptersEnding(Campaign *c)
{
    if (!c || (c->ending != CAMPAIGN_PRISON && c->ending != CAMPAIGN_DEADLOCK)) return;
    // Gludo's reply already includes prison and monastery.
    if (c->ending == CAMPAIGN_PRISON && c->choices.sailor == 1) return;
    int starford = c->phase == CAMPAIGN_LAST_JOB;
    streetBackdrop(starford ? STARFORD : LONDON_POLICE_OFFICE);
    Visit visit = {.committed = 1};
    const FollowupView view = {display, &visit, 0};
    followupEnding(c, starford, &view);
}
