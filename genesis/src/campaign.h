#ifndef CLOU_CAMPAIGN_H
#define CLOU_CAMPAIGN_H

#include "london.h"
#include "narrative.h"
#include "police.h"

// German Profidisk. Object IDs are not scene IDs or London LocationNrs.
#define CAMPAIGN_TOWER    509018UL
#define CAMPAIGN_STARFORD 509019UL
#define CAMPAIGN_LEFT     440221UL
#define CAMPAIGN_RIGHT    440228UL
enum { CAMPAIGN_BONES = 9618, CAMPAIGN_CROWN = 9633, CAMPAIGN_CASE = 9635, CAMPAIGN_DOCUMENT = 9636 };
enum { CAMPAIGN_PLAYING, CAMPAIGN_MONASTERY, CAMPAIGN_PRISON, CAMPAIGN_DEADLOCK,
       CAMPAIGN_DART, CAMPAIGN_FAMILY, CAMPAIGN_ALONE, CAMPAIGN_WITH_SABIEN };
enum { CAMPAIGN_LONDON, CAMPAIGN_FLIGHT, CAMPAIGN_SOUTH, CAMPAIGN_TOWER_JOB, CAMPAIGN_LAST_JOB };
enum { CAMPAIGN_READY, CAMPAIGN_NO_BUILDING, CAMPAIGN_NO_KNOWLEDGE, CAMPAIGN_NO_DRIVER,
       CAMPAIGN_NO_JAGUAR, CAMPAIGN_NO_FIAT, CAMPAIGN_NO_CAR, CAMPAIGN_UNAVAILABLE };

typedef struct {
    uint8_t exactlyness, strike, has, completed;
} CampaignBuilding;

typedef struct { uint8_t state, motor, body, tyres, color; } CampaignCar;
enum { CAMPAIGN_SKILLS = 113 }; // nonzero German Profi has(Ability) relations

// Last confirmed response to each prompt: 0 = unanswered/unknown (including
// V1 imports), otherwise 1 + the zero-based narrative response. kioskDealer
// is 1 + the marketDealers[] index of the actual sale, 0 if none/unknown.
typedef struct {
    uint8_t hotel, name, gludo, danner, sailor;
    uint8_t briggs, monastery, pooly, raid, dart, confession, kioskDealer;
} CampaignChoices;

// Initial gameplay sequence, also used when migrating a V1 password.
#define CAMPAIGN_INITIAL_RNG 0x9e3779b9UL

// Live campaign, no pointers. Passwords store changes relative to the
// scripted hotel checkpoint. Use shop, contacts, wallet and loot with market.c.
typedef struct Campaign {
    NarrativeHistory history;
    MarketShop shop;
    MarketContacts contacts;
    MarketWallet wallet;
    uint32_t loot[MARKET_LOOTS]; // has value, index id - MARKET_LOOT; 0 absent
    uint32_t day;
    uint16_t minute, southMinutes;
    CampaignBuilding buildings[28];
    uint8_t taxi[11], residents[8];
    uint8_t room, identityCard, share, burglaries, milestone, phase, ending;
    uint8_t downingDocument; // DOWNETA0.REL: 580215 -> 9636 has value ZERO
    uint8_t present, inLove, suitcase, jewels, southEvents, southStarted;
    CampaignChoices choices;
    uint32_t rng; // Nonzero gameplay state; previews and cosmetics use separate draws.
    uint8_t placements[MARKET_PEOPLE - 1]; // newest person/location tokens, zero tail
    CampaignCar cars[MARKET_CARS]; // id - MARKET_CAR, retained across sales
    uint8_t skills[CAMPAIGN_SKILLS]; // person, then skill order; zero uses ROM
    uint8_t recognition[MARKET_PEOPLE], carStrike[MARKET_CARS]; // raw SDL bytes, ROM defaults
    uint8_t met[MARKET_PEOPLE - 1]; // newest first, person minus Matt; zero tail
} Campaign;

