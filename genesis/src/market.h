#ifndef CLOU_MARKET_H
#define CLOU_MARKET_H

#include <stdint.h>

// Profidisk TCMAIN object numbers. Iterate [FIRST, FIRST + COUNT).
enum {
    MARKET_CAR = 1, MARKET_CARS = 27, MARKET_TOOL = 9501, MARKET_TOOLS = 28,
    MARKET_LOOT = 9600, MARKET_LOOTS = 49, MARKET_TYPES = 10,
    MARKET_MATT = 9801, MARKET_PEOPLE = 58, MARKET_MARY = 9824, MARKET_MARC = 9832,
    MARKET_MALOYA = 9814, MARKET_POOLY = 9825, MARKET_PARKER = 9820, MARKET_DEALERS = 3
};

// Immutable ROM. Names use panel.h's MENU.FNT encoding. Invalid IDs return null.
typedef struct {
    const char *name;
    uint16_t seconds; // Relation_break base time, before planner adjustments
} MarketToolUse;

typedef struct {
    const char *name;
    uint16_t value;
    uint8_t picture, danger, volume, effect;
    uint16_t required[2]; // alternative tool IDs, zero if absent
    uint8_t minimum, useCount;
    const char *ability; // null if no skill required
    const MarketToolUse *uses;
} MarketTool;

typedef struct {
    const char *name;
    uint32_t capacity;
    uint16_t value, year;
    uint8_t picture, country, color, strike, power, speed, state, motor, body, tyres, seats;
} MarketCar;

typedef struct {
    const char *name; // enum_LootNameE for special items, enum_LootE otherwise
    uint32_t volume;
    uint16_t weight;
    uint8_t picture, type, special;
} MarketLoot;

typedef struct {
    const char *name;
    uint8_t picture, job, sex, age, health, mood, intelligence, strength, stamina;
    uint8_t loyalty, skill, known, popularity, avarice, panic, knownToPolice, talkBits, talkFile;
    uint8_t ability[7]; // 173..179: cars, locks, explosives, safes, electronics, lookout, combat
} MarketPerson;

// player.c:plPersonLearns counts accepted uses per actor, not completed tools.
// Driving and lookout only receive the passive gain at investigation.
typedef struct { uint8_t uses[7]; } MarketPractice;
uint8_t marketGrowth(uint8_t skill, uint8_t uses);
uint16_t marketTrain(MarketPerson *person, const MarketPractice *practice);

typedef struct {
    uint16_t person;
    uint8_t location, base[MARKET_TYPES]; // LocationNr, not object ID
} MarketDealer;

const MarketTool *marketTool(uint16_t id);
const MarketCar *marketCar(uint16_t id);
const MarketLoot *marketLoot(uint16_t id);
const MarketPerson *marketPerson(uint16_t id);
// Information uses object names for ordinary loot; dealers use the enum.
extern const char *const marketLootNames[MARKET_LOOTS];
extern const char *const marketJobs[], *const marketSexes[];
const MarketDealer *marketDealer(uint16_t location);
extern const MarketDealer marketDealers[MARKET_DEALERS];

// Caller-owned bit sets: bit (id - FIRST). Stock combines Mary and Marc.
typedef struct { uint32_t tools, cars; } MarketInventory;
typedef struct { MarketInventory stock, owned; } MarketShop;
extern const MarketShop marketInitial;
int marketHas(const MarketInventory *inventory, uint16_t id);
void marketSet(MarketInventory *inventory, uint16_t id, int present);
void marketRestock(MarketShop *shop, uint8_t burglary); // tcDone1st..7thBurglary, one event
// Current car states indexed by id - MARKET_CAR, or null for factory data.
int marketDeadlock(const MarketShop *shop, const uint8_t *states, uint32_t money, uint32_t unsoldValue);

