#include "panel.h"
#include "password_reject.h"
#include "residents.h"
#include <stdio.h>
#include <stdlib.h>

#include "password_pages.h"

static unsigned roundTrip(const Campaign *c, Campaign *restored)
{
    char code[PASSWORD_MAX+1], again[PASSWORD_MAX+1];
    unsigned n = passwordEncode(c, code);
    assert(n && n == strlen(code) && n <= PASSWORD_MAX);
    memset(restored, 0xff, sizeof *restored);
    assert(passwordDecode(code, restored) && residentsValid(restored));
    assert(!memcmp(c->placements, restored->placements, sizeof c->placements));
    assert(!memcmp(c->residents, restored->residents, sizeof c->residents));
    assert(!memcmp(c->cars, restored->cars, sizeof c->cars));
    assert(!memcmp(c->recognition, restored->recognition, sizeof c->recognition));
    assert(!memcmp(c->carStrike, restored->carStrike, sizeof c->carStrike));
    assert(!memcmp(c->skills, restored->skills, sizeof c->skills));
    assert(!memcmp(c->met, restored->met, sizeof c->met));
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        assert(c->contacts.people[i].capability == restored->contacts.people[i].capability);
        assert(c->contacts.people[i].flags == restored->contacts.people[i].flags);
        assert(c->contacts.people[i].known == restored->contacts.people[i].known);
    }
    assert(c->rng && c->rng == restored->rng);
    assert(passwordEncode(restored, again) == n && !strcmp(again, code));
    return n;
}

static void factoryCars(const Campaign *c)
{
    for (unsigned i = 0; i < MARKET_CARS; ++i)
    {
        const MarketCar *base = marketCar(MARKET_CAR+i);
        const CampaignCar *car = &c->cars[i];
        assert(base && base->color < 10 && car->state == base->state && car->motor == base->motor &&
               car->body == base->body && car->tyres == base->tyres && car->color == base->color);
    }
}

// Fixed codes from portable play through the German Profi opening. Decode
// the first one before any encode. The second room visit is still in progress.
static void kiosk(Campaign *c, const char *code, unsigned minute, unsigned money,
                  uint32_t rng, const uint8_t *extra)
{
    static const uint8_t walk[] = {85,82,77,86,91,8,77,92,9,77,71,120,177};
    NarrativeHistory visits = {0};
    for (unsigned i = 0; i < sizeof walk; ++i) narrativeRecord(&visits, (uint32_t)walk[i] << 18);
    for (; extra && *extra; ++extra) narrativeRecord(&visits, (uint32_t)*extra << 18);
    memset(c, 0xff, sizeof *c);
    assert(passwordDecode(code, c) && residentsValid(c));
    assert(c->day == 712878 && c->minute == minute && c->rng == rng && c->room == 2);
    assert(c->wallet.money == money && !c->wallet.stolen && !c->wallet.myStolen && c->share == 100);
    assert(!c->burglaries && !c->milestone && !campaignPending(c) && !c->ending && !c->phase);
    assert(!memcmp(&c->history, &visits, sizeof visits));
    assert(c->choices.briggs == 1 && !c->choices.pooly && !c->choices.sailor && !c->choices.kioskDealer);
    assert(marketContact(&c->contacts, MARKET_POOLY)->flags & MARKET_KNOWS);
    assert(c->buildings[0].has && !c->buildings[0].completed &&
           c->buildings[0].exactlyness == 255 && c->buildings[0].strike == 5);
    assert(campaignTaxi(c, LONDON_KIOSK) && !campaignTaxi(c, LONDON_TRAIN));
    assert(narrativeEligible(&c->history, NARRATIVE_FREE_RIDE, LONDON_TAXI) ==
           !narrativeCount(&visits, NARRATIVE_FREE_RIDE));
    char again[PASSWORD_MAX+1];
    assert(passwordEncode(c, again) == strlen(code) && !strcmp(again, code));
}

