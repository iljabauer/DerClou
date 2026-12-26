#include "agency.h"
#include "information.h"
#include "panel.h"
#include "streets.h"
#include "travel.h"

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

static char *digits(char *end, uint32_t value)
{
    do { *--end = '0' + value % 10; value /= 10; } while (value);
    return end;
}

// Include unit in the right-aligned field. '$' is the panel's pound glyph.
static void amount(unsigned end, unsigned row, uint32_t value, char unit, unsigned color)
{
    char text[12];
    char *p = text + sizeof(text) - 1;
    *p = 0;
    if (unit == '%') *--p = unit;
    p = digits(p, value);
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
enum { BUY, SELL, CHOOSE, SWITCH_LIST = UINT16_MAX };

static int stock(const Campaign *c, uint16_t *ids, int cars, int mode)
{
    const MarketInventory *inventory = mode == BUY ? &c->shop.stock : &c->shop.owned;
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

static void carDetails(const MarketCar *car, uint8_t state)
{
    label(1, 7, "Sitze:    km/h:      Zustand:", PAPER);
    amount(8, 7, car->seats, 0, GOLD);
    amount(19, 7, car->speed, 0, GOLD);
    amount(34, 7, state * 100 / 255, '%', GOLD);
}

static uint16_t merchandise(Campaign *c, int cars, int mode, uint16_t current)
{
    uint16_t ids[MARKET_TOOLS > MARKET_CARS ? MARKET_TOOLS : MARKET_CARS];
    int count = stock(c, ids, cars, mode);
    int cursor = 0;
    if (mode == SELL)
    {
        if (!count) return 0;
        if (cars)
        {
            if (count == 1) return ids[0]; // tcChooseCar
            narrativeRead("ES GEHT UM..");
        }
    }
    for (int i = 0; i < count; ++i) if (ids[i] == current) cursor = i;
    uint8_t known = marketContact(&c->contacts, MARKET_MARC)->known;
    for (;;)
    {
        const char *title = mode == CHOOSE ? "FLUCHTWAGEN" :
                            mode == SELL ? (cars ? "MARC / VERKAUF" : "MARY / VERKAUF") :
                            cars ? "MARC / AUTOS" : "MARY / WERKZEUGE";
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
                uint16_t price;
                if (car)
                {
                    uint8_t state = c->cars[id - MARKET_CAR].state;
                    price = mode == BUY ? marketCarPrice(id, state) : marketCarOffer(id, state, known);
                }
                else price = mode == BUY ? tool->value : marketToolOffer(id, c->rng);
                amount(38, 2 + i % PAGE, price, '$', color);
            }
        }
        uint16_t id = count ? ids[cursor] : 0;
        const MarketCar *car = marketCar(id);
        int inspect = id && mode == BUY;
        if (car) carDetails(car, c->cars[id - MARKET_CAR].state);
        unsigned key = readKey(cars ? (inspect ? "A Kauf  S Info  B Ende" : "A W" AE "hlen  B Zur" UE "ck") :
                               inspect ? "A Kauf  C Verk.  S Info  B Ende" :
                               mode == BUY ? "A Kaufen    C Verkaufen    B Zur" UE "ck" :
                                             "A Angebot  C Kaufen  B Zur" UE "ck");
        if (key & PAD_B) return 0;
        if (!cars && (key & PAD_C)) return SWITCH_LIST;
        if (inspect && (key & PAD_START)) informationPreviewFor(c, id);
        else if (id && (key & CONFIRM)) return id;
        else cursor = navigate(cursor, count, key);
    }
}

// txtGoKeyAndInsert: convert_story.py wraps the widest possible substitution.
// Keep the temporary text off the stack while drawing portraits.
static int showOffer(const char *key, const uint32_t *values)
{
    static char text[128];
    const NarrativeText *source = narrativeText(key);
    if (!source) return 0;
    NarrativeText speech = *source;
    char *out = text;
    for (const char *p = speech.text; *p; ++p)
    {
        if (*p != '%') *out++ = *p;
        else
        {
            char buffer[10];
            char *end = buffer + sizeof(buffer);
            for (char *s = digits(end, *values++); s < end; ++s) *out++ = *s;
            p += 2; // %ld
        }
    }
    *out = 0;
    speech.text = text;
    return narrativePanel(0, &(NarrativeEvent){.kind = NARRATIVE_SAY, .text = &speech}) == 0 &&
           narrativeRead("VERKAUF") == 0;
}