// Tool purchase price = marketTool(id)->value. Lists and Start previews
// use a copy. Asking Mary for a firm offer consumes draws even if declined.
int marketCanSellTool(uint16_t id);
uint16_t marketToolOffer(uint16_t id, uint32_t rng); // 0 for hand/foot or invalid
uint16_t marketQuoteTool(uint16_t id, uint32_t *rng);
uint16_t marketCarPrice(uint16_t id, uint8_t state);
uint16_t marketCarOffer(uint16_t id, uint8_t state, uint8_t marcKnown);
enum { MARKET_OK, MARKET_INVALID, MARKET_SOLD_OUT, MARKET_NO_MONEY, MARKET_NOT_OWNED };
int marketBuy(MarketShop *shop, uint32_t *money, uint16_t id, uint8_t carState);
int marketSellQuotedTool(MarketShop *shop, uint32_t *money, uint16_t id, uint16_t offer);
// Single-step sale for kiosk preparation.
int marketSellTool(MarketShop *shop, uint32_t *money, uint16_t id, uint32_t *rng);
int marketSellCar(MarketShop *shop, uint32_t *money, uint16_t id, uint8_t state, uint8_t marcKnown);

// JOIN = available for organization, CREW = selected (joined_by). FILE is
// Matt's has relation. JOB mirrors TalkBits bit 0; KNOWS is independent.
enum { MARKET_JOB = 1, MARKET_KNOWS = 2, MARKET_FILE = 4, MARKET_JOIN = 8, MARKET_CREW = 16 };
typedef struct {
    uint16_t capability; // 1 + sum of current abilities 173..178, excluding combat
    uint8_t known, flags;
} MarketContact;
typedef struct {
    MarketContact people[MARKET_PEOPLE];
    uint8_t jobOffers, popularity;
} MarketContacts;
void marketInitContacts(MarketContacts *contacts);
MarketContact *marketContact(MarketContacts *contacts, uint16_t id);
void marketMeet(MarketContacts *contacts, uint16_t id); // one DynamicTalk greeting
// Group size includes Matt (2..4). Preview does not require JOB (story crews).
uint8_t marketShare(const MarketContacts *contacts, uint16_t id, uint8_t groupSize);
int marketRecruit(MarketContacts *contacts, uint16_t id, int accept); // 1 if offer processed
uint8_t marketMattShare(const MarketContacts *contacts); // selected crew, 0 if invalid
void marketForgetCrew(MarketContacts *contacts); // after recording Matt's share

// One raw random draw per nonempty loot type, in type order. Keep the same
// quote for every item of that type, even as the dealers' Known values change.
typedef struct { uint8_t location, type, rate; } MarketQuote; // rate out of 255; 0 = refused
typedef struct { uint32_t money, stolen, myStolen; } MarketWallet;
// The continuing campaign can browse in either direction. Roll all present
// categories on entry, but apply Known only when the first offer is shown.
typedef struct {
    uint8_t location, ids[MARKET_LOOTS]; // offsets from MARKET_LOOT, grouped by type
    uint8_t draws[MARKET_TYPES], rates[MARKET_TYPES]; // UINT8_MAX draw = no pending quote
} MarketVisit;
int marketVisit(MarketVisit *visit, const MarketDealer *dealer, const uint32_t *loot,
                uint32_t *rng); // returns number of listed items
MarketQuote marketVisitQuote(MarketVisit *visit, const MarketContacts *contacts, uint8_t lootIndex);
MarketQuote marketQuote(const MarketContacts *contacts, uint16_t location, uint8_t type, uint32_t draw);
uint32_t marketLootOffer(uint32_t value, uint8_t rate);
uint32_t marketPayout(uint32_t offer, uint8_t mattShare);
// Pass the loot relation's value. Success returns 1 and clears it (0 = absent).
int marketSellLoot(MarketContacts *contacts, MarketWallet *wallet, MarketQuote quote,
                   uint16_t id, uint32_t *value, uint8_t mattShare);

// Menu timing, including declined transactions (scenes/done.c, cars.c, dealer.c).
enum {
    MARKET_TOOLS_MINUTES = 9, MARKET_CARS_MINUTES = 9, MARKET_CAR_PROMPT_MINUTES = 7,
    MARKET_CAR_OFFER_MINUTES = 97, MARKET_CAR_RETURN_MINUTES = 11,
    MARKET_CAR_SALE_MINUTES = MARKET_CAR_OFFER_MINUTES + MARKET_CAR_RETURN_MINUTES,
    MARKET_DEALER_MINUTES = 11, MARKET_EMPTY_MINUTES = 17
};

#endif
