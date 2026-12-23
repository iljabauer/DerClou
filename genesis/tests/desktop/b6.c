// German Profi SDL transaction reference. Keep scene handlers, all price and
// money code, the timer loop, database, German menus and clock in the desktop.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "scenes/scenes.h"
#include "market.h"
#include "random_game.h"
#undef NDEBUG
#include <assert.h>

static uint32_t business(void);
#define Menu(...) 0
#define PlayStory() business()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// One Business command per scene. Digits = zero-based menu entries, @ = item
// by object ID, x = right click, ! = last entry, +/- = accept/dismiss sheet.
// Timed work runs for at most `ticks` INP_TIME events before clicking stop.
enum { TOOLS = 6, GARAGE = 50, PARKING = 51, PARKER = 52, MALOYA = 53, POOLY = 54 };
enum { OWN = 1, SECOND = 2, EMPTY = 4, EACH = 8, HIGH = 16, SPECIAL = 32,
       FRIEND = 64, RESALE = 128, SIMULTANEOUS = 256 };
typedef struct {
    const char *name;
    unsigned loc, id, funds;
    const char *keys;
    unsigned flags, ticks;
} Visit;
static const Visit tests[] = {
    {"garage-no-car", GARAGE, 15, 500, ""},
    {"garage-cancel-car", GARAGE, 15, 500, "!", OWN | SECOND},
    {"garage-choose", GARAGE, 15, 500, "@5", OWN | SECOND},
    {"overhaul-decline", GARAGE, 15, 500, "015", OWN},
    {"overhaul-start-poor", GARAGE, 15, 5, "005", OWN},
    {"overhaul-stop-now", GARAGE, 15, 500, "005", OWN},
    {"overhaul-click-timeout", GARAGE, 15, 500, "005", OWN | SIMULTANEOUS},
    {"overhaul-stop-two", GARAGE, 15, 500, "005", OWN, 2},
    {"overhaul-exhaust", GARAGE, 15, 18, "005", OWN, 255},
    {"overhaul-complete", GARAGE, 15, 2000, "005", OWN, 255},
    {"body-complete", GARAGE, 15, 500, "15", OWN, 255},
    {"tyres-complete", GARAGE, 15, 500, "25", OWN, 255},
    {"motor-complete", GARAGE, 15, 600, "35", OWN, 255},
    {"perfect-click", GARAGE, 9, 500, "35", OWN},
    {"perfect-timeout", GARAGE, 9, 500, "35", OWN, 1},
    {"perfect-total", GARAGE, 9, 500, "005", OWN, 1},
    {"jaguar-start", GARAGE, 10, 500, "35", OWN, 1},
    {"triumph-start", GARAGE, 4, 500, "15", OWN, 1},
    {"opel-start", GARAGE, 6, 500, "25", OWN, 1},
    {"ford-minimum", GARAGE, 23, 50, "005", OWN, 2},
    {"paint-decline", GARAGE, 15, 500, "415", OWN},
    {"paint-poor", GARAGE, 15, 7, "405", OWN},
    {"paint-cancel", GARAGE, 15, 500, "40x5", OWN},
    {"paint-last", GARAGE, 15, 500, "40!5", OWN},
    {"paint-same", GARAGE, 15, 8, "4075", OWN},
    {"paint-change", GARAGE, 15, 8, "4065", OWN},
    {"paint-jaguar", GARAGE, 10, 500, "45", OWN},
    {"paint-cadillac", GARAGE, 5, 500, "4005", OWN},
    {"paint-all", GARAGE, 15, 500, "4004014024034044054064074084095", OWN},
    {"repair-paint", GARAGE, 15, 500, "1234085", OWN, 3},
    {"repair-paint-sell-rebuy", GARAGE, 15, 500, "1234085100@+11", OWN | RESALE, 3},
    {"parking-leave", PARKING, 14, 500, "2"},
    {"parking-no-stock", PARKING, 14, 500, "0", EMPTY},
    {"parking-list-exit", PARKING, 14, 500, "0!"},
    {"parking-sheet-back", PARKING, 14, 500, "0@-2"},
    {"parking-decline", PARKING, 14, 500, "0@+2"},
    {"parking-browse", PARKING, 14, 500, "0@+0@+2"},
    {"parking-poor", PARKING, 14, 259, "0@+11"},
    {"parking-exact", PARKING, 14, 260, "0@+11"},
    {"parking-buy-more", PARKING, 14, 500, "0@+10!"},
    {"parking-no-car", PARKING, 15, 500, "1"},
    {"parking-sell-cancel", PARKING, 15, 500, "1!", OWN | SECOND},
    {"parking-sell-decline", PARKING, 15, 500, "112", OWN},
    {"parking-sell", PARKING, 15, 500, "102", OWN},
    {"parking-sell-friend", PARKING, 15, 500, "102", OWN | FRIEND},
    {"parking-sell-rebuy", PARKING, 15, 500, "100@+11", OWN},
    {"tools-exit", TOOLS, 9518, 20, "4"},
    {"tools-none", TOOLS, 9518, 20, "14"},
    {"tools-poor", TOOLS, 9518, 19, "0@!4"},
    {"tools-exact-duplicate", TOOLS, 9518, 20, "0@@!4"},
    {"tools-preview", TOOLS, 9518, 20, "2@+!3@!4"},
    {"tools-sell-refuse", TOOLS, 9518, 20, "1@1!4", OWN},
    {"tools-sell-accept", TOOLS, 9518, 20, "1@04", OWN},
    {"tools-renegotiate", TOOLS, 9516, 20, "1@1@04", OWN},
    {"tools-sell-minimum", TOOLS, 9528, 0, "1@04", OWN},
    {"tools-buy-sell", TOOLS, 9518, 20, "0@!1@04"},
    {"dealer-ask", MALOYA, 0, 0, "02"},
    {"dealer-empty", PARKER, 0, 0, "12"},
    {"dealer-empty-twice", POOLY, 0, 0, "0112"},
    {"dealer-cash-decline", MALOYA, 9602, 0, "112"},
    {"dealer-cash-refuse", PARKER, 9602, 0, "12"},
    {"dealer-cash-accept", MALOYA, 9602, 0, "102"},
    {"dealer-requote", MALOYA, 9602, 0, "11102"},
    {"dealer-generic-special", POOLY, 9604, 0, "10002", SPECIAL},
    {"maloya-low", MALOYA, 0, 0, "10000000002", EACH},
    {"maloya-high", MALOYA, 0, 0, "10000000002", EACH | HIGH},
    {"pooly-low", POOLY, 0, 0, "1000000002", EACH},
    {"pooly-high", POOLY, 0, 0, "1000000002", EACH | HIGH},
    {"parker-low", PARKER, 0, 0, "100000002", EACH},
    {"parker-high", PARKER, 0, 0, "100000002", EACH | HIGH},
};
static const Visit *visit;
static const char *keys, *speaking;
static unsigned menus, clicks, steps, spent, delay, moves, calls, elapsed, draws;
static unsigned totalCalls, totalSteps, totalDraws, totalQuotes, totalDealer;
static int delta, button;
static uint32_t seed;
static const MarketDealer *fence;
static MarketContacts contacts;
static MarketWallet wallet;

