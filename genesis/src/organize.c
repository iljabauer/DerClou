#include "organize.h"
#include "information.h"
#include "investigate.h"
#include "london.h"
#include "market.h"
#include "panel.h"
#include "random_game.h"
#include "travel.h"

typedef struct
{
    MarketShop shop;
    MarketContacts contacts;
    uint32_t money, rng;
    uint16_t driver, car, minutes;
} Preparation;

enum { TOOLS, DRIVER, CAR, INSPECT, PLAN_JOB, OPTIONS };
static const uint16_t driversForHire[] = {9840, MARKET_MALOYA, 9851};
_Static_assert(sizeof(driversForHire) == sizeof(((Opening *)0)->hired), "Opening roster");
enum { SELECT_CAR, BUY, SELL, LIST_ROWS = 5 };
static const char toolHint[] = "Kiosk: Brecheisen oder Axt und Hammer";

static unsigned short input(const char *footer)
{
    unsigned short held = padRead();
    if (footer) panelMenu(MENU_NORMAL, footer);
    for (;;)
    {
        unsigned short buttons = nextFrame();
        unsigned short pressed = buttons & ~held;
        held = buttons;
        if (pressed & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_A | PAD_B | PAD_C | PAD_START)) return pressed;
    }
}

static int move(int index, int count, unsigned short key)
{
    if (count && (key & PAD_UP)) return index ? index - 1 : count - 1;
    if (count && (key & PAD_DOWN)) return index + 1 == count ? 0 : index + 1;
    return index;
}

// Right-align the number through column end, including any currency/percent sign.
static void number(unsigned end, unsigned row, uint32_t value, char unit, unsigned color)
{
    char text[12];
    unsigned i = sizeof(text) - 1;
    text[i] = 0;
    if (unit == '%') text[--i] = unit;
    do
    {
        text[--i] = '0' + value % 10;
        value /= 10;
    } while (value);
    if (unit == '$') text[--i] = unit;
    label(end + 1 - (sizeof(text) - 1 - i), row, text + i, color);
}

static void heading(const char *text, uint32_t money)
{
    panelClear();
    label(1, 0, text, GOLD);
    number(38, 0, money, '$', PAPER);
}

static unsigned option(int row, int selected, const char *name)
{
    unsigned color = selected ? GOLD : PAPER;
    if (selected) label(1, row, ">", GOLD);
    label(3, row, name, color);
    return color;
}

static void drivers(Preparation *job)
{
    // TCMAIN.REL: livesIn London (10,30), has Ability_Autos (4,173),
    // and TCMAIN.DAT TalkBits JOB. Later story arrivals are not yet available.
    const uint16_t *people = driversForHire;
    enum { COUNT = sizeof(driversForHire) / sizeof(*driversForHire) };
    int cursor = 0;
    for (int i = 0; i < COUNT; ++i) if (people[i] == job->driver) cursor = i;
    travelScene(LONDON_PUB);
    for (;;)
    {
        heading("FAHRER / ZWEIERTEAM", job->money);
        label(3, 2, "Name               Fahren   Anteil", PAPER);
        for (int i = 0; i < COUNT; ++i)
        {
            const MarketPerson *person = marketPerson(people[i]);
            unsigned color = option(i + 3, i == cursor, person->name);
            number(27, i + 3, person->ability[0], 0, color);
            number(36, i + 3, marketShare(&job->contacts, people[i], 2), '%', color);
        }
        uint16_t id = people[cursor];
        label(3, 7, "Matts Anteil", PAPER);
        number(36, 7, 100 - marketShare(&job->contacts, id, 2), '%', GOLD);
        label(3, 8, "Aufpassen", PAPER);
        number(36, 8, marketPerson(id)->ability[5], 0, GOLD);
        unsigned key = input("A Anheuern    B Zur" UE "ck");
        if (key & PAD_B) return;
        if (key & (PAD_A | PAD_START))
        {
            MarketContact *contact = marketContact(&job->contacts, id);
            if (!(contact->flags & MARKET_JOIN) && !marketRecruit(&job->contacts, id, 1)) return;
            if (job->driver) marketContact(&job->contacts, job->driver)->flags &= ~MARKET_CREW;
            contact->flags |= MARKET_CREW;
            job->driver = id;
            return;
        }
        cursor = move(cursor, COUNT, key);
    }
}

static int items(const MarketShop *shop, int cars, int mode, uint16_t *ids)
{
    const MarketInventory *inventory = mode == BUY ? &shop->stock : &shop->owned;
    int count = 0;
    int first = cars ? MARKET_CAR : MARKET_TOOL;
    int end = first + (cars ? MARKET_CARS : MARKET_TOOLS);
    for (int id = first; id < end; ++id)
    {
        if (!marketHas(inventory, id)) continue;
        if (!cars && mode == SELL && !marketCanSellTool(id)) continue;
        ids[count++] = id;
    }
    return count;
}

