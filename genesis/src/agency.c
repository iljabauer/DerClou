#include "agency.h"
#include "chapters.h"
#include "panel.h"
#include "travel.h"
#include "tool_text.h"

enum { PAGE = 5, CONFIRM = PAD_A | PAD_START };

static unsigned readKey(const char *hint)
{
    unsigned held = padRead();
    panelMenu(MENU_NORMAL, hint);
    for (;;)
    {
        unsigned now = nextFrame();
        unsigned pressed = now & ~held;
        if (pressed) return pressed;
        held = now;
    }
}

static int navigate(int cursor, int count, unsigned key)
{
    if (!count) return 0;
    if (key & PAD_UP) return cursor ? cursor - 1 : count - 1;
    if (key & PAD_DOWN) return cursor + 1 < count ? cursor + 1 : 0;
    if (key & PAD_LEFT) return cursor >= PAGE ? cursor - PAGE : 0;
    if (key & PAD_RIGHT) return cursor + PAGE < count ? cursor + PAGE : count - 1;
    return cursor;
}

// Include unit in the right-aligned field. '$' is the panel's pound glyph.
static void amount(unsigned end, unsigned row, uint32_t value, char unit, unsigned color)
{
    char text[12];
    char *p = text + sizeof(text) - 1;
    *p = 0;
    if (unit == '%') *--p = unit;
    do { *--p = '0' + value % 10; value /= 10; } while (value);
    if (unit == '$') *--p = unit;
    label(end + 1 - (text + sizeof(text) - 1 - p), row, p, color);
}

static void heading(const Campaign *c, const char *name, int cursor, int count)
{
    panelClear();
    label(1, 0, name, GOLD);
    amount(38, 0, c->wallet.money, '$', PAPER);
    if (count > PAGE)
    {
        label(1, 1, "<   /   >", PAPER);
        amount(4, 1, 1 + cursor / PAGE, 0, PAPER);
        amount(7, 1, (count + PAGE - 1) / PAGE, 0, PAPER);
    }
}

static unsigned entry(int index, int cursor, const char *name)
{
    unsigned row = 2 + index % PAGE;
    unsigned color = cursor == index ? GOLD : PAPER;
    if (index == cursor) label(1, row, ">", GOLD);
    label(3, row, name, color);
    return color;
}

// Mary, Marc and escape-car selection all enumerate the same bit sets.
enum { BUY, SELL, CHOOSE };

static int stock(const Campaign *c, uint16_t *ids, int cars, int mode)
{
    const MarketInventory *inventory = mode == BUY ? &c->shop.stock : &c->shop.owned;
    int count = 0;
    int first = cars ? MARKET_CAR : MARKET_TOOL;
    int end = first + (cars ? MARKET_CARS : MARKET_TOOLS);
    for (int id = first; id < end; ++id)
    {
        if (!marketHas(inventory, id)) continue;
        if (!cars && mode == SELL && !marketToolOffer(id, 0)) continue; // hand and foot
        ids[count++] = id;
    }
    return count;
}

static void carDetails(const MarketCar *car)
{
    label(1, 7, "Sitze:    km/h:      Zustand:", PAPER);
    amount(8, 7, car->seats, 0, GOLD);
    amount(19, 7, car->speed, 0, GOLD);
    amount(34, 7, car->state * 100 / 255, '%', GOLD);
}

static void explainTool(uint16_t id)
{
    const MarketPerson *mary = marketPerson(MARKET_MARY);
    NarrativeText speech = {.speaker = mary->name, .portrait = mary->picture,
                            .text = explanations[id - MARKET_TOOL]};
    if (speech.text) narrativePanel(0, &(NarrativeEvent){.kind = NARRATIVE_SAY, .text = &speech});
}

