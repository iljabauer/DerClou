#include "market.h"
#include "market_data.h"
#include "random_game.h"

const MarketTool *marketTool(uint16_t id)
{
    return id >= MARKET_TOOL && id < MARKET_TOOL + MARKET_TOOLS ? &marketTools[id - MARKET_TOOL] : 0;
}

const MarketCar *marketCar(uint16_t id)
{
    return id >= MARKET_CAR && id < MARKET_CAR + MARKET_CARS ? &marketCars[id - MARKET_CAR] : 0;
}

const MarketLoot *marketLoot(uint16_t id)
{
    return id >= MARKET_LOOT && id < MARKET_LOOT + MARKET_LOOTS ? &marketLoots[id - MARKET_LOOT] : 0;
}

const MarketPerson *marketPerson(uint16_t id)
{
    return id >= MARKET_MATT && id < MARKET_MATT + MARKET_PEOPLE ? &marketPeople[id - MARKET_MATT] : 0;
}

const MarketDealer *marketDealer(uint16_t location)
{
    for (unsigned i = 0; i < MARKET_DEALERS; ++i)
        if (marketDealers[i].location == location) return &marketDealers[i];
    return 0;
}

int marketHas(const MarketInventory *inventory, uint16_t id)
{
    if (marketTool(id)) return (inventory->tools >> (id - MARKET_TOOL)) & 1;
    if (marketCar(id)) return (inventory->cars >> (id - MARKET_CAR)) & 1;
    return 0;
}

void marketSet(MarketInventory *inventory, uint16_t id, int present)
{
    uint32_t *items, bit;
    if (marketTool(id)) {
        items = &inventory->tools;
        bit = 1UL << (id - MARKET_TOOL);
    } else if (marketCar(id)) {
        items = &inventory->cars;
        bit = 1UL << (id - MARKET_CAR);
    } else return;
    if (present) *items |= bit;
    else *items &= ~bit;
}

void marketRestock(MarketShop *shop, uint8_t burglary)
{
    if (!burglary || burglary > sizeof(restock) / sizeof(restock[0])) return;
    shop->stock.tools |= restock[burglary - 1].tools;
    shop->stock.cars |= restock[burglary - 1].cars;
}

// data/datacalc.c CalcValue: both signed divisions truncate toward zero.
static int32_t adjust(int32_t value, int32_t factor, int32_t percent, int32_t low, int32_t high)
{
    percent = percent * (factor - 128) / 127;
    value += value * percent / 100;
    return value < low ? low : value > high ? high : value;
}

int marketCanSellTool(uint16_t id)
{
    return marketTool(id) && id != 9501 && id != 9525; // hand, foot
}

uint16_t marketQuoteTool(uint16_t id, uint32_t *rng)
{
    if (!marketCanSellTool(id)) return 0;
    const MarketTool *tool = marketTool(id);
    // tcGetToolTraderOffer: max evaluates a winning first argument twice.
    uint16_t divisor = 10 + gameDraw(rng, 10);
    if (tool->value - tool->value / divisor <= 1) return 1;
    return tool->value - tool->value / (10 + gameDraw(rng, 10));
}

uint16_t marketToolOffer(uint16_t id, uint32_t rng)
{
    return marketQuoteTool(id, &rng);
}

uint16_t marketCarPrice(uint16_t id, uint8_t state)
{
    const MarketCar *car = marketCar(id);
    if (!car) return 0;
    uint32_t price = (uint32_t)car->value * state / 255;
    return price < 100 ? 100 : price / 10 * 10; // Round(v, 1) truncates
}

uint16_t marketCarOffer(uint16_t id, uint8_t state, uint8_t marcKnown)
{
    uint16_t price = marketCarPrice(id, state);
    if (!price) return 0;
    int32_t offer = adjust(price, 0, 25, 1, 65535);
    return adjust(offer, 126 + marcKnown / 2, 30, 1, 65535);
}

int marketDeadlock(const MarketShop *shop, const uint8_t *states, uint32_t money, uint32_t unsoldValue)
{
    // story.c tcIsDeadlock uses a strict comparison, unlike tcSpendMoney.
    if (shop->owned.cars) return 0;
    for (unsigned i = 0; i < MARKET_CARS; ++i) {
        uint16_t id = MARKET_CAR + i;
        if (!marketHas(&shop->stock, id)) continue;
        uint16_t price = marketCarPrice(id, states ? states[i] : marketCars[i].state);
        if (money > price || unsoldValue / 15 > price - money) return 0;
    }
    return 1;
}

