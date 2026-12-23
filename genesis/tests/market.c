#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "market.h"

static void shops(void)
{
    MarketShop shop = marketInitial;
    uint32_t money = 3;
    // TCMAIN.REL: Matt's hand and foot, five tools at Mary's, eight cars at Marc's.
    assert(shop.owned.tools == 0x01000001 && !shop.owned.cars);
    assert(shop.stock.tools == 0x2022c && shop.stock.cars == 0x020d2421);
    assert(!marketTool(9500) && !marketTool(9529) && !marketCar(0) && !marketCar(28));
    assert(!strcmp(marketTool(9510)->name, "Brecheisen"));
    assert(!strcmp(marketTool(9527)->name, "Funkger\177t"));
    assert(marketBuy(&shop, &money, 9510, 0) == MARKET_NO_MONEY);
    assert(money == 3 && !marketHas(&shop.owned, 9510));
    assert(marketBuy(&shop, &money, 9502, 0) == MARKET_SOLD_OUT);
    assert(marketBuy(&shop, &money, 9602, 0) == MARKET_INVALID);
    uint32_t rng = 0x9e3779b9UL;
    assert(marketSellTool(&shop, &money, 9501, &rng) == MARKET_INVALID);
    assert(marketSellTool(&shop, &money, 9525, &rng) == MARKET_INVALID);
    assert(rng == 0x9e3779b9UL);
    money += 15; // Briggs's reward. His Fiat is a gift, the crowbar isn't.
    marketSet(&shop.owned, 15, 1);
    assert(marketBuy(&shop, &money, 9510, 0) == MARKET_OK && money == 12);
    assert(marketHas(&shop.stock, 9510) && marketHas(&shop.owned, 9510));
    assert(marketBuy(&shop, &money, 9510, 0) == MARKET_SOLD_OUT);
    assert(marketToolOffer(9518, rng) == 19);
    assert(marketSellTool(&shop, &money, 9510, &rng) == MARKET_OK && money == 18);
    assert(rng == 0xe02e553eUL && marketToolOffer(9518, rng) == 18);
    assert(marketSellTool(&shop, &money, 9510, &rng) == MARKET_NOT_OWNED);
    assert(rng == 0xe02e553eUL);
    MarketShop battery = shop;
    marketSet(&battery.owned, 9518, 1);
    uint32_t paid = 0;
    uint16_t preview = marketToolOffer(9518, rng);
    assert(marketSellTool(&battery, &paid, 9518, &rng) == MARKET_OK);
    assert(paid == preview && rng == 0x0183a8b5UL);
    // The quote consumes its draws once. Settlement is optional and cannot
    // pay twice; the zero-value punch card only evaluates max's first test.
    uint32_t seed = 0x9e3779b9UL;
    assert(!marketQuoteTool(9501, &seed) && seed == 0x9e3779b9UL);
    assert(marketQuoteTool(9518, &seed) == 19 && seed == 0xe02e553eUL);
    uint16_t quote = marketQuoteTool(9518, &seed);
    assert(quote == 18 && seed == 0x0183a8b5UL);
    assert(marketSellQuotedTool(&battery, &paid, 9525, quote) == MARKET_INVALID);
    assert(marketSellQuotedTool(&battery, &paid, 15, quote) == MARKET_INVALID);
    marketSet(&battery.owned, 9518, 1);
    assert(marketSellQuotedTool(&battery, &paid, 9518, quote) == MARKET_OK);
    assert(marketSellQuotedTool(&battery, &paid, 9518, quote) == MARKET_NOT_OWNED);
    assert(paid == 36 && marketQuoteTool(9528, &seed) == 1 && seed == 0xe6336d1fUL);

    // tcGetCarPrice, tcGetCarTraderOffer with Marc's initial Known = 60.
    const MarketCar *fiat = marketCar(15);
    uint8_t known = marketPerson(MARKET_MARC)->known;
    assert(fiat->year == 1940 && fiat->seats == 2 && fiat->capacity == 2250000);
    assert(marketCarPrice(15, fiat->state) == 530 && marketCarOffer(15, fiat->state, known) == 421);
    assert(marketCarPrice(10, 220) == 10350 && marketCarOffer(10, 220, known) == 8228);
    assert(marketCarPrice(23, 102) == 100 && marketCarOffer(23, 102, known) == 79);
    for (unsigned id = MARKET_CAR; id < MARKET_CAR + MARKET_CARS; ++id)
        for (int state = 0; state < 256; ++state)
        {
            // dataappl.h: minimum £100, then Round truncates to tens.
            int base = marketCar(id)->value * state / 255;
            int price = base < 100 ? 100 : base / 10 * 10;
            assert(marketCarPrice(id, state) == price);
            int reduced = price - price / 4;
            for (int sympathy = 0; sympathy < 256; ++sympathy)
            {
                int change = (30 * (126 + sympathy / 2) - 30 * 128) / 127;
                assert(marketCarOffer(id, state, sympathy) == reduced + reduced * change / 100);
            }
        }
    assert(marketSellCar(&shop, &money, 15, fiat->state, known) == MARKET_OK && money == 439);
    assert(!marketHas(&shop.owned, 15) && marketHas(&shop.stock, 15));
    assert(marketBuy(&shop, &money, 15, fiat->state) == MARKET_NO_MONEY);
    assert(marketDeadlock(&shop, NULL, 260, 14)); // strict > cheapest car
    assert(!marketDeadlock(&shop, NULL, 260, 15));
    money = 260;
    assert(marketBuy(&shop, &money, 14, marketCar(14)->state) == MARKET_OK && money == 0);
    assert(marketHas(&shop.owned, 14) && !marketHas(&shop.stock, 14));
    assert(!marketDeadlock(&shop, NULL, 0, 0));
    marketRestock(&shop, 1);
    assert(marketHas(&shop.stock, 9502) && marketHas(&shop.stock, 23));
    assert(!marketHas(&shop.stock, 14) && !marketHas(&shop.stock, 10));
    for (unsigned i = 2; i <= 7; ++i) marketRestock(&shop, i);
    assert(marketHas(&shop.stock, 10) && marketHas(&shop.stock, 9527));
    assert(!marketHas(&shop.stock, 9528) && !marketHas(&shop.stock, 3));
}