// Begin before Arrival. Feed committed narrativePlay effects through Briggs
// to campaignOpening (text, choices and presentation stay with the caller).
// For normal location visits record history and advance time in the caller.
void campaignInit(Campaign *c);
// Current abilities with fresh health/panic. Only train after reaching evidence.
int campaignPerson(const Campaign *c, uint16_t id, MarketPerson *out);
void campaignLearn(Campaign *c, uint16_t id, const MarketPractice *practice);
// Copy the car with its current condition and paint. NULL campaign previews
// the factory record. Invalid IDs and a missing output return zero.
static inline int campaignCar(const Campaign *c, uint16_t id, MarketCar *out)
{
    const MarketCar *base = marketCar(id);
    if (!base || !out) return 0;
    *out = *base;
    if (c)
    {
        const CampaignCar *car = &c->cars[id - MARKET_CAR];
        out->state = car->state;
        out->motor = car->motor;
        out->body = car->body;
        out->tyres = car->tyres;
        out->color = car->color;
        out->strike = c->carStrike[id - MARKET_CAR];
    }
    return 1;
}
// Recreate the hotel checkpoint's scripted unlocks. The password codec
// applies the player's inventory, clock and optional events afterwards.
int campaignCheckpoint(Campaign *c, uint32_t completed, unsigned pending,
                       unsigned phase, int inLove, int accepted);
void campaignOpening(Campaign *c, const NarrativeEvent *event);
// One SDL AddVTime call: advance the clock then make two resident draws,
// even for zero minutes. Use residentsWait for hourly waiting and notices.
void campaignAdvance(Campaign *c, uint16_t minutes);
int campaignTaxi(const Campaign *c, unsigned location);
int campaignResident(const Campaign *c, uint16_t person);
void campaignKnow(Campaign *c, uint16_t person);
// Write at most MARKET_PEOPLE-1 newest-first indices; V1..6 contacts follow in ID order.
unsigned campaignAcquaintances(const Campaign *c, uint8_t *indices);
uint16_t campaignActions(const Campaign *c, uint16_t actions);
const CampaignBuilding *campaignBuilding(const Campaign *c, uint32_t id);
// Taxi access and Matt's has relation are distinct. Add investigation gains
// (even 0/0 on first observation); returns 0 if observation is unavailable.
int campaignInvestigate(Campaign *c, uint32_t id, uint8_t exactlyness, uint8_t strike);
// For each retained take relation after capacity checks, even the zero-value
// document. Do not iterate absent loot IDs: value alone cannot indicate presence.
void campaignRetain(Campaign *c, uint16_t loot, uint32_t value);
// DoneHotelRoom, after interrupts. Returns bits for presentation.
enum { CAMPAIGN_SOLD_BONES = 1, CAMPAIGN_PALACE_PLANS = 2 };
unsigned campaignHotel(Campaign *c);

// Normal jobs only. Driver selection/seat capacity belong to organization.
// Set MARKET_CREW flags in contacts (report tracks sorted by person ID).
// Add retained loot before finishing. Pass the policeResolve report and
// current car states (or NULL for factory). Returns next LocationNr, or
// LONDON_NONE on cancellation, invalid input or ending (check c->ending).
int campaignCheck(const Campaign *c, uint32_t id, uint16_t car, uint16_t driver);
uint8_t campaignFinish(Campaign *c, uint32_t id, uint16_t car, uint16_t driver,
                       const PoliceReport *report, const uint8_t *carStates);

// Handle the post-Briggs interrupt selected by narrativeInterrupt. Includes
// recording, scene minutes and scripted delays. Don't also apply narrativePlay
// effects for these IDs. Returns next LocationNr or LONDON_NONE as above.
// Choice is zero-based (sailor, dart, confession); use 0 for speech.
uint32_t campaignPending(const Campaign *c); // expected burglary interrupt, not a dispatch override
uint8_t campaignScene(Campaign *c, uint32_t scene, uint8_t location, unsigned choice);

// Invoke after Southampton's arrival interrupt, and again upon returning
// from observing the Tower. RNG draws are [0,exclusive), NULL = 0.
void campaignEnterSouth(Campaign *c, uint16_t (*randomBelow)(void *, uint16_t), void *context);
// Pass each activity's minutes (180..299); only the first stay emits ST_21..24 bits.
unsigned campaignSouth(Campaign *c, uint16_t minutes);
typedef struct {
    uint32_t building;
    uint16_t people[4], driver; // sorted track order
    uint8_t car, mandatoryPlan;
} CampaignCrew;
const CampaignCrew *campaignForced(const Campaign *c);
// Apply to mutable copies of current people (sorted as above) and Cadillac.
void campaignPrepare(const CampaignCrew *crew, MarketPerson people[4], MarketCar *car);
// tcIsLastBurglaryOk: jobState(LEFT/RIGHT), crew.actors, car from BuildingDef.
int campaignStarfordOK(uint16_t left, uint16_t right, int document, const CrewActor actors[4],
                       uint16_t carX, uint16_t carY);
// Tower and Starford bypass Fahndung. Supply plPlayer result (PoliceReport.escape)
// and for Starford the check above. Returns 1 on committed transition or ending.
int campaignFinal(Campaign *c, uint32_t building, unsigned escape, int starfordOK);

#endif