static void toolsShop(Campaign *c)
{
    campaignKnow(c, MARKET_MARY);
    int mode = BUY;
    uint16_t current = 0;
    for (;;)
    {
        uint16_t id = merchandise(c, 0, mode, mode == BUY ? current : 0);
        if (!id) break;
        if (id == SWITCH_LIST)
        {
            mode = mode == BUY ? SELL : BUY;
        }
        else if (mode == BUY)
        {
            current = id;
            int result = marketBuy(&c->shop, &c->wallet.money, id, 0);
            narrativeRead(result == MARKET_OK ? "GOOD TOOL" :
                          result == MARKET_SOLD_OUT ? "AUSVERKAUFT" : "NO MONEY");
        }
        else
        {
            uint32_t offer = marketQuoteTool(id, &c->rng);
            if (showOffer("ANGEBOT_WERKZ", &offer))
                marketSellQuotedTool(&c->shop, &c->wallet.money, id, offer);
        }
        // Only Matt's hand and foot are present at the start. Report an
        // empty sale list on entry, never after selling the last tool.
        if (mode == SELL && !(c->shop.owned.tools & ~marketInitial.owned.tools))
        {
            if (id == SWITCH_LIST) narrativeRead("MATT_HAS_NO_TOOL");
            mode = BUY;
        }
    }
    campaignAdvance(c, MARKET_TOOLS_MINUTES);
}

static void buyCars(Campaign *c)
{
    for (;;)
    {
        if (!c->shop.stock.cars)
        {
            narrativeRead("NO_CAR");
            break;
        }
        uint16_t id = merchandise(c, 1, BUY, 0);
        if (!id) break;
        int answer = narrativeRead("AUTOKAUF");
        campaignAdvance(c, MARKET_CAR_PROMPT_MINUTES);
        if (answer == 2) break;
        if (answer != 1) continue;
        int result = marketBuy(&c->shop, &c->wallet.money, id, c->cars[id - MARKET_CAR].state);
        narrativeRead(result == MARKET_OK ? "GOOD CAR" : "NO MONEY");
        if (narrativeRead("NACH_AUTOKAUF") == 1) break;
    }
    campaignAdvance(c, MARKET_CARS_MINUTES);
}

static void parking(Campaign *c)
{
    // DoneParking loops after a sale. Only the purchase branch costs nine
    // minutes, and trading here doesn't establish acquaintance with Marc.
    for (;;)
    {
        int action = narrativeRead("PARKING");
        if (action == 0) { buyCars(c); return; }
        if (action != 1) return;
        uint16_t id = merchandise(c, 1, SELL, 0);
        MarketCar car;
        if (!id || !campaignCar(c, id, &car))
        {
            narrativeRead("SELL_HERE");
            return;
        }
        uint8_t known = marketContact(&c->contacts, MARKET_MARC)->known;
        uint32_t year = c->day / 365;
        uint32_t values[] = {car.value, year > car.year ? year - car.year : 1,
                             marketCarOffer(id, car.state, known)};
        if (showOffer("ANGEBOT", values))
            marketSellCar(&c->shop, &c->wallet.money, id, car.state, known);
        // tcSellCar and DoneParking make distinct resident draws, even on refusal.
        campaignAdvance(c, MARKET_CAR_OFFER_MINUTES);
        campaignAdvance(c, MARKET_CAR_RETURN_MINUTES);
    }
}

#include "dealer_data.h"

static int dealerDialog(uint16_t person, const char *text, uint8_t choices)
{
    const MarketPerson *p = marketPerson(person);
    NarrativeText speech = {.speaker = p->name, .portrait = p->picture, .text = text, .choices = choices};
    NarrativeEvent event = {.kind = choices ? NARRATIVE_CHOICE : NARRATIVE_SAY, .text = &speech};
    return narrativePanel(0, &event);
}