static void organization(void)
{
    static const char walk[] =
        "GAGTMMTFLFABAAESEVEVMN6FKX2SAAYUAUNSAAAZABNJSLEX3BJJUWU8GEVFLMF3WQXW6K7KV2E4";
    static const uint8_t places[MARKET_PEOPLE-1] =
        {43,144,161,18,164,188,98,76,170,89,115,71,86,156,79,83,60};
    Campaign c, restored;
    kiosk(&c, walk, 722, 18, 0xa2b5c4aa, NULL);
    assert(!memcmp(c.placements, places, sizeof places));
    assert(c.choices.hotel == 1 && c.choices.name == 2 && !c.identityCard && !c.contacts.jobOffers);
    assert(marketHas(&c.shop.owned, 15) && c.shop.owned.tools == marketInitial.owned.tools);
    assert(campaignCheck(&c, 509000, 15, 0) == CAMPAIGN_NO_DRIVER);
    // CRC-correct edits with an empty completed mask. The 12:02 code
    // carries the meeting in its defaults, so clearing bit 12 loses it.
    reject(&c, walk, 12, 1, 0);
    reject(&c, walk, 56, 2, 2); // sailor before first job
    reject(&c, walk, 58, 2, 2); // refusal without monastery
    reject(&c, walk, 60, 2, 2); // ring despite acceptance
    reject(&c, walk, 62, 2, 1); // reply to silent Pooly call
    reject(&c, walk, 70, 2, 1); // kiosk payout before first job
    reject(&c, walk, 72, 2, 1); // no key
    reject(&c, walk, 118, 8, 63); // replace Pooly with Fahndung
    reject(&c, walk, 118, 8, 64); // or the first milestone
    char code[PASSWORD_MAX+1];
    assert(campaignScene(&c, NARRATIVE_FREE_RIDE, LONDON_TAXI, 0) == LONDON_TAXI && c.minute == 732);
    assert(marketContact(&c.contacts, 9821)->flags & MARKET_KNOWS);
    roundTrip(&c, &restored);
    assert(campaignScene(&restored, NARRATIVE_FREE_RIDE, LONDON_TAXI, 0) == LONDON_NONE);
    c.buildings[0].has = 0;
    assert(!passwordEncode(&c, code));
    campaignInit(&c);
    c.choices.briggs = 1;
    assert(!passwordEncode(&c, code));

    // First scheduled Postzug report, reached on foot from Victoria.
    static const char watch[] =
        "GAHJ4A3AFFABAAESEVEVMN6KLPQFRSAAGJSEVEAAAF2A6JSBFNJSLKJFGVCJWEYXRKFL24JBFA76MF332RAGS";
    kiosk(&c, watch, 802, 18, 0xd1a06405, (const uint8_t[]){194,82,0});
    const CampaignBuilding *train = campaignBuilding(&c, 509105);
    assert(train->has && train->exactlyness == 16 && train->strike == 9 && !train->completed);
    reject(&c, watch, 221, 5, 0); // override kiosk knowledge with the train's 16

    // Talk to Frank before the hotel, then buy four tools at Mary's.
    kiosk(&c, "GAEUTLSMKFABAAESESJSPE3E47G4KZK2LVMTAABVGAG3ABWCECDFKF2A"
              "KY6FKCCZTBNJSK7TXRJKLLTJE2T7ESQXFU666HSPL",
          819, 3, 0x25154169, (const uint8_t[]){77,81,14,80,12,80,14,0});
    assert(c.contacts.jobOffers == 1 && c.contacts.popularity == 65);
    MarketContact *frank = marketContact(&c.contacts, MARKET_MALOYA);
    assert(frank->flags == (MARKET_JOIN | MARKET_FILE | MARKET_KNOWS));
    assert(marketHas(&c.shop.owned, 9510) && marketHas(&c.shop.owned, 9503) &&
           marketHas(&c.shop.owned, 9504) && marketHas(&c.shop.owned, 9506));
    assert(campaignCheck(&c, 509000, 15, MARKET_MALOYA) == CAMPAIGN_READY);
    frank->flags |= MARKET_CREW;
    assert(roundTrip(&c, &restored) == 97 && marketMattShare(&restored.contacts) == 10);
    campaignAdvance(&restored, 443);
    assert(restored.minute == 1262 && restored.rng == 0x93d21a1e &&
           !memcmp(&restored.history, &c.history, sizeof c.history));

    // Same basket after Gludo's badge and Danner's £20, with a paid key.
    kiosk(&c, "GAH8PHBPDJJTAAESASESJSP2AAYNUPRAADKY4P4QCQXVYV2XGZCAAD42"
              "BXUAAUBBUWU6AFBDCWTBL2SX6JMCECQZXGLCMLYWUXD4YMVJ8QE8W25L",
          982, 13, 0xfcd385a3, (const uint8_t[]){86,77,81,14,80,88,80,14,87,4,14,77,77,14,80,12,80,14,0});
    assert(c.identityCard && c.choices.hotel == 2 && !c.choices.name &&
           c.choices.gludo == 4 && c.choices.danner == 1 && !campaignResident(&c, 9817));
    assert(!c.contacts.jobOffers && c.shop.owned.tools == restored.shop.owned.tools);

    // The gift can be sold without a replacement. A garage detour before
    // trading it for the 1936 Topolino retains the sold car's V4 changes.
    kiosk(&c, "GAGK7EGS8FABAAESBEBEDKGBGKGZKZK2LVMTAAB3NSDP5EAGSJAC6BG5"
              "SXEJMCECQLCSU4XUNJ8UFHA7LMF332RAXH",
          918, 439, 0x93d21a1e, (const uint8_t[]){77,81,14,4,65,4,14,0});
    assert(!c.shop.owned.cars && marketHas(&c.shop.stock, 15));
    kiosk(&c, "JAHN5RPXGFABAAESBEBEDKF7GBGKGZKZK2LVMTAACE2LU3ABWCAFWZAK"
              "Y6FKCC2TAWC4X8SXAMNSXPGERKCVSP3XPHB6ZFAWCGMQAQ6",
          1100, 169, 0xd9b7b6a6, (const uint8_t[]){77,81,14,4,64,65,4,14,0});
    assert(marketHas(&c.shop.stock, 15) && !marketHas(&c.shop.owned, 15) && !marketHas(&c.shop.stock, 14));
    assert(c.cars[14].tyres == 91 && c.cars[14].color == 8);
    assert(campaignCheck(&c, 509000, 14, MARKET_MALOYA) == CAMPAIGN_READY);
    puts("Kiosk: walk, train, hiring, purchases, paid key, sale and garage restore");
}