static char take(void)
{
    assert(*keys);
    return *keys++;
}

static int32_t dialogInput(int32_t mask)
{
    assert(mask & button);
    if (delta > 0) { --delta; return INP_DOWN; }
    if (delta < 0) { ++delta; return INP_UP; }
    return button;
}

static int32_t sheetInput(int32_t mask)
{
    char ch = take();
    assert((ch == '+' || ch == '-') && (mask & INP_RBUTTONP));
    printf("B6\tsheet\t%c\n", ch);
    return ch == '+' ? INP_LBUTTONP : INP_RBUTTONP;
}

#define inpWaitFor dialogInput
#include "present/interac.c"
#undef inpWaitFor

static ubyte selectLine(LIST *list, ubyte active, void (*fn)(ubyte), uint32_t wait)
{
    assert(!fn && !wait && !LIST_EMPTY(list));
    unsigned n = GetNrOfNodes(list), choice = 0;
    if (*NODE_NAME(LIST_HEAD(list)) == '*') {
        char ch = take();
        if (ch == '@') {
            for (; choice + 1 < n && OL_NR(GetNthNode(list, choice)) != visit->id; ++choice) {}
            assert(choice + 1 < n);
        } else if (ch == 'x') choice = GET_OUT;
        else if (ch == '!') choice = n - 1;
        else { assert(ch >= '0' && ch <= '9'); choice = ch - '0'; }
        assert(choice == GET_OUT || choice < n);
    }
    printf("B6\t%s\t%s\t%u\t%u", speaking ? "say" : "bubble",
           speaking ? speaking : "-", ActivPersonPictID, choice);
    for (NODE *p = LIST_HEAD(list); NODE_SUCC(p); p = NODE_SUCC(p))
        printf("\t%s", NODE_NAME(p));
    puts("");
    delta = choice == GET_OUT ? 0 : (int)choice - active;
    button = choice == GET_OUT ? INP_RBUTTONP : INP_LBUTTONP;
    ubyte result = Bubble(list, active, fn, wait);
    assert(!delta && result == choice);
    return result;
}