// BUSINESD: one name followed by up to three amounts. The converter
// checks all 49 item names and full-width values against the panel.
static const char *dealerText(const MarketLoot *loot, uint32_t value, uint32_t offer, uint32_t payout)
{
    static char text[DEALER_BUFFER];
    const char *fmt = !offer ? dealerRefusal : loot->special ? dealerSpecial : dealerCommon;
    const uint32_t amounts[] = {value, offer, payout};
    unsigned next = loot->special ? 1 : 0;
    char *out = text;
    while (*fmt)
    {
        if (*fmt != '%') *out++ = *fmt++;
        else if (fmt[1] == 's')
        {
            for (const char *name = loot->name; *name; ++name) *out++ = *name;
            fmt += 2;
        }
        else
        {
            uint32_t amount = amounts[next++];
            char digits[10], *end = digits;
            do { *end++ = '0' + amount % 10; amount /= 10; } while (amount);
            while (end != digits) *out++ = *--end;
            fmt += 3;
        }
    }
    *out = 0;
    return text;
}

static void dealerItem(Campaign *c, uint16_t person, MarketQuote quote, uint16_t id, uint32_t *value)
{
    uint32_t offer = marketLootOffer(*value, quote.rate);
    const char *text = dealerText(marketLoot(id), *value, offer, marketPayout(offer, c->share));
    if (dealerDialog(person, text, 0) < 0 || dealerDialog(MARKET_MATT, dealerAnswers, 2) != 0) return;
    if (!marketSellLoot(&c->contacts, &c->wallet, quote, id, value, c->share)) return;
    if (id == CAMPAIGN_DOCUMENT) c->downingDocument = 0;
    // The existing password field holds the last accepted kiosk sale. A
    // visit, a refusal or a later job must not overwrite it.
    if (c->burglaries == 1 && campaignBuilding(c, GAME_KIOSK)->completed &&
        (id == GAME_CASH || id == GAME_CIGARS))
        c->choices.kioskDealer = 1 + (marketDealer(quote.location) - marketDealers);
}

static void dealerOffers(Campaign *c, const MarketDealer *dealer)
{
    MarketVisit visit;
    int count = marketVisit(&visit, dealer, c->loot, &c->rng);
    if (!count && !c->downingDocument)
    {
        dealerDialog(dealer->person, dealerEmpty, 0);
        campaignAdvance(c, MARKET_EMPTY_MINUTES);
        return;
    }
    // tcDealerSays fixes the rate once per category, after any earlier
    // sales. A refusal names the category just once, even for named loot.
    for (int i = 0; i < count;)
    {
        MarketQuote quote = marketVisitQuote(&visit, &c->contacts, visit.ids[i]);
        int first = i++;
        while (i < count && marketLoot(MARKET_LOOT + visit.ids[i])->type == quote.type) ++i;
        if (!quote.rate)
        {
            const MarketLoot *category = marketLoot(MARKET_LOOT + quote.type);
            dealerDialog(dealer->person, dealerText(category, 0, 0, 0), 0);
            continue;
        }
        for (int j = first; j < i; ++j)
        {
            unsigned index = visit.ids[j];
            dealerItem(c, dealer->person, quote, MARKET_LOOT + index, &c->loot[index]);
        }
        // A zero-value document counts as a relation, but triggers no
        // category by itself. With other goods of its type SDL offers £1.
        if (c->downingDocument && !c->loot[CAMPAIGN_DOCUMENT - MARKET_LOOT] &&
            marketLoot(CAMPAIGN_DOCUMENT)->type == quote.type)
        {
            uint32_t minimum = 1;
            dealerItem(c, dealer->person, quote, CAMPAIGN_DOCUMENT, &minimum);
        }
    }
}