// Each old version in a row must lead to the same V3, even when V1 did
// not record the Briggs answer used to choose its compression defaults.
static void migrations(void)
{
    static const uint8_t initial[MARKET_PEOPLE-1] = {115,42,71,164,161,75,86,91,156,79,83,60};
    static const uint8_t late[MARKET_PEOPLE-1] = {172,85,81,115,42,71,164,161,75,86,91,156,60};
    FILE *f = fopen("genesis/tests/reference/passwords.tsv", "r");
    char line[3*PASSWORD_MAX+64], code[PASSWORD_MAX+1];
    assert(f && fgets(line, sizeof line, f));
    assert(!strncmp(line, "fixture\tV1\tV2\tV3", 16));
    unsigned v1 = 0, v2 = 0;
    while (fgets(line, sizeof line, f))
    {
        line[strcspn(line, "\r\n")] = 0;
        char *fields[4] = {line};
        for (unsigned i = 1; i < 4; ++i)
        {
            char *tab = strchr(fields[i-1], '\t');
            assert(tab);
            *tab = 0;
            fields[i] = tab + 1;
        }
        v1 += !!*fields[1];
        ++v2;
        for (unsigned i = *fields[1] ? 1 : 2; i <= 3; ++i)
        {
            Campaign c;
            assert(*fields[i] && passwordDecode(fields[i], &c) && residentsValid(&c));
            factoryCars(&c);
            assert(!memcmp(c.skills, (uint8_t[CAMPAIGN_SKILLS]){0}, sizeof c.skills));
            assert((unsigned)(strchr(passwordAlphabet, fields[i][0]) - passwordAlphabet) / 2 == i);
            assert(passwordEncode(&c, code) && !strcmp(code, fields[3]));
            assert(!memcmp(c.placements, c.milestone == 9 ? late : initial, sizeof c.placements));
            if (i == 1) assert(c.rng == CAMPAIGN_INITIAL_RNG);
            if (!strcmp(fields[0], "late")) assert(c.rng == 0x81234567UL && c.history.count[53] == 513);
            if (!strcmp(fields[0], "lookout")) assert(c.rng == 0x8c2);
        }
    }
    assert(feof(f) && v1 >= 8 && v2 >= 14);
    fclose(f);
    printf("V3: %u V1 and %u V2 migrations, exact reentry\n", v1, v2);
}