static uint16_t price(uint16_t id, int mode, uint8_t known, uint32_t rng)
{
    const MarketCar *car = marketCar(id);
    if (!car) return mode == SELL ? marketToolOffer(id, rng) : marketTool(id)->value;
    if (mode == SELL) return marketCarOffer(id, car->state, known);
    return marketCarPrice(id, car->state);
}

static void shopMenu(Preparation *job, int cars)
{
    static const char *const titles[] = {"FLUCHTWAGEN", "AUTOKAUF", "AUTOVERKAUF"};
    static const char *const hints[] = {
        "A W" AE "hlen   C Kaufen   B Zur" UE "ck", "A Kaufen   C Verkaufen   B Zur" UE "ck",
        "A Verkaufen   C Auswahl   B Zur" UE "ck"
    };
    uint16_t ids[MARKET_TOOLS > MARKET_CARS ? MARKET_TOOLS : MARKET_CARS];
    int mode = cars ? SELECT_CAR : BUY;
    int cursor = 0;
    uint8_t known = marketContact(&job->contacts, MARKET_MARC)->known;
    const char *message = 0;
    travelScene(cars ? LONDON_PARKING : LONDON_TOOLS);
    int count = items(&job->shop, cars, mode, ids);
    for (int i = 0; i < count; ++i)
        if (ids[i] == (cars ? job->car : GAME_CROWBAR)) cursor = i;
    for (;;)
    {
        if (cursor >= count) cursor = count ? count - 1 : 0;
        int first = cursor / LIST_ROWS * LIST_ROWS;
        const char *title = cars ? titles[mode] : mode == BUY ? "MARY / WERKZEUGE" : "MARY / VERKAUF";
        heading(title, job->money);
        if (!count) label(3, 4, mode == SELECT_CAR ? "Kein Wagen. Mit C zum Kauf." : "Keine Angebote.", PAPER);
        for (int i = first; i < count && i < first + LIST_ROWS; ++i)
        {
            uint16_t id = ids[i];
            int row = i - first + 2;
            unsigned color = option(row, cursor == i, cars ? marketCar(id)->name : marketTool(id)->name);
            if (mode == BUY && marketHas(&job->shop.owned, id)) label(32, row, "gekauft", color);
            else number(38, row, price(id, mode, known, job->rng), '$', color);
        }
        uint16_t id = count ? ids[cursor] : 0;
        const MarketCar *car = marketCar(id);
        if (message) label(1, 7, message, PAPER);
        else if (car)
        {
            label(1, 7, "Sitze:    Zustand:        km/h:", PAPER);
            number(8, 7, car->seats, 0, GOLD);
            number(23, 7, car->state * 100 / 255, '%', GOLD);
            number(35, 7, car->speed, 0, GOLD);
        }
        else if (!cars) label(1, 7, "Axt f" UE "r die T" UE "r, Hammer f" UE "r die Kasse.", PAPER);
        if (!cars) label(1, 8, toolHint, PAPER);
        if (count > LIST_ROWS)
        {
            label(1, 1, "Seite", PAPER);
            number(7, 1, first / LIST_ROWS + 1, 0, GOLD);
        }
        int inspect = id && mode == BUY;
        unsigned key = input(inspect ? "A Kauf  C Verk.  S Info  B Ende" :
                             !cars && mode == SELL ? "A Verkaufen   C Kaufen   B Zur" UE "ck" : hints[mode]);
        message = 0;
        if (key & PAD_B) return;
        if (key & PAD_C)
        {
            mode = mode == SELL ? (cars ? SELECT_CAR : BUY) : mode + 1;
            cursor = 0;
            count = items(&job->shop, cars, mode, ids);
            continue;
        }
        if (inspect && (key & PAD_START))
        {
            informationShop(id, job->rng);
            continue;
        }
        if (!(key & (PAD_A | PAD_START)) || !id)
        {
            cursor = move(cursor, count, key);
            continue;
        }
        if (mode == SELECT_CAR)
        {
            if (car->seats < 2) { message = "Zu wenig Pl" AE "tze."; continue; }
            job->car = id;
            return;
        }
        unsigned cost = !cars ? MARKET_TOOLS_MINUTES : mode == SELL ? MARKET_CAR_SALE_MINUTES :
                        MARKET_CARS_MINUTES + MARKET_CAR_PROMPT_MINUTES;
        if (cost > 65535U - job->minutes) { message = "Keine Zeit mehr."; continue; }
        int result;
        if (mode == BUY) result = marketBuy(&job->shop, &job->money, id, car ? car->state : 0);
        else if (cars) result = marketSellCar(&job->shop, &job->money, id, car->state, known);
        else result = marketSellTool(&job->shop, &job->money, id, &job->rng);
        if (result == MARKET_OK)
        {
            job->minutes += cost;
            if (id == job->car) job->car = 0;
            message = mode == BUY ? "Gekauft." : "Verkauft.";
            count = items(&job->shop, cars, mode, ids);
        }
        else message = result == MARKET_NO_MONEY ? "Nicht genug Geld." : "Ausverkauft.";
    }
}