#define Bubble selectLine
#include "dialog/dialog.c"
#undef Bubble

static ubyte say(uint32_t text, ubyte active, uword portrait, char *key)
{
    assert(text == BUSINESS_TXT && !speaking);
    speaking = key;
    ubyte result = Say(text, active, portrait, key);
    speaking = NULL;
    return result;
}

// Every AddVTime must advance the real clock before drawing two residents.
static uint32_t resident(uint32_t lo, uint32_t hi)
{
    assert(lo == 9802 && hi == 9859);
    assert(GetDay == 712878 + (720 + elapsed) / 1440 && GetMinute == (720 + elapsed) % 1440);
    return moves++ % 2 ? hi - 1 : lo;
}
#define CalcRandomNr resident
#include "gameplay/gp_app.c"
#undef CalcRandomNr

static void advance(uint32_t minutes)
{
    elapsed += minutes;
    AddVTime(minutes);
    ++calls;
    assert(moves == 2 * calls);
    // Print the first three-minute call per repair. The result also counts
    // every poll, including the stop tick and unsuccessful payments.
    if (minutes != 3 || !clicks)
        printf("B6\tclock\t%u\t%u\t%u\t%u\n", minutes, GetDay, GetMinute, tcGetPlayerMoney);
    if (minutes == 137)
        printf("B6\tpaint\t%u\n", ((Car)dbGetObject(visit->id))->ColorIndex);
}

static void checkDealer(void)
{
    Player p = dbGetObject(Player_Player_1);
    assert(wallet.money == p->Money && wallet.stolen == p->StolenMoney && wallet.myStolen == p->MyStolenMoney);
    for (unsigned i = 0; i < 3; ++i) {
        unsigned id = marketDealers[i].person;
        assert(marketContact(&contacts, id)->known == ((Person)dbGetObject(id))->Known);
    }
}

// Numeric offer draws are separate from resident movement. Dealer cases with
// all ten categories hit opposite endpoints of every half-open interval.
static uint32_t tradeDraw(uint32_t lo, uint32_t hi)
{
    assert(hi > lo);
    unsigned value = lo;
    if (visit && (visit->flags & EACH)) {
        assert(fence && draws < 10 && !lo && hi == fence->base[draws] / 4u + 1);
        value = visit->flags & HIGH ? hi - 1 : lo;
        // Check the previous sale before this draw. £255 per generic item
        // makes each gross amount equal to the exact rate, even after clamping.
        checkDealer();
        MarketQuote quote = marketQuote(&contacts, visit->loc, draws, value);
        uint32_t item = 255;
        int sold = marketSellLoot(&contacts, &wallet, quote, 9600 + draws, &item, 37);
        assert(sold == !!quote.rate && (sold ? !item : item == 255));
        ++totalDealer;
    } else value += gameDraw(&seed, hi - lo);
    if (visit) {
        printf("B6\tdraw\t%u\t%u\t%u\n", lo, hi, value);
        ++draws;
    }
    return value;
}

#define CalcRandomNr tradeDraw
#define inpWaitFor sheetInput
#include "present/present.c"
#undef inpWaitFor

static int32_t workInput(int32_t mask)
{
    assert(mask == (INP_TIME | INP_LBUTTONP));
    if (delay == 180) return INP_LBUTTONP; // skip paint animation
    assert(delay == 30);
    if (clicks++ < visit->ticks) return INP_TIME;
    return INP_LBUTTONP | (visit->flags & SIMULTANEOUS ? INP_TIME : 0);
}

static void waitTicks(int32_t amount)
{
    if (amount == 30) clicks = spent = 0;
    if (amount >= 30) printf("B6\twait\t%d\t%d\n", amount, INP_TICKS_TO_MS(amount));
    delay = amount;
    inpSetWaitTicks(amount);
}