static void malformed(void)
{
    Campaign c, live;
    campaignInit(&c);
    campaignInit(&live);
    campaignAdvance(&live, 1000);
    char code[PASSWORD_MAX+1];
    // Swap only the first two relations. With a fresh campaign the V2
    // fields take 143 bits, then a change bit, six count bits and 12 bytes.
    unsigned a = c.placements[0], b = c.placements[1];
    assert(a == 115 && b == 42 && c.placements[11] && !c.placements[12]);
    c.placements[0] = b;
    c.placements[1] = a;
    assert(passwordEncode(&c, code) == 52);
    assert(!strcmp(code, "GACRDQ8P3AAAAAAAACD6APUAAAAACNFK3WRKFBKPMFZHCRLN8ANF"));
    reject(&live, code, 143, 1, 0); // unexpected whole symbols
    reject(&live, code, 144, 6, 58);
    reject(&live, code, 144, 6, 13); // truncated token
    reject(&live, code, 150, 8, 0);
    reject(&live, code, 150, 8, 215);
    reject(&live, code, 150, 8, a);
    reject(&live, code, 150, 8, 112); // same person as 115 in another place
    reject(&live, code, 150, 8, 1); // missing a required initial person
    reject(&live, code, 150, 16, (a << 8) | b); // redundant explicit defaults
    reject(&live, code, 238, 8, 0); // zero inside count, even in last position
    reject(&live, code, 246, 1, 1); // padding
    assert(passwordDecode(code, &live) && !memcmp(c.placements, live.placements, sizeof c.placements));
    c.placements[0] = 0;
    assert(!passwordEncode(&c, code)); // gap
    c.placements[0] = 255;
    assert(!passwordEncode(&c, code));
    c.placements[0] = a;
    assert(!passwordEncode(&c, code));
    c.placements[0] = b;
    c.placements[11] = 0;
    assert(!passwordEncode(&c, code)); // missing initial person
}

static void ordered(void)
{
    Campaign c, restored;
    campaignInit(&c);
    unsigned count = 0;
    for (unsigned id = MARKET_MATT+1; id < MARKET_MATT+MARKET_PEOPLE; ++id)
        for (unsigned loc = 0; loc < LONDON_COUNT; ++loc)
            if (residentsPlace(&c, id, loc))
            {
                roundTrip(&c, &restored);
                assert(residentsLocation(&restored, id) == loc);
                ++count;
            }
    assert(count == 214);
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        assert(residentsPlace(&c, MARKET_MATT+i, LONDON_WALRUS));
    assert(residentsPlace(&c, MARKET_MATT+1, LONDON_WALRUS));
    unsigned n = roundTrip(&c, &restored);
    uint16_t ids[MARKET_PEOPLE-1];
    assert(residentsHere(&restored, LONDON_WALRUS, ids, MARKET_PEOPLE-1) == MARKET_PEOPLE-1);
    assert(ids[0] == MARKET_MATT+1);
    for (unsigned i = 1; i < MARKET_PEOPLE-1; ++i)
        assert(ids[i] == MARKET_MATT+MARKET_PEOPLE-i);
    for (unsigned i = 0; i < 512; ++i)
    {
        campaignAdvance(&c, i);
        campaignAdvance(&restored, i);
        assert(c.rng == restored.rng && !memcmp(c.placements, restored.placements, sizeof c.placements));
    }
    printf("V3: %u placements, full Talk order (%u characters), 512 advances\n", count, n);
}