static void recruitment(void)
{
    MarketContacts contacts;
    marketInitContacts(&contacts);
    MarketContact *paul = marketContact(&contacts, 9802);
    MarketContact *marc = marketContact(&contacts, MARKET_MARC);
    assert(!marketContact(&contacts, 9859) && !marketRecruit(&contacts, 9805, 1));
    assert(marketMattShare(&contacts) == 100 && !contacts.jobOffers);
    assert(contacts.people[0].capability == 141 && paul->capability == 181); // no combat
    // SDL tcGetPersOffer, Paul O Conner, 2/3/4 people including Matt.
    assert(marketShare(&contacts, 9802, 2) == 70 && marketShare(&contacts, 9802, 3) == 46);
    assert(marketShare(&contacts, 9802, 4) == 34 && !marketShare(&contacts, 9802, 5));
    assert(marketRecruit(&contacts, 9802, 0) && paul->known == 44);
    assert(paul->flags == (MARKET_JOB | MARKET_KNOWS) && contacts.jobOffers == 1);
    assert(marketRecruit(&contacts, 9802, 1) && !marketRecruit(&contacts, 9802, 1));
    assert(paul->flags == (MARKET_JOIN | MARKET_FILE | MARKET_KNOWS));
    assert(contacts.jobOffers == 2 && contacts.popularity == 70);
    assert(marketRecruit(&contacts, MARKET_MARC, 1) && marketMattShare(&contacts) == 100);
    marc->flags |= MARKET_CREW;
    assert(marketMattShare(&contacts) == 10);
    paul->flags |= MARKET_CREW;
    assert(marketMattShare(&contacts) == 1); // sum of accomplice shares capped at 99
    marketForgetCrew(&contacts);
    assert(paul->flags == (MARKET_KNOWS | MARKET_FILE | MARKET_JOB));
    assert(marketMattShare(&contacts) == 100);
}

