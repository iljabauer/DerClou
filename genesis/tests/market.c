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
    assert(marketSellTool(&shop, &money, 9501, 0) == MARKET_INVALID);
    assert(marketSellTool(&shop, &money, 9525, 0) == MARKET_INVALID);
    money += 15; // Briggs's reward. His Fiat is a gift, the crowbar isn't.
    marketSet(&shop.owned, 15, 1);
    assert(marketBuy(&shop, &money, 9510, 0) == MARKET_OK && money == 12);
    assert(marketHas(&shop.stock, 9510) && marketHas(&shop.owned, 9510));
    assert(marketBuy(&shop, &money, 9510, 0) == MARKET_SOLD_OUT);
    assert(marketSellTool(&shop, &money, 9510, 0) == MARKET_OK && money == 18);
    assert(marketSellTool(&shop, &money, 9510, 0) == MARKET_NOT_OWNED);
    assert(marketToolOffer(9518, 0) == 18 && marketToolOffer(9518, 9) == 19);

    // tcGetCarPrice, tcGetCarTraderOffer with Marc's initial Known = 60.
    const MarketCar *fiat = marketCar(15);
    uint8_t known = marketPerson(MARKET_MARC)->known;
    assert(fiat->year == 1940 && fiat->seats == 2 && fiat->capacity == 2250000);
    assert(marketCarPrice(15, fiat->state) == 530 && marketCarOffer(15, fiat->state, known) == 421);
    assert(marketCarPrice(10, 220) == 10350 && marketCarOffer(10, 220, known) == 8228);
    assert(marketCarPrice(23, 102) == 100 && marketCarOffer(23, 102, known) == 79);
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

int main(void)
{
    shops();
    recruitment();
    dealers();
    puts("Market: shops, recruitment and dealers passed");
    return 0;
}