static int missing(const Preparation *job)
{
    if (!gameKioskTools(job->shop.owned.tools)) return TOOLS;
    if (!job->driver || job->driver == MARKET_MATT || !marketPerson(job->driver)->ability[0]) return DRIVER;
    if (!marketHas(&job->shop.owned, job->car) || marketCar(job->car)->seats < 2) return CAR;
    return PLAN_JOB;
}

static const char *toolStatus(const MarketInventory *owned)
{
    if (marketHas(owned, GAME_CROWBAR)) return "Brecheisen";
    if (marketHas(owned, 9504)) return marketHas(owned, 9503) ? "Axt und Hammer" : "Nur Axt";
    return marketHas(owned, 9503) ? "Nur Hammer" : "offen";
}

static int confirmWithoutTools(const Preparation *job)
{
    heading("KIOSK / ORGANISATION", job->money);
    label(1, 2, "Dir fehlen Werkzeuge.", GOLD);
    label(1, 4, toolHint, PAPER);
    label(1, 6, "Zum Best" AE "tigen Start dr" UE "cken.", PAPER);
    return input("Start Trotzdem planen   B Zur" UE "ck") == PAD_START;
}

static uint32_t openingRng(const GameState *game)
{
    return game->opening && game->opening->rng ? game->opening->rng : CAMPAIGN_INITIAL_RNG;
}

static void resetTrades(Preparation *job, const GameState *game)
{
    // pc_story.json: 11:00 -> 13:32 including one visit to Mary. Charge
    // successful trades separately so extra shopping costs additional time.
    // Measured SDL route plus seven minutes for the driver's job interview.
    job->minutes = 152 + 7 - MARKET_TOOLS_MINUTES;
    const Campaign *c = game->opening ? game->opening->live : 0;
    // The pub-to-room journey, Pooly and the credits have already happened.
    if (c) job->minutes -= 62;
    job->shop.stock = c ? c->shop.stock : marketInitial.stock;
    job->shop.owned = (MarketInventory){game->tools, game->cars};
    job->money = game->money;
    job->rng = openingRng(game);
    job->car = 0;
}

int organize(GameState *game)
{
    if (!(game->events & GAME_ADVENTURE) || !(game->events & GAME_ACCEPTED) ||
        (game->events & GAME_ORGANIZED) || game->exactlyness <= 127) return 0;
    Preparation job;
    job.driver = 0;
    resetTrades(&job, game);
    if (game->opening && game->opening->live) job.contacts = game->opening->live->contacts;
    else marketInitContacts(&job.contacts);
    int cursor = TOOLS;
    int refused = 0;
    travelScene(LONDON_ROOM);
    for (;;)
    {
        int needed = missing(&job);
        heading("KIOSK / ORGANISATION", job.money);
        unsigned color = option(2, cursor == TOOLS, "Werkzeuge");
        label(16, 2, toolStatus(&job.shop.owned), color);
        color = option(3, cursor == DRIVER, "Fahrer");
        label(16, 3, job.driver ? marketPerson(job.driver)->name : "offen", color);
        color = option(4, cursor == CAR, "Fluchtwagen");
        label(16, 4, job.car ? marketCar(job.car)->name : "offen", color);
        option(5, cursor == INSPECT, "Kiosk besichtigen");
        option(6, cursor == PLAN_JOB, "Plan zeichnen");
        if (job.driver)
        {
            label(1, 7, "Matts Anteil", PAPER);
            number(19, 7, marketMattShare(&job.contacts), '%', GOLD);
        }
        int traded = !marketHas(&job.shop.owned, GAME_FIAT) ||
                     (needed == TOOLS && job.money < game->money);
        if (refused) label(1, 8, "Dieser Auftrag braucht Briggs' Fiat.", PAPER);
        else if (needed == TOOLS) label(1, 8, toolHint, PAPER);
        unsigned key = input(traded ? "A W" AE "hlen   C Handel zur" UE "ck   B Titel" :
                                      "A W" AE "hlen   Start Plan   B Titel");
        if (key & PAD_B) return 0;
        if (traded && (key & PAD_C))
        {
            resetTrades(&job, game);
            cursor = TOOLS;
            refused = 0;
            continue;
        }
        if (key & PAD_START) cursor = PLAN_JOB;
        else if (!(key & PAD_A)) { cursor = move(cursor, OPTIONS, key); continue; }
        if (cursor == PLAN_JOB)
        {
            if (needed == TOOLS && job.driver && job.car == GAME_FIAT)
            {
                if (!confirmWithoutTools(&job)) { cursor = TOOLS; continue; }
            }
            else if (needed != PLAN_JOB) { cursor = needed; continue; }
            if (gameOrganize(game, job.money, job.shop.owned.tools, job.shop.owned.cars,
                             job.driver, marketMattShare(&job.contacts), job.minutes))
            {
                Opening *o = game->opening;
                if (o)
                {
                    o->rng = job.rng;
                    o->balance = job.money;
                    o->stockTools = job.shop.stock.tools;
                    o->stockCars = job.shop.stock.cars;
                    for (unsigned i = 0; i < sizeof(driversForHire) / sizeof(*driversForHire); ++i)
                        if (marketContact(&job.contacts, driversForHire[i])->flags & MARKET_JOIN)
                            o->hired[i] = driversForHire[i];
                }
                return 1;
            }
            if (!traded) return 0;
            refused = 1;
            continue;
        }
        if (game->opening && cursor != INSPECT)
            openingVisit(game->opening, cursor == DRIVER ? LONDON_PUB :
                         cursor == CAR ? LONDON_PARKING : LONDON_TOOLS);
        if (cursor == INSPECT) investigate(GAME_KIOSK);
        else if (cursor == DRIVER) drivers(&job);
        else shopMenu(&job, cursor == CAR);
        travelScene(LONDON_ROOM);
        cursor = missing(&job);
    }
}