static void dealerVisit(Campaign *c, const MarketDealer *dealer)
{
    travelScene(dealer->location);
    campaignKnow(c, dealer->person);
    for (;;)
    {
        int choice = dealerDialog(MARKET_MATT, dealerQuestions, 3);
        if (choice == 0)
            dealerDialog(dealer->person, dealer->person == MARKET_MALOYA ? dealerMaloya :
                         dealer->person == MARKET_POOLY ? dealerPooly : dealerParker, 0);
        else if (choice == 1) dealerOffers(c, dealer);
        else break;
    }
    campaignAdvance(c, MARKET_DEALER_MINUTES);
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
        travelScene(location);
        if (location == LONDON_TOOLS) toolsShop(c);
        else parking(c);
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
    if (id == MARKET_MATT) return 0;
    const MarketContact *p = &c->contacts.people[id - MARKET_MATT];
    // tcAddGuyToParty lists join relations. Marc can already have agreed
    // at his office before livesIn lets him roam or answer the phone.
    return (p->flags & MARKET_JOIN) && (slot != 1 || marketPerson(id)->ability[0]);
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
    streetBackdrop(LONDON_PUB); // organization stays in the hotel
    for (;;)
    {
        heading(c, slot == 1 ? "FAHRER" : "KOMPLIZEN", cursor, count);
        if (!count)
        {
            label(3, 4, "Niemand verf" UE "gbar.", PAPER);
            label(3, 6, "Erst im Gespr" AE "ch einen Job anbieten.", PAPER);
        }
        int first = cursor / PAGE * PAGE;
        for (int i = first; i < count && i < first + PAGE; ++i)
        {
            unsigned color = entry(i, cursor, marketPerson(ids[i])->name);
            amount(38, 2 + i % PAGE, marketShare(&c->contacts, ids[i], group), '%', color);
        }
        if (count)
        {
            MarketPerson current;
            if (!campaignPerson(c, ids[cursor], &current)) return;
            const uint8_t *a = current.ability;
            label(1, 7, "Auto     Safe     Elekt.     Kampf", PAPER);
            label(1, 8, "Schloss     Spreng.     Aufpassen", PAPER);
            amount(8, 7, a[0], 0, GOLD);
            amount(17, 7, a[3], 0, GOLD);
            amount(28, 7, a[4], 0, GOLD);
            amount(38, 7, a[6], 0, GOLD);
            amount(11, 8, a[1], 0, GOLD);
            amount(23, 8, a[2], 0, GOLD);
            amount(38, 8, a[5], 0, GOLD);
        }
        unsigned key = readKey("A W" AE "hlen   C Entfernen   B Zur" UE "ck");
        if (key & PAD_B) return;
        if (key & PAD_C) { draft->people[slot] = 0; return; }
        if (count && (key & CONFIRM)) { draft->people[slot] = ids[cursor]; return; }
        cursor = navigate(cursor, count, key);
    }
}

static int selectCrew(Campaign *c, const CampaignCrew *draft, CampaignCrew *out, int first)
{
    for (int i = 1; i < CREW_BURGLARS; ++i)
        if (draft->people[i] && !eligible(c, draft->people[i], i)) return 0;
    *out = (CampaignCrew){.building = draft->building, .driver = draft->people[1], .car = draft->car};
    int slot = 0;
    for (unsigned id = MARKET_MATT; id < MARKET_MATT + MARKET_PEOPLE; ++id)
        for (int i = 0; i < CREW_BURGLARS; ++i)
            if (draft->people[i] == id) out->people[slot++] = id;
    if (first)
    {
        // gameFromLondon still checks the opening checkpoint's membership.
        for (int i = 0; i < MARKET_PEOPLE; ++i) c->contacts.people[i].flags &= ~MARKET_CREW;
        for (int i = 0; i < slot; ++i) marketContact(&c->contacts, out->people[i])->flags |= MARKET_CREW;
    }
    return 1;
}

int agencyCrew(Campaign *c, uint32_t building, CampaignCrew *crew)
{
    return agencyCrewFrom(c, building, crew, 0);
}