static void dealers(void)
{
    MarketContacts contacts;
    MarketWallet wallet = {12, 0, 0};
    marketInitContacts(&contacts);
    MarketContact *maloya = marketContact(&contacts, MARKET_MALOYA);
    MarketContact *pooly = marketContact(&contacts, MARKET_POOLY);
    MarketContact *parker = marketContact(&contacts, MARKET_PARKER);
    assert(!marketDealer(147) && marketDealer(53)->person == MARKET_MALOYA);
    assert(maloya->known == 30 && pooly->known == 30 && parker->known == 60);
    assert(!marketLoot(9649) && !strcmp(marketLoot(9602)->name, "Geld"));
    assert(!strcmp(marketLoot(9633)->name, "Die Kronjuwelen"));
    assert(marketLoot(9622)->volume == 70000);

    uint32_t cash = 190;
    MarketQuote quote = marketQuote(&contacts, 52, 2, 27); // Parker refuses cash
    assert(!quote.rate && !marketSellLoot(&contacts, &wallet, quote, 9602, &cash, 100));
    assert(cash == 190 && wallet.money == 12);
    assert(marketQuote(&contacts, 53, 2, 0).rate == 207);
    assert(marketQuote(&contacts, 53, 2, 55).rate == 255);
    quote = marketQuote(&contacts, 53, 2, 27);
    assert(quote.rate == 236 && marketLootOffer(cash, quote.rate) == 175);
    assert(!marketSellLoot(&contacts, &wallet, quote, 9601, &cash, 100));
    assert(marketSellLoot(&contacts, &wallet, quote, 9602, &cash, 100));
    assert(!cash && wallet.money == 187 && wallet.stolen == 175 && wallet.myStolen == 175);
    assert(maloya->known == 31 && pooly->known == 29 && parker->known == 59);
    assert(!marketSellLoot(&contacts, &wallet, quote, 9602, &cash, 100));

    uint32_t jewels = 255, crown = 255;
    quote = marketQuote(&contacts, 54, 3, 27);
    assert(quote.rate == 236 && marketPayout(236, 25) == 59);
    assert(marketSellLoot(&contacts, &wallet, quote, 9633, &crown, 25));
    assert(pooly->known == 39 && marketQuote(&contacts, 54, 3, 27).rate == 235);
    assert(marketSellLoot(&contacts, &wallet, quote, 9603, &jewels, 25)); // same category quote
    assert(wallet.money == 305 && wallet.stolen == 647 && wallet.myStolen == 293);
    assert(pooly->known == 40 && maloya->known == 20 && parker->known == 48);
    pooly->known = 252;
    parker->known = 2;
    crown = 1;
    quote = marketQuote(&contacts, 54, 3, 27);
    assert(quote.rate == 199 && marketSellLoot(&contacts, &wallet, quote, 9633, &crown, 1));
    assert(pooly->known == 255 && parker->known == 0 && wallet.money == 306);
    assert(marketLootOffer(UINT32_MAX, 255) == UINT32_MAX);
}

static void dealerBounds(void)
{
    MarketContacts contacts;
    marketInitContacts(&contacts);
    MarketVisit visit;
    MarketWallet wallet = {0};
    uint32_t loot[MARKET_LOOTS];
    for (unsigned i = 0; i < MARKET_LOOTS; ++i) {
        assert(marketLoot(MARKET_LOOT + i)->type < MARKET_TYPES);
        loot[i] = 255;
    }
    uint32_t rng = 1;
    assert(marketVisit(&visit, marketDealer(53), loot, &rng) == MARKET_LOOTS);
    assert(!marketVisitQuote(&visit, &contacts, MARKET_LOOTS).rate);
    assert(!marketQuote(&contacts, 53, MARKET_TYPES, 0).rate);

    // The vase is the sole item in the last category. A bogus quote must
    // leave it available for the real offer.
    unsigned index = visit.ids[MARKET_LOOTS - 1];
    assert(index == 9);
    MarketQuote q = {53, MARKET_TYPES, 255};
    assert(!marketSellLoot(&contacts, &wallet, q, 9609, &loot[index], 100));
    assert(loot[index] == 255 && !wallet.money && !wallet.stolen && !wallet.myStolen);
    q = marketVisitQuote(&visit, &contacts, index);
    assert(q.type == MARKET_TYPES - 1 && q.rate);
    assert(marketSellLoot(&contacts, &wallet, q, 9609, &loot[index], 100));
    assert(!loot[index] && wallet.money == q.rate);
}