void settle(GameState *game)
{
    if (!(game->events & GAME_ESCAPED) || (game->events & GAME_SETTLED) || !game->loot || !game->share) return;
    MarketContacts contacts;
    marketInitContacts(&contacts);
    uint32_t cash = game->loot;
    int cursor = 0;
    for (;;)
    {
        const MarketDealer *dealer = &marketDealers[cursor];
        travelScene(dealer->location);
        // Comparing dealers is free here. Commit the selected quote once.
        uint8_t type = marketLoot(GAME_CASH)->type;
        uint32_t rng = openingRng(game);
        MarketQuote quote = marketQuote(&contacts, dealer->location, type,
                                        gameDraw(&rng, dealer->base[type] / 4 + 1));
        uint32_t offer = marketLootOffer(cash, quote.rate);
        heading("HEHLER / BEUTE", game->money);
        for (int i = 0; i < MARKET_DEALERS; ++i)
            option(2 + i, cursor == i, marketPerson(marketDealers[i].person)->name);
        label(3, 5, "Bargeld", PAPER);
        number(36, 5, cash, '$', PAPER);
        if (offer)
        {
            label(3, 6, "Angebot", PAPER);
            number(36, 6, offer, '$', PAPER);
            label(3, 7, "Matts Anteil", GOLD);
            number(22, 7, game->share, '%', GOLD);
            number(36, 7, marketPayout(offer, game->share), '$', GOLD);
        }
        else label(3, 7, "Kein Interesse an Bargeld.", PAPER);
        unsigned key = input("A Verkaufen  B Zur" UE "ck");
        if (key & PAD_B) return;
        if (!offer || !(key & (PAD_A | PAD_START)))
        {
            cursor = move(cursor, MARKET_DEALERS, key);
            continue;
        }
        MarketWallet wallet = {.money = game->money};
        if (!marketSellLoot(&contacts, &wallet, quote, GAME_CASH, &cash, game->share) ||
            !gameSettle(game, wallet.money)) return;
        if (game->opening)
        {
            game->opening->rng = rng;
            game->opening->dealer = quote.location;
            game->opening->rate = quote.rate;
            openingVisit(game->opening, quote.location);
        }
        heading("KIOSK / ABRECHNUNG", game->money);
        label(3, 2, marketPerson(dealer->person)->name, GOLD);
        label(3, 4, "Verkaufserl" OE "s", PAPER);
        number(36, 4, wallet.stolen, '$', PAPER);
        label(3, 5, "Fahrer", PAPER);
        number(36, 5, wallet.stolen - wallet.myStolen, '$', PAPER);
        label(3, 6, "Matts Gewinn", GOLD);
        number(36, 6, wallet.myStolen, '$', GOLD);
        panelMenu(MENU_NORMAL, "A Weiter");
        while (!(input(0) & (PAD_A | PAD_B | PAD_START))) {}
        return;
    }
}