static void drawWork(LIST *data, ubyte first, struct RastPort *rp, ubyte count)
{
    assert(count == 4 || count == 5);
    struct presentationInfo *s = (void *)GetNthNode(data, count - 2);
    struct presentationInfo *m = (void *)GetNthNode(data, count - 1);
    struct presentationInfo *state = (void *)GetNthNode(data, count - 3);
    unsigned shown = atoi(s->extendedText);
    assert(state->extendedNr == ((Car)dbGetObject(visit->id))->State && state->maxNr == 255);
    assert((unsigned)atoi(m->extendedText) == tcGetPlayerMoney);
    if (!clicks) assert(!shown);
    if (clicks < 2)
        printf("B6\twork\t%u\t%u\t%u\t%u\n", clicks, shown, tcGetPlayerMoney, GetMinute);
    assert(shown >= spent);
    spent = shown;
    ++steps;
    DrawPresent(data, first, rp, count);
}

// Control only the outer scene command and departure, so the trace ends
// before any unrelated journey. DoneGarage also calls GO on no car/cancel.
static ubyte command(void)
{
    assert(menus < 2 && (SceneArgs.Moeglichkeiten & BUSINESS_TALK));
    return menus++ ? 0 : 2;
}

static uint32_t leave(uint32_t action)
{
    assert(action == GO);
    printf("B6\tleave\t%u\n", menus);
    return SCENE_THE_END;
}

#define Say say
#define Bubble selectLine
#define AddVTime advance
#define inpWaitFor workInput
#define inpSetWaitTicks waitTicks
#define DrawPresent drawWork
#include "scenes/cars.c"
#undef DrawPresent
#undef inpSetWaitTicks
#undef inpWaitFor
#include "scenes/tools.c"
#include "scenes/dealer.c"
#include "data/dataappl.c"
#define Menu(...) command()
#define StdHandle leave
#define gfxChangeColors(...) ((void)0)
#include "scenes/done.c"
#undef gfxChangeColors
#undef StdHandle
#undef Menu
#undef AddVTime
#undef Bubble
#undef Say
#undef CalcRandomNr

static void carRow(const char *label, unsigned id)
{
    Car car = dbGetObject(id);
    Person marc = dbGetObject(Person_Marc_Smith);
    const MarketCar *rom = marketCar(id);
    assert(rom && rom->value == car->Value && rom->year == car->YearOfConstruction);
    assert(marketCarPrice(id, car->State) == tcGetCarPrice(car));
    assert(marketCarOffer(id, car->State, marc->Known) == tcGetCarTraderOffer(car));
    printf("B6\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
           label, id, car->Value, car->State, car->MotorState, car->BodyWorkState, car->TyreState,
           car->ColorIndex, tcGetCarStrike(car), tcGetCarPrice(car), marc->Known, tcGetCarTraderOffer(car),
           tcCostsPerTotalRepair(car), tcCostsPerBodyRepair(car), tcCostsPerTyreRepair(car),
           tcCostsPerEngineRepair(car), tcColorCosts(car));
}

static void catalogue(void)
{
    Person marc = dbGetObject(Person_Marc_Smith);
    unsigned old = marc->Known;
    for (unsigned id = 1; id <= 27; ++id) {
        Car car = dbGetObject(id);
        const MarketCar *rom = marketCar(id);
        assert(rom && car->State == rom->state && car->ColorIndex == rom->color);
        assert(car->MotorState == rom->motor && car->BodyWorkState == rom->body && car->TyreState == rom->tyres);
        carRow("model", id);
        for (unsigned state = 0; state < 256; ++state) {
            car->State = state;
            assert(tcGetCarPrice(car) == marketCarPrice(id, state));
            for (unsigned known = 0; known < 256; ++known) {
                marc->Known = known;
                assert(tcGetCarTraderOffer(car) == marketCarOffer(id, state, known));
                ++totalQuotes;
            }
        }
        car->State = rom->state;
        marc->Known = old;
    }
    for (unsigned id = 9502; id <= 9528; ++id) {
        if (id == Tool_Fusz) continue;
        Tool tool = dbGetObject(id);
        assert(marketTool(id)->value == tool->Value);
        seed = 42;
#define CalcRandomNr tradeDraw
        uint32_t value = tcGetToolTraderOffer(tool);
#undef CalcRandomNr
        assert(value == marketToolOffer(id, 42));
        printf("B6\ttool\t%u\t%u\t%u\n", id, tool->Value, value);
    }
}