// Track order is sorted by ID. Rebuild roles from the explicit driver,
// independently dropping unavailable people and a sold or unsuitable car.
static void recall(const Campaign *c, CampaignCrew *draft, const CampaignCrew *saved)
{
    if (campaignCheck(c, draft->building, saved->car, saved->driver) == CAMPAIGN_READY)
        draft->car = saved->car;
    int helper = 2;
    for (int i = 1; i < CREW_BURGLARS; ++i)
    {
        uint16_t id = saved->people[i];
        if (id <= MARKET_MATT || id >= MARKET_MATT + MARKET_PEOPLE || id <= saved->people[i-1]) continue;
        int slot = id == saved->driver ? 1 : helper;
        if (slot >= CREW_BURGLARS || !eligible(c, id, slot)) continue;
        draft->people[slot] = id;
        if (slot != 1) ++helper;
    }
}

int agencyCrewFrom(Campaign *c, uint32_t building, CampaignCrew *crew, const CampaignCrew *saved)
{
    if (!c || !crew || !c->shop.owned.cars ||
        campaignCheck(c, building, 0, 0) != CAMPAIGN_NO_DRIVER) return 0;
    static const char *const roles[] = {"Fluchtwagen", "Fahrer", "Helfer 1", "Helfer 2", "Plan starten"};
    CampaignCrew draft = {.building = building, .people = {MARKET_MATT}};
    // The opening checkpoint records membership, not roles. Infer a driver
    // only when unambiguous. The sole owned car remains selected after a trade.
    int first = building == GAME_KIOSK && !c->burglaries && c->choices.briggs == 1;
    int resume = saved && saved->building == building && !saved->mandatoryPlan;
    if (first && !resume)
    {
        for (int i = 1; i < MARKET_PEOPLE; ++i)
        {
            if (!(c->contacts.people[i].flags & MARKET_CREW)) continue;
            if (!eligible(c, MARKET_MATT + i, 1)) continue;
            if (draft.people[1]) { draft.people[1] = 0; break; }
            draft.people[1] = MARKET_MATT + i;
        }
        if (draft.people[1])
            for (int i = 1, slot = 2; i < MARKET_PEOPLE && slot < CREW_BURGLARS; ++i)
                if ((c->contacts.people[i].flags & MARKET_CREW) && MARKET_MATT + i != draft.people[1] &&
                    eligible(c, MARKET_MATT + i, slot))
                    draft.people[slot++] = MARKET_MATT + i;
    }
    if (first)
    {
        for (int id = MARKET_CAR; id < MARKET_CAR + MARKET_CARS; ++id)
        {
            if (!marketHas(&c->shop.owned, id)) continue;
            if (draft.car) { draft.car = 0; break; }
            draft.car = id;
        }
    }
    if (resume) recall(c, &draft, saved);
    int cursor = 0;
    travelScene(LONDON_ROOM);
    streetIllustration(3); // RefreshDisplayConfig: ORGANISA under the crew sheet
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
        heading(c, "ORGANISATION", cursor, CREW_BURGLARS + 1);
        unsigned total = 0;
        for (int i = 0; i <= CREW_BURGLARS; ++i)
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
        else if (resume) label(3, 8, "Entwurf im Arbeitsspeicher", PAPER);
        unsigned key = readKey("A W" AE "hlen   Start Plan   B Zur" UE "ck");
        if (key & PAD_B) return 0;
        if ((key & PAD_START) || ((key & PAD_A) && cursor == CREW_BURGLARS))
        {
            if (!reason) return selectCrew(c, &draft, crew, first);
            cursor = check == CAMPAIGN_NO_DRIVER ? 1 : 0;
            continue;
        }
        if (!(key & PAD_A)) { cursor = navigate(cursor, CREW_BURGLARS + 1, key); continue; }
        if (!cursor)
        {
            streetBackdrop(LONDON_PARKING);
            uint16_t id = merchandise(c, 1, CHOOSE, draft.car);
            if (id) { draft.car = id; cursor = 1; }
        }
        else choosePerson(c, &draft, cursor);
        travelScene(LONDON_ROOM);
        streetIllustration(3);
    }
}