static void vehicles(void)
{
    Campaign c, live;
    campaignInit(&c);
    factoryCars(&c);
    MarketCar car;
    assert(!campaignCar(&c, 0, &car) && !campaignCar(NULL, MARKET_CAR+MARKET_CARS, &car));
    assert(!campaignCar(&c, MARKET_CAR, NULL));
    // The Jaguar's original State (220) differs from its parts' mean (210).
    assert(campaignCar(&c, 10, &car) && car.state == 220 && car.motor == 210 &&
           car.body == 240 && car.tyres == 180 && car.color == 9);

    char code[PASSWORD_MAX+1];
    CampaignCar jeep = c.cars[0];
    c.cars[0].color = 9;
    assert(passwordEncode(&c, code) == 40);
    assert(!strcmp(code, "JACRDQ8P3AAAAAAAACD6APUAAAAABAJ3PDETWSEE"));
    assert(roundTrip(&c, &live) == 40);
    // 144 bits through placements, then presence, index, four condition
    // bytes, paint, terminator and three padding bits.
    reject(&live, code, 145, 5, MARKET_CARS);
    reject(&live, code, 182, 4, jeep.color); // redundant factory record
    for (unsigned color = 10; color < 16; ++color) reject(&live, code, 182, 4, color);
    reject(&live, code, 186, 1, 1); // truncated second record
    reject(&live, code, 187, 1, 1); // padding
    c.cars[0].color = 10;
    assert(!passwordEncode(&c, code));
    c.cars[0].color = 255;
    assert(!passwordEncode(&c, code));
    c.cars[0] = jeep;
    assert(passwordEncode(&c, code) == 31 && !strcmp(code, "GACRDQ8P3AAAAAAAACD6APUAAAAAASG"));

    for (unsigned color = 0; color < 10; ++color)
    {
        c.cars[0].color = color;
        assert(roundTrip(&c, &live) == (color == jeep.color ? 31 : 40));
    }
    c.cars[0] = jeep;
    // Every condition byte can change on its own, including on the last car.
    CampaignCar *last = &c.cars[MARKET_CARS-1], base = *last;
    last->state ^= 1;
    assert(roundTrip(&c, &live) == 40);
    *last = base;
    last->motor ^= 1;
    assert(roundTrip(&c, &live) == 40);
    *last = base;
    last->body ^= 1;
    assert(roundTrip(&c, &live) == 40);
    *last = base;
    last->tyres ^= 1;
    assert(roundTrip(&c, &live) == 40);

    c.cars[0] = (CampaignCar){100, 255, 0, 45, 0};
    assert(marketHas(&c.shop.stock, MARKET_CAR));
    assert(passwordEncode(&c, code) == 48);
    reject(&live, code, 187, 5, 0); // duplicate
    reject(&live, code, 216, 8, base.tyres); // redundant second record
    assert(roundTrip(&c, &live) == 48);
    const MarketCar *rom = marketCar(MARKET_CAR);
    assert(campaignCar(&live, MARKET_CAR, &car) && car.state == 100 && car.motor == 255 &&
           !car.body && car.tyres == 45 && !car.color);
    assert(car.name == rom->name && car.value == rom->value && car.capacity == rom->capacity &&
           car.picture == rom->picture && car.strike == rom->strike && car.seats == rom->seats);
    assert(campaignCar(NULL, MARKET_CAR, &car) && car.state == 70 && car.motor == 90 &&
           car.body == 50 && car.tyres == 70 && car.color == 1);
    printf("V4: factory and modified cars, all ten colors, sparse restore and malformed records\n");
}