int marketBuy(MarketShop *shop, uint32_t *money, uint16_t id, uint8_t carState)
{
    const MarketTool *tool = marketTool(id);
    if (!tool && !marketCar(id)) return MARKET_INVALID;
    if (!marketHas(&shop->stock, id) || marketHas(&shop->owned, id)) return MARKET_SOLD_OUT;
    uint16_t price = tool ? tool->value : marketCarPrice(id, carState);
    if (*money < price) return MARKET_NO_MONEY;
    *money -= price;
    marketSet(&shop->owned, id, 1);
    if (!tool) marketSet(&shop->stock, id, 0); // Mary retains her listing
    return MARKET_OK;
}

static int sell(MarketShop *shop, uint32_t *money, uint16_t id, uint16_t offer)
{
    if (!offer || *money > UINT32_MAX - offer) return MARKET_INVALID;
    if (!marketHas(&shop->owned, id)) return MARKET_NOT_OWNED;
    *money += offer;
    marketSet(&shop->stock, id, 1);
    marketSet(&shop->owned, id, 0);
    return MARKET_OK;
}

int marketSellQuotedTool(MarketShop *shop, uint32_t *money, uint16_t id, uint16_t offer)
{
    if (!marketCanSellTool(id)) return MARKET_INVALID;
    return sell(shop, money, id, offer);
}

int marketSellTool(MarketShop *shop, uint32_t *money, uint16_t id, uint32_t *rng)
{
    uint32_t next = *rng;
    int result = marketSellQuotedTool(shop, money, id, marketQuoteTool(id, &next));
    if (result == MARKET_OK) *rng = next;
    return result;
}

int marketSellCar(MarketShop *shop, uint32_t *money, uint16_t id, uint8_t state, uint8_t marcKnown)
{
    return sell(shop, money, id, marketCarOffer(id, state, marcKnown));
}

MarketContact *marketContact(MarketContacts *contacts, uint16_t id)
{
    return marketPerson(id) ? &contacts->people[id - MARKET_MATT] : 0;
}

uint8_t marketGrowth(uint8_t skill, uint8_t uses)
{
    if (!skill) return 0; // SDL iterates only existing has(Ability) relations
    unsigned growth = uses ? 7 + 4 * uses : 10;
    if (growth < skill / 10u) growth = skill / 10u;
    return skill + growth < 255 ? (uint8_t)(skill + growth) : 255;
}

uint16_t marketTrain(MarketPerson *p, const MarketPractice *practice)
{
    uint16_t capability = 1;
    for (unsigned i = 0; i < 7; ++i)
    {
        p->ability[i] = marketGrowth(p->ability[i], practice ? practice->uses[i] : 0);
        if (i != 6) capability += p->ability[i]; // tcGetPersOffer excludes combat
    }
    return capability;
}

void marketInitContacts(MarketContacts *contacts)
{
    contacts->jobOffers = 0;
    contacts->popularity = marketPeople[0].popularity;
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i) {
        const MarketPerson *p = &marketPeople[i];
        MarketContact *c = &contacts->people[i];
        c->known = p->known;
        c->flags = p->talkBits & MARKET_JOB;
        c->capability = 1;
        for (unsigned j = 0; j < 6; ++j) c->capability += p->ability[j];
    }
    contacts->people[0].flags = MARKET_JOIN | MARKET_CREW;
}

void marketMeet(MarketContacts *contacts, uint16_t id)
{
    MarketContact *p = marketContact(contacts, id);
    if (!p || id == MARKET_MATT) return;
    p->flags |= MARKET_KNOWS;
    contacts->popularity = contacts->popularity > 250 ? 255 : contacts->popularity + 5;
}

uint8_t marketShare(const MarketContacts *contacts, uint16_t id, uint8_t groupSize)
{
    const MarketPerson *p = marketPerson(id);
    if (!p || id == MARKET_MATT || groupSize < 2 || groupSize > 4) return 0;
    const MarketContact *c = &contacts->people[id - MARKET_MATT];
    uint16_t matt = contacts->people[0].capability;
    if (!matt) return 0;
    // data/dataappl.c tcGetPersOffer: order of the integer divisions matters.
    uint32_t relative = (uint32_t)c->capability * 100 / matt;
    int32_t share = (100 / groupSize) * relative / 92;
    share = adjust(share, p->avarice, 20, 1, 90);
    return adjust(share, 255 - c->known, 10, 1, 90);
}

int marketRecruit(MarketContacts *contacts, uint16_t id, int accept)
{
    MarketContact *c = marketContact(contacts, id);
    if (!c || !(c->flags & MARKET_JOB)) return 0;
    // DynamicTalk / tcJobOffer. Even declining an offer counts toward betrayal.
    c->flags |= MARKET_KNOWS;
    if (!(c->flags & MARKET_JOIN)) ++contacts->jobOffers;
    contacts->popularity = contacts->popularity > 245 ? 255 : contacts->popularity + 10;
    if (accept) c->flags = (c->flags | MARKET_JOIN | MARKET_FILE) & ~MARKET_JOB;
    else c->known = adjust(c->known, 0, 20, 0, 255);
    return 1;
}