static uint16_t merchandise(Campaign *c, int cars, int mode, uint16_t current)
{
    uint16_t ids[MARKET_TOOLS > MARKET_CARS ? MARKET_TOOLS : MARKET_CARS];
    int count = stock(c, ids, cars, mode);
    int cursor = 0;
    const char *message = 0;
    for (int i = 0; i < count; ++i) if (ids[i] == current) cursor = i;
    travelScene(cars ? LONDON_PARKING : LONDON_TOOLS);
    uint8_t known = marketContact(&c->contacts, MARKET_MARC)->known;
    // Keep quotes stable across redraws. The campaign has no saved RNG stream.
    uint32_t draw = c->day + c->minute;
    for (;;)
    {
        const char *title = mode == CHOOSE ? "FLUCHTWAGEN" : cars ? "MARC / AUTOS" : "MARY / WERKZEUGE";
        heading(c, title, cursor, count);
        if (!count) label(3, 4, mode == CHOOSE ? "Kein Wagen im Besitz." : "Keine Angebote.", PAPER);
        int first = cursor / PAGE * PAGE;
        for (int i = first; i < count && i < first + PAGE; ++i)
        {
            uint16_t id = ids[i];
            const MarketCar *car = marketCar(id);
            const MarketTool *tool = marketTool(id);
            unsigned color = entry(i, cursor, car ? car->name : tool->name);
            if (mode == BUY && marketHas(&c->shop.owned, id))
                label(32, 2 + i % PAGE, "gekauft", color);
            else if (mode != CHOOSE)
            {
                uint16_t price = car ? (mode == BUY ? marketCarPrice(id, car->state) :
                                                       marketCarOffer(id, car->state, known)) :
                                       (mode == BUY ? tool->value : marketToolOffer(id, draw));
                amount(38, 2 + i % PAGE, price, '$', color);
            }
        }
        uint16_t id = count ? ids[cursor] : 0;
        const MarketCar *car = marketCar(id);
        int explain = id && !cars && mode == BUY;
        if (car) carDetails(car);
        if (message) label(1, 8, message, PAPER);
        unsigned key = readKey(explain ? "A Kauf  C Verk.  S Info  B Ende" :
                               mode == CHOOSE ? "A W" AE "hlen    B Zur" UE "ck" :
                               mode == BUY ? "A Kaufen    C Verkaufen    B Zur" UE "ck" :
                                             "A Verkaufen    C Kaufen    B Zur" UE "ck");
        message = 0;
        if (key & PAD_B) return 0;
        if ((key & PAD_C) && mode != CHOOSE)
        {
            mode = mode == BUY ? SELL : BUY;
            cursor = 0;
        }
        else if (explain && (key & PAD_START)) explainTool(id);
        else if (id && (key & CONFIRM))
        {
            if (mode == CHOOSE) return id;
            int result;
            if (mode == BUY)
            {
                if (car) campaignAdvance(c, MARKET_CAR_PROMPT_MINUTES);
                result = marketBuy(&c->shop, &c->wallet.money, id, car ? car->state : 0);
            }
            else if (car)
            {
                campaignAdvance(c, MARKET_CAR_SALE_MINUTES);
                result = marketSellCar(&c->shop, &c->wallet.money, id, car->state, known);
            }
            else result = marketSellTool(&c->shop, &c->wallet.money, id, draw);
            if (result == MARKET_OK) message = mode == BUY ? "Gekauft." : "Verkauft.";
            else message = result == MARKET_NO_MONEY ? "Nicht genug Geld." : "Nicht verf" UE "gbar.";
        }
        else cursor = navigate(cursor, count, key);
        count = stock(c, ids, cars, mode);
        if (cursor >= count) cursor = count ? count - 1 : 0;
    }
}

static void dealerVisit(Campaign *c, const MarketDealer *dealer)
{
    MarketVisit visit;
    int count = marketVisit(&visit, dealer, c->loot, c->day, c->minute);
    uint8_t *ids = visit.ids;
    int cursor = 0;
    travelScene(dealer->location);
    marketContact(&c->contacts, dealer->person)->flags |= MARKET_KNOWS;
    campaignAdvance(c, MARKET_DEALER_MINUTES + (count ? 0 : MARKET_EMPTY_MINUTES));
    uint32_t paid = 0;
    for (;;)
    {
        heading(c, marketPerson(dealer->person)->name, cursor, count);
        if (!count) label(3, 4, "Keine Beute vorhanden.", PAPER);
        int first = cursor / PAGE * PAGE;
        for (int i = first; i < count && i < first + PAGE; ++i)
            entry(i, cursor, marketLoot(MARKET_LOOT + ids[i])->name);

        MarketQuote quote = {0};
        if (count)
        {
            int index = ids[cursor];
            quote = marketVisitQuote(&visit, &c->contacts, index);
            uint32_t offer = marketLootOffer(c->loot[index], quote.rate);
            if (offer)
            {
                label(1, 7, "Preis", PAPER);
                amount(17, 7, offer, '$', PAPER);
                label(20, 7, "Matt", GOLD);
                amount(38, 7, marketPayout(offer, c->share), '$', GOLD);
            }
            else label(1, 7, "Kein Interesse an dieser Beute.", PAPER);
        }
        if (paid)
        {
            label(1, 8, "Ausgezahlt", PAPER);
            amount(38, 8, paid, '$', GOLD);
        }
        unsigned key = readKey("A Verkaufen    B Zur" UE "ck");
        if (key & PAD_B) return;
        paid = 0;
        if (count && (key & CONFIRM))
        {
            int index = ids[cursor];
            uint32_t before = c->wallet.money;
            if (!marketSellLoot(&c->contacts, &c->wallet, quote, MARKET_LOOT + index,
                                &c->loot[index], c->share)) continue;
            paid = c->wallet.money - before;
            --count;
            for (int i = cursor; i < count; ++i) ids[i] = ids[i + 1];
            if (cursor == count && cursor) --cursor;
        }
        else cursor = navigate(cursor, count, key);
    }
}

