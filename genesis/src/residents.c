#include "residents.h"
#include "random_game.h"

typedef struct { uint8_t person, location; } Placement; // offset from MARKET_MATT, LocationNr
#include "residents_data.h"

_Static_assert(sizeof likes == MARKET_PEOPLE && sizeof firstPlace == MARKET_PEOPLE + 1,
               "resident table size");
_Static_assert(sizeof initialResidents == sizeof(((Campaign *)0)->residents), "resident mask");
enum { CAPACITY = MARKET_PEOPLE - 1 };

void residentsInit(Campaign *c)
{
    for (unsigned i = 0; i < sizeof initialResidents; ++i) c->residents[i] = initialResidents[i];
    for (unsigned i = 0; i < CAPACITY; ++i)
        c->placements[i] = i < sizeof initialPlaces ? initialPlaces[i] : 0;
}

int residentsValid(const Campaign *c)
{
    uint8_t seen[sizeof c->residents] = {0};
    for (unsigned i = 0; i < CAPACITY; ++i)
    {
        unsigned code = c->placements[i];
        if (!code) continue;
        if ((i && !c->placements[i - 1]) || code >= sizeof places / sizeof *places) return 0;
        unsigned person = places[code].person, mask = 1u << (person & 7);
        if (seen[person >> 3] & mask) return 0;
        seen[person >> 3] |= mask;
    }
    // A move always replaces its old relation. Even people sent away by
    // the story retain a valid placement (Nirvana).
    for (unsigned i = 0; i < sizeof initialPlaces; ++i)
    {
        unsigned person = places[initialPlaces[i]].person;
        if (!(seen[person >> 3] & (1u << (person & 7)))) return 0;
    }
    return 1;
}

uint8_t residentsLocation(const Campaign *c, uint16_t person)
{
    unsigned index = person - MARKET_MATT;
    for (unsigned i = 0; i < CAPACITY && c->placements[i]; ++i)
    {
        const Placement *p = &places[c->placements[i]];
        if (p->person == index) return p->location;
    }
    return LONDON_NONE;
}

uint8_t residentsPreference(uint16_t person, unsigned index)
{
    unsigned i = person - MARKET_MATT;
    if (i >= MARKET_PEOPLE || index >= likes[i]) return LONDON_NONE;
    return places[firstPlace[i] + index].location;
}

unsigned residentsHere(const Campaign *c, unsigned location, uint16_t *out, unsigned capacity)
{
    unsigned count = 0;
    for (unsigned i = 0; i < CAPACITY && c->placements[i]; ++i)
    {
        const Placement *p = &places[c->placements[i]];
        if (p->location != location) continue;
        if (count < capacity) out[count] = MARKET_MATT + p->person;
        ++count;
    }
    return count;
}

// tcMoveAPerson removes both old has relations, then inserts both at the
// head. Filtering this single list gives both directions, including Talk order.
static void insert(Campaign *c, uint8_t code)
{
    uint8_t person = places[code].person;
    for (unsigned i = 0; i < CAPACITY; ++i)
    {
        uint8_t old = c->placements[i];
        c->placements[i] = code;
        if (!old || places[old].person == person) return;
        code = old;
    }
}

int residentsPlace(Campaign *c, uint16_t person, unsigned location)
{
    unsigned i = person - MARKET_MATT;
    if (i >= MARKET_PEOPLE) return 0;
    for (unsigned j = firstPlace[i]; j < firstPlace[i + 1]; ++j)
        if (places[j].location == location)
        {
            insert(c, j);
            return 1;
        }
    return 0;
}

void residentsAdvance(Campaign *c)
{
    uint8_t moves[2];
    for (unsigned i = 0; i < 2; ++i) moves[i] = 1 + gameDraw(&c->rng, MARKET_PEOPLE - 1);
    residentsMove(c, moves);
}

void residentsMove(Campaign *c, const uint8_t offsets[2])
{
    // gp_app.c: tcMovePersons(2, time) reuses the scaled time on the
    // second iteration only if the first draw found a roaming person
    // with preferences. It does not reroll absent people or repeats.
    unsigned time = c->minute;
    for (unsigned draw = 0; draw < 2; ++draw)
    {
        unsigned i = offsets[draw];
        if (i >= MARKET_PEOPLE || !campaignResident(c, MARKET_MATT + i) || !likes[i]) continue;
        time = time * likes[i] / 1441;
        insert(c, firstPlace[i] + time);
    }
}

unsigned residentsMenu(Campaign *c, unsigned location)
{
    // gp_app.c tcPersonIsHere makes these moves regardless of livesIn.
    switch (location)
    {
        case LONDON_PUB: residentsPlace(c, 9845, location); break;
        case LONDON_OFFICE: residentsPlace(c, MARKET_MARC, location); break;
        case LONDON_WALRUS: residentsPlace(c, 9843, location); break;
        case LONDON_HOLLAND: residentsPlace(c, MARKET_MALOYA, location); break;
        case LONDON_POLICE:
            residentsPlace(c, 9822, location);
            residentsPlace(c, 9823, location);
            break;
        case LONDON_HOTEL: residentsPlace(c, 9844, location); break;
    }
    return residentsHere(c, location, 0, 0);
}

static void shopkeeper(Campaign *c, uint16_t person, unsigned location, int enter)
{
    unsigned index = person - MARKET_MATT;
    uint8_t *bits = &c->residents[index >> 3], mask = 1u << (index & 7);
    if (enter)
    {
        residentsPlace(c, person, location);
        *bits &= ~mask;
    }
    else *bits |= mask;
}

void residentsShop(Campaign *c, unsigned location, int enter)
{
    if (location == LONDON_TOOLS) shopkeeper(c, MARKET_MARY, location, enter);
    else if (marketDealer(location))
        for (unsigned i = 0; i < MARKET_DEALERS; ++i)
            shopkeeper(c, marketDealers[i].person, marketDealers[i].location, enter);
}

unsigned residentsWait(Campaign *c, unsigned location, ResidentWait *wait)
{
    if (wait->hours >= RESIDENT_HOURS) return RESIDENT_LIMIT;
    campaignAdvance(c, 60);
    unsigned count = residentsHere(c, location, 0, 0);
    // scenes.c tcWait compares totals only, starting *after* the first
    // hour. An empty scene or a simultaneous swap gives no NEW_PEOPLE.
    unsigned result = wait->previous && count > wait->previous ? RESIDENT_ARRIVAL : 0;
    wait->previous = count;
    if (++wait->hours == RESIDENT_HOURS) result |= RESIDENT_LIMIT;
    return result;
}