uint8_t marketMattShare(const MarketContacts *contacts)
{
    unsigned size = 1, total = 0;
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        if (contacts->people[i].flags & MARKET_CREW) ++size;
    if (size > 4 || !(contacts->people[0].flags & MARKET_CREW) || !contacts->people[0].capability) return 0;
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        if (contacts->people[i].flags & MARKET_CREW) total += marketShare(contacts, MARKET_MATT + i, size);
    return total > 99 ? 1 : 100 - total;
}

void marketForgetCrew(MarketContacts *contacts)
{
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i) {
        MarketContact *c = &contacts->people[i];
        if (c->flags & MARKET_CREW) c->flags = (c->flags | MARKET_JOB) & ~(MARKET_JOIN | MARKET_CREW);
    }
}

MarketQuote marketQuote(const MarketContacts *contacts, uint16_t location, uint8_t type, uint32_t draw)
{
    MarketQuote quote = {0, type, 0};
    const MarketDealer *dealer = marketDealer(location);
    if (!dealer || type >= MARKET_TYPES) return quote;
    // scenes/dealer.c moreRandom, then dataappl.h tcGetDealerPerc.
    int32_t rate = dealer->base[type];
    int32_t known = contacts->people[dealer->person - MARKET_MATT].known;
    rate += (int32_t)(draw % (rate / 4 + 1)) - rate / 8;
    if (rate > 250) rate = 250;
    rate += rate * (127 - known) / 1270;
    quote.location = location;
    quote.rate = rate > 255 ? 255 : rate;
    return quote;
}

int marketVisit(MarketVisit *visit, const MarketDealer *dealer, const uint32_t *loot, uint32_t *rng)
{
    visit->location = dealer->location;
    int count = 0;
    for (unsigned type = 0; type < MARKET_TYPES; ++type) {
        // tcDealerOffer calls moreRandom even for a refusal (upper bound 1).
        int first = count;
        for (unsigned i = 0; i < MARKET_LOOTS; ++i)
            if (loot[i] && marketLoots[i].type == type) visit->ids[count++] = i;
        visit->rates[type] = 0;
        visit->draws[type] = UINT8_MAX;
        if (count == first) continue;
        visit->draws[type] = gameDraw(rng, dealer->base[type] / 4 + 1);
    }
    return count;
}

MarketQuote marketVisitQuote(MarketVisit *visit, const MarketContacts *contacts, uint8_t lootIndex)
{
    if (lootIndex >= MARKET_LOOTS) return (MarketQuote){0};
    uint8_t type = marketLoots[lootIndex].type;
    if (type >= MARKET_TYPES) return (MarketQuote){0};
    // tcDealerSays applies sympathy once per category, before any sales in it.
    if (visit->draws[type] != UINT8_MAX) {
        visit->rates[type] = marketQuote(contacts, visit->location, type, visit->draws[type]).rate;
        visit->draws[type] = UINT8_MAX;
    }
    return (MarketQuote){visit->location, type, visit->rates[type]};
}

// Divide first to avoid a 32-bit intermediate overflow for high loot values.
static uint32_t portion(uint32_t value, uint8_t rate, uint8_t denominator)
{
    if (!value || !rate || rate > denominator) return 0;
    uint32_t result = value / denominator * rate + (value % denominator) * rate / denominator;
    return result ? result : 1;
}

uint32_t marketLootOffer(uint32_t value, uint8_t rate)
{
    return portion(value, rate, 255);
}

uint32_t marketPayout(uint32_t offer, uint8_t mattShare)
{
    return portion(offer, mattShare, 100);
}

int marketSellLoot(MarketContacts *contacts, MarketWallet *wallet, MarketQuote quote,
                   uint16_t id, uint32_t *value, uint8_t mattShare)
{
    const MarketLoot *loot = marketLoot(id);
    const MarketDealer *dealer = marketDealer(quote.location);
    if (!loot || !dealer || loot->type >= MARKET_TYPES ||
        loot->type != quote.type || !dealer->base[loot->type]) return 0;
    uint32_t offer = marketLootOffer(*value, quote.rate);
    uint32_t payout = marketPayout(offer, mattShare);
    if (!payout || wallet->money > UINT32_MAX - payout || wallet->myStolen > UINT32_MAX - payout ||
        wallet->stolen > UINT32_MAX - offer) return 0;

    *value = 0;
    wallet->money += payout;
    wallet->stolen += offer;
    wallet->myStolen += payout;
    int change = loot->special ? 10 : 1;
    for (unsigned i = 0; i < MARKET_DEALERS; ++i) {
        MarketContact *c = marketContact(contacts, marketDealers[i].person);
        int known = c->known + (dealer == &marketDealers[i] ? change : -change);
        c->known = known < 0 ? 0 : known > 255 ? 255 : known;
    }
    return 1;
}