static void scene(unsigned loc)
{
    menus = 0;
    SetLocation(loc);
    SetCurrentScene(GetLocScene(GetLocation));
    SceneArgs.Moeglichkeiten = GetCurrentScene()->Moeglichkeiten;
    SceneArgs.ReturnValue = 0;
    GetCurrentScene()->Done();
}

static void run(void)
{
    const unsigned matt = Person_Matt_Stuvysunt, id = visit->id, flags = visit->flags;
    const unsigned seller = visit->loc == TOOLS ? Person_Mary_Bolton : Person_Marc_Smith;
    Player player = dbGetObject(Player_Player_1);
    Person marc = dbGetObject(Person_Marc_Smith);
    keys = visit->keys;
    seed = 42;
    steps = moves = calls = elapsed = draws = 0;
    SetDay(712878);
    SetMinute(720);
    tcSetPlayerMoney(visit->funds);
    player->MattsPart = 37;
    player->StolenMoney = player->MyStolenMoney = 0;
    if (flags & OWN) {
        hasSet(matt, id);
        if (seller == Person_Marc_Smith) hasUnSet(seller, id);
    }
    if (flags & FRIEND) marc->Known = 255;
    if (flags & SECOND) hasSet(matt, 10);
    if (flags & EMPTY)
        for (unsigned i = 1; i <= 27; ++i) hasUnSet(seller, i);
    fence = marketDealer(visit->loc);
    if (fence) {
        assert(((Location)dbGetObject(Location_Parker))->LocationNr == PARKER);
        assert(((Location)dbGetObject(Location_Maloya))->LocationNr == MALOYA);
        assert(((Location)dbGetObject(Location_Pooly))->LocationNr == POOLY);
        if (id) hasSetP(matt, id, 255);
        if (flags & SPECIAL) {
            hasSetP(matt, Loot_Zigarren, 1234);
            hasSetP(matt, Loot_eine_Statue, 255);
        }
        if (flags & EACH) {
            marketInitContacts(&contacts);
            wallet = (MarketWallet){0};
            for (unsigned i = 9600; i < 9610; ++i) hasSetP(matt, i, 255);
        }
    }
    printf("B6\tcase\t%s\t%u\t%u\t%u\t%s\t%u\t%u\n", visit->name, visit->loc, id,
           visit->funds, keys, flags, visit->ticks);
    fflush(stdout);
    scene(visit->loc);
    if (flags & RESALE) {
        carRow("serviced", id);
        scene(PARKING);
    }
    assert(!*keys && moves == 2 * calls);
    assert(GetDay == 712878 + (720 + elapsed) / 1440 && GetMinute == (720 + elapsed) % 1440);
    if (fence) {
        assert(knows(matt, fence->person));
        if (flags & EACH) {
            assert(draws == 10);
            checkDealer();
        }
        printf("B6\tdealer\t%u\t%u\t%u", fence->person, player->StolenMoney, player->MyStolenMoney);
        for (unsigned i = 0; i < 3; ++i)
            printf("\t%u", ((Person)dbGetObject(marketDealers[i].person))->Known);
        for (unsigned i = 9600; i <= 9610; ++i)
            if (has(matt, i)) printf("\t%u:%u", i, hasGet(matt, i));
        puts("");
    } else {
        printf("B6\townership\t%u\t%u\t%u\t%u\n", id, !!has(matt, id), !!has(seller, id), !!knows(matt, seller));
        if (visit->loc != TOOLS) carRow("car", id);
    }
    printf("B6\tresult\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n", tcGetPlayerMoney,
           GetDay, GetMinute, elapsed, steps, moves, draws);
    totalSteps += steps;
    totalCalls += calls;
    totalDraws += draws;
}

static uint32_t business(void)
{
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    catalogue();
    for (unsigned i = 0; i < sizeof tests / sizeof *tests; ++i) {
        if (i) { CloseData(); InitData(); }
        visit = &tests[i];
        run();
    }
    printf("B6\tdone\t%zu cases, %u repair polls, %u clock calls, %u trade draws, "
           "%u host car offers and %u dealer outcomes matched\n", sizeof tests / sizeof *tests,
           totalSteps, totalCalls, totalDraws, totalQuotes, totalDealer);
    return SCENE_THE_END;
}