int agencyCanVisit(unsigned short location)
{
    return location == LONDON_TOOLS || location == LONDON_PARKING || marketDealer(location);
}

void agencyVisit(Campaign *c, unsigned short location)
{
    if (!c || c->phase != CAMPAIGN_LONDON || c->ending) return;
    const MarketDealer *dealer = marketDealer(location);
    if (dealer) dealerVisit(c, dealer);
    else if (location == LONDON_TOOLS || location == LONDON_PARKING)
    {
        int cars = location == LONDON_PARKING;
        marketContact(&c->contacts, cars ? MARKET_MARC : MARKET_MARY)->flags |= MARKET_KNOWS;
        merchandise(c, cars, BUY, 0);
        campaignAdvance(c, cars ? MARKET_CARS_MINUTES : MARKET_TOOLS_MINUTES);
    }
}

void agencyTrade(Campaign *c)
{
    if (!c || c->phase != CAMPAIGN_LONDON || c->ending) return;
    enum { TOOLS, CARS, DEALERS, COUNT = DEALERS + MARKET_DEALERS };
    int cursor = TOOLS;
    travelScene(LONDON_WATLING);
    for (;;)
    {
        heading(c, "LONDON / HANDEL", cursor, COUNT);
        entry(TOOLS, cursor, "Werkzeuge");
        entry(CARS, cursor, "Autos");
        for (int i = 0; i < MARKET_DEALERS; ++i)
            entry(DEALERS + i, cursor, marketPerson(marketDealers[i].person)->name);
        label(3, 7, cursor >= DEALERS ? "Beute anbieten" : "Kaufen und verkaufen", PAPER);
        unsigned key = readKey("A Besuchen    B Zur" UE "ck");
        if (key & PAD_B) return;
        if (!(key & CONFIRM)) { cursor = navigate(cursor, COUNT, key); continue; }
        unsigned short location = cursor == TOOLS ? LONDON_TOOLS : cursor == CARS ? LONDON_PARKING :
                                  marketDealers[cursor - DEALERS].location;
        // The hotel shortcut must respect the same dealer refusals as walking.
        if (cursor < DEALERS || chaptersArrive(c, location) == location) agencyVisit(c, location);
        travelScene(LONDON_WATLING);
    }
}

// During editing, role slots 0..3 mean Matt, driver, extra 1, extra 2.
// Only confirmation converts these to the sorted plPrepareSys track order.
static unsigned sizeOfTeam(const CampaignCrew *draft)
{
    unsigned count = 1;
    for (int i = 1; i < CREW_BURGLARS; ++i) if (draft->people[i]) ++count;
    return count;
}

static int eligible(const Campaign *c, uint16_t id, int slot)
{
    if (id == MARKET_MATT || !campaignResident(c, id)) return 0;
    const MarketContact *p = &c->contacts.people[id - MARKET_MATT];
    return (p->flags & (MARKET_JOB | MARKET_JOIN)) && (slot != 1 || marketPerson(id)->ability[0]);
}

static void choosePerson(const Campaign *c, CampaignCrew *draft, int slot)
{
    uint16_t ids[MARKET_PEOPLE];
    int count = 0, cursor = 0;
    for (uint16_t id = MARKET_MATT + 1; id < MARKET_MATT + MARKET_PEOPLE; ++id)
    {
        if (!eligible(c, id, slot)) continue;
        int assigned = 0;
        for (int i = 1; i < CREW_BURGLARS; ++i)
            if (slot != i && id == draft->people[i]) assigned = 1;
        if (assigned) continue;
        if (id == draft->people[slot]) cursor = count;
        ids[count++] = id;
    }
    unsigned group = sizeOfTeam(draft) + !draft->people[slot];
    travelScene(LONDON_PUB);
    for (;;)
    {
        heading(c, slot == 1 ? "FAHRER" : "KOMPLIZEN", cursor, count);
        if (!count) label(3, 4, "Niemand verf" UE "gbar.", PAPER);
        int first = cursor / PAGE * PAGE;
        for (int i = first; i < count && i < first + PAGE; ++i)
        {
            unsigned color = entry(i, cursor, marketPerson(ids[i])->name);
            amount(38, 2 + i % PAGE, marketShare(&c->contacts, ids[i], group), '%', color);
        }
        if (count)
        {
            const uint8_t *a = marketPerson(ids[cursor])->ability;
            label(1, 7, "Auto      Schloss       Spreng.", PAPER);
            label(1, 8, "Safe      Elektro       Kampf", PAPER);
            amount(8, 7, a[0], 0, GOLD);
            amount(22, 7, a[1], 0, GOLD);
            amount(38, 7, a[2], 0, GOLD);
            amount(8, 8, a[3], 0, GOLD);
            amount(22, 8, a[4], 0, GOLD);
            amount(38, 8, a[6], 0, GOLD);
        }
        unsigned key = readKey("A W" AE "hlen   C Entfernen   B Zur" UE "ck");
        if (key & PAD_B) return;
        if (key & PAD_C) { draft->people[slot] = 0; return; }
        if (count && (key & CONFIRM)) { draft->people[slot] = ids[cursor]; return; }
        cursor = navigate(cursor, count, key);
    }
}