#include "police_passwords.h"

static void learning(void)
{
    Campaign c, restored;
    char code[PASSWORD_MAX+2];
    campaignInit(&c);
    campaignLearn(&c, MARKET_MATT, NULL);
    assert(!passwordEncode(&c, code)); // no completed job
    assert(campaignCheckpoint(&c, 2, 0, CAMPAIGN_LONDON, 0, 0));
    campaignLearn(&c, 9802, &(MarketPractice){.uses = {[6] = 1}});
    assert(!passwordEncode(&c, code)); // Matt must be present
    campaignLearn(&c, MARKET_MATT, NULL);
    assert(passwordEncode(&c, code));
    assert(!strcmp(code, "LJJGRDQ8P3AAAAAEAALH6APUAAAAAEAJYXAUGRAEAGJRCSRAG2B6RJ2A"));
    assert(roundTrip(&c, &restored) == strlen(code));
    assert(c.skills[0] == 50 && c.skills[3] == 60 && c.skills[4] == 176 && c.skills[6] == 61);
    assert(c.contacts.people[0].capability == 181 && c.contacts.people[1].capability == 207);
    MarketPerson paul;
    assert(campaignPerson(&restored, 9802, &paul) && paul.ability[6] == 61 &&
           paul.ability[0] == 176 && !paul.ability[5] && paul.health == 210 && paul.panic == 160);
    // 73-bit suffix: count, Matt + four bytes, Paul + three bytes.
    unsigned n = strlen(code)-2, at = 194;
    reject(&restored, code, 0, 4, 4); // no car records in this V5
    reject(&restored, code, at, 5, 0);
    reject(&restored, code, at, 5, 5); // at most four burglars in job one
    reject(&restored, code, at+5, 6, 1); // missing Matt
    reject(&restored, code, at+11, 8, 0); // absent lock gain
    reject(&restored, code, at+11, 8, 55); // valid growth, wrong capability
    reject(&restored, code, at+43, 6, 0); // duplicate
    reject(&restored, code, at+43, 6, 58); // past end
    reject(&restored, code, at+43, 6, 43); // no relations
    reject(&restored, code, at+49, 8, 177); // driving only grows passively
    reject(&restored, code, at+65, 8, 50); // unchanged combat
    reject(&restored, code, at+65, 8, 62); // impossible first gain
    code[n+1] = 0;
    reject(&restored, code, 0, 0, 0); // truncated payload with valid checksum
    Campaign both = restored, copy;
    both.recognition[1] = 255;
    both.carStrike[14] = 90;
    both.cars[14].motor = 110;
    roundTrip(&both, &copy);
    assert(campaignPerson(&copy, 9802, &paul) && paul.knownToPolice == 255 && paul.ability[0] == 176);
    MarketCar fiat;
    assert(campaignCar(&copy, 15, &fiat) && fiat.strike == 90 && fiat.motor == 110);
    campaignKnow(&both, 9802);
    roundTrip(&both, &copy);
    assert(copy.met[0] == 1 && !copy.met[1]);
    assert(campaignPerson(&copy, 9802, &paul) && paul.knownToPolice == 255 && paul.ability[0] == 176);
    assert(campaignCar(&copy, 15, &fiat) && fiat.strike == 90 && fiat.motor == 110);
    c.skills[6] = 0;
    assert(!passwordEncode(&c, code));
    c.skills[6] = 255;
    c.skills[4] = 177;
    ++c.contacts.people[1].capability;
    assert(!passwordEncode(&c, code));
    c = restored;
    c.cars[26].color ^= 1;
    roundTrip(&c, &restored);
    c.contacts.people[0].capability++;
    assert(!passwordEncode(&c, code));
    campaignLearn(&c, 9803, NULL);
    campaignLearn(&c, 9804, NULL);
    --c.contacts.people[0].capability;
    roundTrip(&c, &restored);
    campaignLearn(&c, 9805, NULL);
    assert(!passwordEncode(&c, code));
    puts("V5: sparse skills, changed car, membership, growth, totals and CRC-correct rejections");
}