static void visits(void)
{
    MarketContacts contacts;
    marketInitContacts(&contacts);
    MarketContact *maloya = marketContact(&contacts, MARKET_MALOYA);
    MarketContact *pooly = marketContact(&contacts, MARKET_POOLY);
    MarketContact *parker = marketContact(&contacts, MARKET_PARKER);
    maloya->known = 31;
    pooly->known = 29;
    parker->known = 59;
    MarketVisit visit;
    uint32_t loot[MARKET_LOOTS] = {[2] = 128};
    // Tante Emma checkpoint. Reopening from the same state repeats the draw;
    // declining and visiting again advances it. SDL tcDealerOffer with draws
    // 1 and 38 out of 56 offered £104 and £124 for the same £128.
    uint32_t rng;
    for (unsigned i = 0; i < 2; ++i) {
        rng = 302; // controlled sequence matching the two SDL draws
        assert(marketVisit(&visit, marketDealer(53), loot, &rng) == 1);
        MarketQuote q = marketVisitQuote(&visit, &contacts, visit.ids[0]);
        assert(q.rate == 208 && marketLootOffer(loot[2], q.rate) == 104);
        assert(marketPayout(104, 62) == 64);
    }
    assert(marketVisit(&visit, marketDealer(53), loot, &rng) == 1);
    assert(rng == 0xb10d69b9UL);
    MarketQuote q = marketVisitQuote(&visit, &contacts, 2);
    assert(q.rate == 248 && marketLootOffer(loot[2], q.rate) == 124);
    assert(marketPayout(124, 62) == 76 && maloya->known == 31);

    // Original Profi SDL tcDealerOffer(Pooly, 1), accepting every offer
    // with MattsPart=63. CalcRandomNr returns 6/46, 10/56, 14/20, 0/1,
    // 25/28. Historical art is refused but still consumes the fourth draw.
    uint32_t mixed[MARKET_LOOTS] = {
        [2] = 440, [3] = 255, [34] = 320, [4] = 255, [11] = 10, [7] = 1000, [8] = 20000
    };
    const uint8_t order[] = {2, 3, 34, 4, 11, 7, 8};
    const uint16_t offers[] = {303, 218, 273, 89, 3, 0, 10117};
    MarketWallet wallet = {129, 190, 117};
    rng = 2957668; // controlled sequence matching the five SDL draws
    assert(marketVisit(&visit, marketDealer(54), mixed, &rng) == 7);
    assert(rng == 0xe9ee8955UL);
    for (unsigned i = 0; i < sizeof(order); ++i) {
        uint8_t index = visit.ids[i];
        assert(index == order[i]);
        q = marketVisitQuote(&visit, &contacts, index);
        assert(marketLootOffer(mixed[index], q.rate) == offers[i]);
        assert(marketSellLoot(&contacts, &wallet, q, MARKET_LOOT + index, &mixed[index], 63) ==
               (offers[i] != 0));
        assert(mixed[index] == (index == 7 ? 1000 : 0));
    }
    assert(wallet.money == 7057 && wallet.stolen == 11193 && wallet.myStolen == 7045);
    assert(maloya->known == 7 && pooly->known == 53 && parker->known == 35);
    // Browsing back to a previously displayed category must not reroll it.
    assert(marketVisitQuote(&visit, &contacts, 3).rate == 218);
    assert(marketVisitQuote(&visit, &contacts, 34).rate == 218);
    assert(!marketVisitQuote(&visit, &contacts, 7).rate);
    loot[2] = 0;
    assert(!marketVisit(&visit, marketDealer(53), loot, &rng));
    assert(rng == 0xe9ee8955UL);
    assert(!marketVisitQuote(&visit, &contacts, 3).rate);
}

int main(void)
{
    shops();
    recruitment();
    dealers();
    dealerBounds();
    visits();
    puts("Market: shops, recruitment and dealer visits passed");
    return 0;
}