static int recruit(Campaign *c, const CampaignCrew *draft, CampaignCrew *out)
{
    // Recruiting is modal; stage the whole roster outside the 68000 stack.
    static MarketContacts next;
    next = c->contacts;
    for (int i = 0; i < MARKET_PEOPLE; ++i) next.people[i].flags &= ~MARKET_CREW;
    next.people[0].flags |= MARKET_CREW;
    for (int i = 1; i < CREW_BURGLARS; ++i)
    {
        uint16_t id = draft->people[i];
        if (!id) continue;
        if (!eligible(c, id, i)) return 0;
        MarketContact *p = marketContact(&next, id);
        if (!(p->flags & MARKET_JOIN) && !marketRecruit(&next, id, 1)) return 0;
        p->flags |= MARKET_CREW;
    }
    *out = (CampaignCrew){.building = draft->building, .driver = draft->people[1], .car = draft->car};
    int slot = 0;
    for (int i = 0; i < MARKET_PEOPLE; ++i)
        if (next.people[i].flags & MARKET_CREW) out->people[slot++] = MARKET_MATT + i;
    c->contacts = next;
    return 1;
}

int agencyCrew(Campaign *c, uint32_t building, CampaignCrew *crew)
{
    if (!c || !crew || campaignCheck(c, building, 0, 0) != CAMPAIGN_NO_DRIVER) return 0;
    static const char *const roles[] = {"Fluchtwagen", "Fahrer", "Helfer 1", "Helfer 2", "Plan starten"};
    CampaignCrew draft = {.building = building, .people = {MARKET_MATT}};
    int cursor = 0;
    travelScene(LONDON_ROOM);
    for (;;)
    {
        unsigned size = sizeOfTeam(&draft);
        const MarketCar *car = marketCar(draft.car);
        int check = campaignCheck(c, building, draft.car, draft.people[1]);
        const char *reason = 0;
        if (check == CAMPAIGN_NO_DRIVER) reason = "Ein Fahrer fehlt.";
        else if (check == CAMPAIGN_NO_JAGUAR) reason = "Jaguar XK 1950 erforderlich.";
        else if (check == CAMPAIGN_NO_FIAT) reason = "Fiat 634 N erforderlich.";
        else if (check != CAMPAIGN_READY) reason = "Fluchtwagen fehlt.";
        else if (size > car->seats) reason = "Zu wenige Sitzpl" AE "tze.";
        heading(c, "ORGANISATION", cursor, PAGE);
        unsigned total = 0;
        for (int i = 0; i < PAGE; ++i)
        {
            unsigned color = entry(i, cursor, roles[i]);
            if (i > 0 && i < CREW_BURGLARS && draft.people[i])
            {
                uint16_t id = draft.people[i];
                uint8_t share = marketShare(&c->contacts, id, size);
                total += share;
                label(14, 2 + i, marketPerson(id)->name, color);
                amount(38, 2 + i, share, '%', color);
            }
        }
        if (car)
        {
            label(17, 2, "Sitze", PAPER);
            amount(24, 2, car->seats, 0, GOLD);
            label(3, 7, car->name, PAPER);
        }
        label(21, 6, "Matt", PAPER);
        amount(38, 6, total >= 100 ? 1 : 100 - total, '%', GOLD);
        if (reason) label(3, 8, reason, PAPER);
        unsigned key = readKey("A W" AE "hlen   Start Plan   B Zur" UE "ck");
        if (key & PAD_B) return 0;
        if ((key & PAD_START) || ((key & PAD_A) && cursor == CREW_BURGLARS))
        {
            if (!reason) return recruit(c, &draft, crew);
            cursor = check == CAMPAIGN_NO_DRIVER ? 1 : 0;
            continue;
        }
        if (!(key & PAD_A)) { cursor = navigate(cursor, PAGE, key); continue; }
        if (!cursor)
        {
            uint16_t id = merchandise(c, 1, CHOOSE, draft.car);
            if (id) { draft.car = id; cursor = 1; }
        }
        else choosePerson(c, &draft, cursor);
        travelScene(LONDON_ROOM);
    }
}