static void guests(void)
{
    Campaign c, restored;
    char code[PASSWORD_MAX+1];
    campaignInit(&c);
    campaignKnow(&c, MARKET_MATT);
    campaignKnow(&c, MARKET_MATT - 1);
    campaignKnow(&c, MARKET_MATT + MARKET_PEOPLE);
    assert(!c.met[0]);
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
    {
        campaignKnow(&c, MARKET_MATT + i);
        campaignKnow(&c, MARKET_MATT + 1); // no reshuffling
        assert(c.met[0] == i && c.met[i-1] == 1);
        unsigned n = roundTrip(&c, &restored);
        assert(passwordEncode(&c, code) == n && code[0] == 'Q');
        // Fresh state: 142 bits before the selector. Each changed flag
        // costs nine data bits. Count 8 uses 57 index bits, count 9 uses 58.
        unsigned bits = 143 + (i <= 8 ? 7*i + 1 : 58) + 9*i + 1 + 1 + 5 + 11 + 6 + 6*i;
        assert(n == (bits + 4)/5 + 2);
        if (i == 8 || i == 9) reject(&restored, code, 142, 1, i == 8);
        if (i != 2) continue;
        unsigned count = bits - 18;
        reject(&restored, code, count, 6, 0);
        reject(&restored, code, count, 6, 58);
        reject(&restored, code, count+6, 6, 0);   // Matt
        reject(&restored, code, count+6, 6, 58);  // past end
        reject(&restored, code, count+6, 6, 3);   // unknown
        reject(&restored, code, count+12, 6, 2);  // duplicate
        reject(&restored, code, bits, 1, 1);      // padding
        code[n-1] = 0;
        reject(&restored, code, 0, 0, 0);         // truncated with valid CRC
        Campaign bad = c;
        bad.met[0] = 0;
        assert(!passwordEncode(&bad, code));
        bad.met[0] = 1;
        assert(!passwordEncode(&bad, code));
        bad.met[0] = 3;
        assert(!passwordEncode(&bad, code));
        bad.met[0] = 255;
        assert(!passwordEncode(&bad, code));
    }
    // V6 import with unsequenced contacts. Only subsequent introductions
    // enter the ordered prefix, even after another save and restore.
    assert(passwordDecode("GAGTMMTFLFABAAESEVEVMN6FKX2SAAYUAUNSAAAZABNJSLEX3BJJUWU8GEVFLMF3WQXW6K7KV2E4", &c));
    c.carStrike[3] ^= 255;
    assert(passwordEncode(&c, code) && code[0] == 'N' && passwordDecode(code, &c));
    uint8_t old[MARKET_PEOPLE-1], now[MARKET_PEOPLE-1];
    unsigned n = campaignAcquaintances(&c, old);
    assert(!c.met[0] && n >= 2);
    for (unsigned i = 1; i < n; ++i) assert(old[i-1] < old[i]);
    campaignKnow(&c, 9840);
    campaignKnow(&c, MARKET_MARY);
    campaignKnow(&c, MARKET_POOLY);
    roundTrip(&c, &restored);
    assert(campaignAcquaintances(&restored, now) == n+2);
    assert(now[0] == 23 && now[1] == 39 && !memcmp(now+2, old, n));
    puts("V7: 1..57 contacts, sparse/bitmap crossover, partial V6 order and CRC-correct rejections");
}

static void dense(void)
{
    Campaign c, restored;
    assert(campaignCheckpoint(&c, 0x1ff, 0, CAMPAIGN_LAST_JOB, 1, 1));
    c.day = c.rng = UINT32_MAX;
    c.southStarted = 1;
    c.southMinutes = 2399;
    c.southEvents = 15;
    c.wallet = (MarketWallet){UINT32_MAX, UINT32_MAX, UINT32_MAX};
    c.shop.owned = c.shop.stock = (MarketInventory){(1UL << MARKET_TOOLS)-1, (1UL << MARKET_CARS)-1};
    c.taxi[0] ^= 1;
    for (unsigned i = 0; i < MARKET_LOOTS; ++i) c.loot[i] = UINT32_MAX-i;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i) c.history.count[i] = UINT16_MAX;
    for (unsigned i = 0; i < 28; ++i) c.buildings[i].strike = 254;
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        c.contacts.people[i] = (MarketContact){1531, 254, 31};
        c.residents[i/8] ^= 1u << (i%8);
        if (i) assert(residentsPlace(&c, MARKET_MATT+i, RESIDENT_NIRVANA));
    }
    unsigned n = roundTrip(&c, &restored);
    assert(n == 1652 && !memcmp(c.taxi, restored.taxi, sizeof c.taxi));
    printf("V3: dense synthetic checkpoint %u/1680 characters\n", n);
    for (unsigned i = 0; i < MARKET_CARS; ++i)
        c.cars[i] = (CampaignCar){255-i, i, 0, 255, i%10};
    n = roundTrip(&c, &restored);
    assert(n == 1879);
    printf("V4: dense synthetic checkpoint %u/1960 characters\n", n);
    // Pack the largest profiles first, exercising both index and bitmap forms.
    unsigned count = 0, values = 0;
    for (unsigned size = 7; size; --size)
        for (unsigned i = 0; i < MARKET_PEOPLE && count < 28; ++i)
        {
            unsigned skills = 0;
            const MarketPerson *p = marketPerson(MARKET_MATT+i);
            for (unsigned k = 0; k < 7; ++k) skills += p->ability[k] != 0;
            if (size != skills) continue;
            campaignLearn(&c, MARKET_MATT+i, NULL);
            ++count;
            values += skills;
            if (count == 9 || count == 10) roundTrip(&c, &restored);
        }
    assert(count == 28 && values == 83 && c.skills[0]);
    n = roundTrip(&c, &restored);
    assert(n == 2022);
    assert(n + (11+9*(MARKET_PEOPLE+MARKET_CARS)+4)/5 <= PASSWORD_MAX);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) == n);
    // Locate the dense suffix without assuming a fixed amount of padding.
    unsigned at = 5*(n-2) - (5 + MARKET_PEOPLE + values*8);
    for (unsigned pad = 0;; ++pad, --at)
    {
        assert(pad < 5);
        unsigned bits = 0;
        for (unsigned k = at; k < at+5; ++k)
        {
            unsigned x = strchr(passwordAlphabet, code[k/5]) - passwordAlphabet;
            bits = 2*bits + ((x >> (4-k%5)) & 1);
        }
        if (bits == count) break;
    }
    reject(&restored, code, at, 5, 27); // bitmap selects more than declared
    reject(&restored, code, at, 5, 29); // more than nine four-person jobs allow
    reject(&restored, code, at+5, 1, 0); // Matt missing from bitmap
    reject(&restored, code, 0, 4, 4); // V4 retains its original length limit
    printf("V5: dense %u people / %u values, %u/%u characters before D-7\n", count, values, n, PASSWORD_MAX);
    densePolice(&c, &restored);
    // Largest V7: all 58 contact overrides, 57 acquaintances, 28 trained
    // profiles, 58 recognition and 27 strike overrides, all cars changed.
    for (unsigned i = 0; i < sizeof c.met; ++i) c.met[i] = sizeof c.met - i;
    n = roundTrip(&c, &restored);
    assert(n == 2177 && passwordEncode(&c, code) == n && code[0] == 'R');
    printf("V7: dense with all 57 acquaintances %u/%u characters\n", n, PASSWORD_MAX);
    pages(&c, code);
}

int main(void)
{
    organization();
    migrations();
    malformed();
    ordered();
    vehicles();
    learning();
    policeCodes();
    guests();
    dense();
    return 0;
}
