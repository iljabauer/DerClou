#include "campaign.h"
#include "residents.h"
#ifdef __m68k__
#include "audio.h"
#endif

// TCBUILD locations in database number order. The grave is at 23, but
// gp_app.c removes Highgate (22) from the taxi list after that burglary.
static const uint8_t stops[] = {
    10,12,14,16,18,20,22,25,27,29,31,33,35,37,39,41,43,45,47,66,
    68,70,72,74,75,77,79,81
};
static const uint32_t milestones[] = {
    NARRATIVE_FIRST_JOB, 25690112UL, 25952256UL, 26214400UL, 26476544UL,
    28573696UL, 28835840UL, 29097984UL, 29360128UL
};
enum { KIOSK = 0, TOWER = 18, STARFORD = 19, ABBEY = 22, PALACE = 26 };
enum { KEN = 9803, BRIGGS = 9805, MOHAMMED = 9812, LUTHMILLA = 9842, JAGUAR = 10 };

static int indexOf(uint32_t id)
{
    if (id >= 509000UL && id <= CAMPAIGN_STARFORD) return (int)(id - 509000UL);
    if (id >= 509101UL && id <= 509108UL) return (int)(id - 509101UL) + 20;
    return -1;
}

const CampaignBuilding *campaignBuilding(const Campaign *c, uint32_t id)
{
    int i = indexOf(id);
    return i < 0 ? 0 : &c->buildings[i];
}

static void set(uint8_t *bits, unsigned i, int on)
{
    uint8_t mask = 1u << (i & 7);
    if (on) bits[i >> 3] |= mask;
    else bits[i >> 3] &= ~mask;
}

int campaignTaxi(const Campaign *c, unsigned location)
{
    return location < LONDON_COUNT && (c->taxi[location >> 3] & (1u << (location & 7)));
}

int campaignResident(const Campaign *c, uint16_t person)
{
    unsigned i = person - MARKET_MATT;
    return i < MARKET_PEOPLE && (c->residents[i >> 3] & (1u << (i & 7)));
}

uint16_t campaignActions(const Campaign *c, uint16_t actions)
{
    if (c->ending) return 0;
    return c->phase == CAMPAIGN_FLIGHT ? actions & (LONDON_GO | LONDON_WAIT) : actions;
}

void campaignKnow(Campaign *c, uint16_t person)
{
    unsigned index = person - MARKET_MATT;
    if (!index || index >= MARKET_PEOPLE || (c->contacts.people[index].flags & MARKET_KNOWS)) return;
    c->contacts.people[index].flags |= MARKET_KNOWS;
    for (unsigned i = sizeof c->met - 1; i; --i) c->met[i] = c->met[i - 1];
    c->met[0] = index;
}

unsigned campaignAcquaintances(const Campaign *c, uint8_t *indices)
{
    unsigned n = 0;
    uint8_t seen[(MARKET_PEOPLE + 7) / 8] = {0};
    for (unsigned j = 0; j < sizeof c->met && c->met[j]; ++j)
    {
        unsigned i = c->met[j];
        if (i >= MARKET_PEOPLE || (seen[i / 8] & (1u << (i % 8))) ||
            !(c->contacts.people[i].flags & MARKET_KNOWS)) continue;
        set(seen, i, 1);
        indices[n++] = i;
    }
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        if (!(seen[i / 8] & (1u << (i % 8))) && (c->contacts.people[i].flags & MARKET_KNOWS))
            indices[n++] = i;
    return n;
}

// Called on preparation, opening a profile and settlement, never per tick.
static unsigned skillStart(uint16_t id)
{
    unsigned offset = 0;
    for (uint16_t i = MARKET_MATT; i < id; ++i)
    {
        const MarketPerson *p = marketPerson(i);
        for (unsigned k = 0; k < 7; ++k) offset += p->ability[k] != 0;
    }
    return offset;
}

int campaignPerson(const Campaign *c, uint16_t id, MarketPerson *out)
{
    const MarketPerson *base = marketPerson(id);
    if (!base || !out) return 0;
    *out = *base;
    if (!c) return 1;
    out->knownToPolice = c->recognition[id - MARKET_MATT];
    unsigned offset = skillStart(id);
    for (unsigned k = 0; k < 7; ++k)
        if (base->ability[k])
        {
            if (offset >= CAMPAIGN_SKILLS) return 0;
            if (c->skills[offset]) out->ability[k] = c->skills[offset];
            ++offset;
        }
    return 1;
}

void campaignLearn(Campaign *c, uint16_t id, const MarketPractice *practice)
{
    MarketPerson person;
    if (!c || !campaignPerson(c, id, &person)) return;
    c->contacts.people[id - MARKET_MATT].capability = marketTrain(&person, practice);
    unsigned offset = skillStart(id);
    for (unsigned k = 0; k < 7; ++k)
        if (person.ability[k]) c->skills[offset++] = person.ability[k];
}

void campaignInit(Campaign *c)
{
    *c = (Campaign){.day = 712878UL, .minute = 543, .share = 100, .wallet.money = 3,
                    .rng = CAMPAIGN_INITIAL_RNG};
    c->shop = marketInitial;
    for (unsigned i = 0; i < MARKET_CARS; ++i)
    {
        const MarketCar *car = marketCar(MARKET_CAR + i);
        c->cars[i] = (CampaignCar){car->state, car->motor, car->body, car->tyres, car->color};
        c->carStrike[i] = car->strike;
    }
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
        c->recognition[i] = marketPerson(MARKET_MATT + i)->knownToPolice;
    marketInitContacts(&c->contacts);
    residentsInit(c);
    set(c->taxi, LONDON_STATION, 1);
    set(c->taxi, LONDON_HOLLAND, 1);
    c->buildings[STARFORD].exactlyness = 255;
}

static void advanceClock(Campaign *c, uint16_t minutes)
{
    uint32_t total = (uint32_t)c->minute + minutes;
    if (total >= 1440)
    {
        c->day += total / 1440;
        total %= 1440;
    }
    c->minute = total;
}

void campaignAdvance(Campaign *c, uint16_t minutes)
{
    advanceClock(c, minutes);
    residentsAdvance(c);
#ifdef __m68k__
    // Skipped observations and overnight scenes can move people for a
    // whole day before the next panel. Keep audio independent of the clock.
    audioService();
#endif
}

// tcAsTimeGoesBy runs AddVTime(1) per minute; a single AddVTime(n)
// instead would move just two people and consume only two draws.
static void passMinutes(Campaign *c, uint16_t minutes)
{
    while (minutes--) campaignAdvance(c, 1);
}

static void until(Campaign *c, uint16_t minute)
{
    passMinutes(c, minute + (minute < c->minute ? 1440 : 0) - c->minute);
}

static void leaveLondon(Campaign *c, uint16_t person)
{
    set(c->residents, person - MARKET_MATT, 0);
    residentsPlace(c, person, RESIDENT_NIRVANA);
}

static uint8_t add(uint8_t n, uint8_t gain)
{
    return n + gain > 255 ? 255 : n + gain;
}

int campaignInvestigate(Campaign *c, uint32_t id, uint8_t exactlyness, uint8_t strike)
{
    int i = indexOf(id);
    if (i < 0 || i == PALACE || i == STARFORD || c->ending || c->buildings[i].completed) return 0;
    if (i == TOWER ? c->phase != CAMPAIGN_TOWER_JOB || !c->buildings[i].has :
        c->phase != CAMPAIGN_LONDON || (stops[i] != LONDON_TRAIN && !campaignTaxi(c, stops[i]))) return 0;
    CampaignBuilding *b = &c->buildings[i];
    b->has = 1;
    b->exactlyness = add(b->exactlyness, exactlyness);
    b->strike = add(b->strike, strike);
    return 1;
}

// Use the original STORY_0 handlers' effect stream for both the opening and
// jobs 1..5. This keeps taxi/resident/restock lists and responses in one place.
void campaignOpening(Campaign *c, const NarrativeEvent *e)
{
    uint32_t id = e->value;
    int i = indexOf(id);
    switch (e->kind)
    {
        case NARRATIVE_KNOW:
            if (id >= MARKET_MATT && id < MARKET_MATT + MARKET_PEOPLE) campaignKnow(c, id);
            break;
        case NARRATIVE_GIVE:
            if (i >= 0) c->buildings[i].has = 1;
            else if (id >= MARKET_LOOT && id < MARKET_LOOT + MARKET_LOOTS)
                c->loot[id - MARKET_LOOT] = e->amount;
            else marketSet(&c->shop.owned, id, 1);
            break;
        case NARRATIVE_EXACT:
            if (i >= 0) c->buildings[i].exactlyness = add(c->buildings[i].exactlyness, e->amount);
            break;
        case NARRATIVE_STRIKE:
            if (i >= 0) c->buildings[i].strike = add(c->buildings[i].strike, e->amount);
            break;
        case NARRATIVE_CASH: c->wallet.money += e->amount; break;
        case NARRATIVE_ROOM: c->room = id; break;
        case NARRATIVE_CARD: c->identityCard = id; break;
        case NARRATIVE_TAXI:
            if (id < LONDON_COUNT) set(c->taxi, id, 1);
            break;
        case NARRATIVE_RESIDENT:
            if (id >= MARKET_MATT && id < MARKET_MATT + MARKET_PEOPLE)
            {
                if (e->amount) set(c->residents, id - MARKET_MATT, 1);
                else leaveLondon(c, id);
            }
            break;
        case NARRATIVE_RESTOCK: marketRestock(&c->shop, id); break;
        case NARRATIVE_TIME:
            if (id == 1439) campaignAdvance(c, id); // arrest: a single AddVTime
            else passMinutes(c, id); // Briggs's refusal and phone call
            break;
        case NARRATIVE_DAY: c->day = id; break;
        case NARRATIVE_TOMORROW: campaignAdvance(c, 1440 + id - c->minute); break;
        case NARRATIVE_RESET: narrativeReset(&c->history, id); break;
        case NARRATIVE_DONE:
            if (id == NARRATIVE_BRIGGS && !c->buildings[KIOSK].has && !c->loot[9634 - MARKET_LOOT])
                c->ending = CAMPAIGN_MONASTERY;
            narrativeRecord(&c->history, id);
            campaignAdvance(c, e->amount);
            break;
        default: break;
    }
}

void campaignRetain(Campaign *c, uint16_t loot, uint32_t value)
{
    if (c->ending || loot < MARKET_LOOT || loot >= MARKET_LOOT + MARKET_LOOTS) return;
    if (loot == CAMPAIGN_DOCUMENT && !value) c->downingDocument = 1;
    c->loot[loot - MARKET_LOOT] += value;
}

unsigned campaignHotel(Campaign *c)
{
    unsigned events = 0;
    if (c->ending || c->phase > CAMPAIGN_FLIGHT) return 0;
    if (c->loot[CAMPAIGN_BONES - MARKET_LOOT] &&
        (c->contacts.people[LUTHMILLA - MARKET_MATT].flags & MARKET_KNOWS))
    {
        unsigned money = 20 * c->share;
        c->wallet.money += money;
        c->wallet.stolen += 2000;
        c->wallet.myStolen += money;
        leaveLondon(c, LUTHMILLA);
        c->loot[CAMPAIGN_BONES - MARKET_LOOT] = 0;
        events |= CAMPAIGN_SOLD_BONES;
    }
    if (c->downingDocument || c->loot[CAMPAIGN_DOCUMENT - MARKET_LOOT])
    {
        CampaignBuilding *b = &c->buildings[PALACE];
        b->has = 1;
        b->exactlyness = 255;
        b->strike = add(b->strike, 5);
        c->downingDocument = 0;
        c->loot[CAMPAIGN_DOCUMENT - MARKET_LOOT] = 0;
        events |= CAMPAIGN_PALACE_PLANS;
    }
    return events;
}

int campaignCheck(const Campaign *c, uint32_t id, uint16_t car, uint16_t driver)
{
    if (c->phase != CAMPAIGN_LONDON || c->ending || c->burglaries != c->milestone || c->burglaries >= 9)
        return CAMPAIGN_UNAVAILABLE;
    int i = indexOf(id);
    if (i < 0 || i == TOWER || i == STARFORD || !c->buildings[i].has || c->buildings[i].completed)
        return CAMPAIGN_NO_BUILDING;
    if (c->buildings[i].exactlyness <= 127) return CAMPAIGN_NO_KNOWLEDGE;
    if (!driver) return CAMPAIGN_NO_DRIVER;
    // tcCheckOrganisation: the ninth job takes precedence even at the Abbey.
    if (c->burglaries == 8)
    {
        if (car != JAGUAR) return CAMPAIGN_NO_JAGUAR;
    }
    else if (i == ABBEY && car != 26 && car != 27) return CAMPAIGN_NO_FIAT;
    if (!marketCar(car) || !marketHas(&c->shop.owned, car)) return CAMPAIGN_NO_CAR;
    return CAMPAIGN_READY;
}

static void prison(Campaign *c)
{
    c->day = 719792UL;
    c->ending = CAMPAIGN_PRISON;
}

static void done(Campaign *c, uint32_t id)
{
    narrativeRecord(&c->history, id);
    campaignAdvance(c, narrativeScene(id)->minutes);
}

static void policeTime(Campaign *c, const PoliceClock *t)
{
    advanceClock(c, t->minutes);
    residentsMove(c, t->moves);
}

uint8_t campaignFinish(Campaign *c, uint32_t id, uint16_t car, uint16_t driver,
                       const PoliceReport *r, const uint8_t *carStates)
{
    if (!r || (r->escape != POLICE_ESCAPED && r->escape != POLICE_NOT_ESCAPED) ||
        campaignCheck(c, id, car, driver) != CAMPAIGN_READY) return LONDON_NONE;
    int i = indexOf(id);
    c->buildings[i].has = 0;
    set(c->taxi, stops[i], 0);
    if (r->escape == POLICE_NOT_ESCAPED)
    {
        prison(c);
        done(c, 44826624UL);
        return LONDON_NONE;
    }

    // tcInitFahndung counts the burglary before tcStartEvidence; restocking
    // only happens in the subsequent interrupt, after the deadlock test.
    ++c->burglaries;
    c->buildings[i].completed = 1;
    unsigned clock = 0;
    if (!r->timed) campaignAdvance(c, r->minutes); // standalone reports
    while (clock < r->clocks && r->clock[clock].minutes < 60)
        policeTime(c, &r->clock[clock++]);
    // The paint/body/time adjustment is only for this search. A seized
    // vehicle keeps its prior raw strike even if it is later restocked.
    c->carStrike[car - MARKET_CAR] = r->carStrike;
    if (r->carFound) marketSet(&c->shop.owned, car, 0);
    // plPrepareSys sorts the selected burglars by object ID. tcPersonWanted
    // takes both fugitives and prisoners out of London's roaming population.
    unsigned slot = 0;
    for (unsigned j = 0; j < MARKET_PEOPLE && slot < CREW_BURGLARS; ++j)
    {
        MarketContact *p = &c->contacts.people[j];
        if (!(p->flags & MARKET_CREW)) continue;
        const PoliceEvidence *e = &r->people[slot++];
        c->recognition[j] = e->knownToPolice;
        p->known = e->known;
        if (e->status != POLICE_CLEAR) leaveLondon(c, MARKET_MATT + j);
        for (unsigned h = 0; h < e->hours && clock < r->clocks; ++h)
            policeTime(c, &r->clock[clock++]);
    }
    while (clock < r->clocks) policeTime(c, &r->clock[clock++]);
    c->share = marketMattShare(&c->contacts);
    marketForgetCrew(&c->contacts);
    uint32_t total = 0;
    for (unsigned j = 0; j < MARKET_LOOTS; ++j) total += c->loot[j];
    if (r->caught) prison(c);
    else if (marketDeadlock(&c->shop, carStates, c->wallet.money, total)) c->ending = CAMPAIGN_DEADLOCK;
    done(c, NARRATIVE_SEARCH);
    if (c->ending) return LONDON_NONE;
    return c->burglaries == 3 ? LONDON_STATION : LONDON_ROOM;
}

uint32_t campaignPending(const Campaign *c)
{
    if (c->ending || c->milestone >= 9 || c->burglaries != c->milestone + 1) return 0;
    return milestones[c->milestone];
}

typedef struct { Campaign *campaign; unsigned choice; } Response;

static int apply(void *context, const NarrativeEvent *e)
{
    Response *response = context;
    if (e->kind == NARRATIVE_CHOICE) return response->choice;
    campaignOpening(response->campaign, e);
    return 0;
}

static void milestone(Campaign *c)
{
    switch (++c->milestone)
    {
        case 6:
            set(c->taxi, 43, 1);
            set(c->taxi, 37, 1);
            set(c->taxi, 79, 1);
            set(c->residents, 9837 - MARKET_MATT, 1);
            set(c->residents, 9835 - MARKET_MATT, 1);
            set(c->residents, 9857 - MARKET_MATT, 1);
            set(c->residents, 9855 - MARKET_MATT, 1);
            break;
        case 7:
            set(c->taxi, 41, 1);
            set(c->taxi, 45, 1);
            set(c->taxi, 81, 1);
            set(c->residents, MOHAMMED - MARKET_MATT, 1);
            break;
        case 8: set(c->taxi, 25, 1); break;
        case 9:
            c->minute = 540;
            c->suitcase = c->loot[CAMPAIGN_CASE - MARKET_LOOT] != 0;
            leaveLondon(c, 9822);
            leaveLondon(c, 9823);
            leaveLondon(c, 9847);
            for (unsigned i = 0; i < sizeof(c->taxi); ++i) c->taxi[i] = 0;
            set(c->taxi, LONDON_CARS, 1);
            if (c->inLove) set(c->taxi, 61, 1);
            c->phase = CAMPAIGN_FLIGHT;
            break;
    }
    marketRestock(&c->shop, c->milestone);
    narrativeReset(&c->history, NARRATIVE_SEARCH);
}

uint8_t campaignScene(Campaign *c, uint32_t scene, uint8_t location, unsigned choice)
{
    if (c->ending || !narrativeEligible(&c->history, scene, location)) return LONDON_NONE;
    int job = scene == campaignPending(c);
    uint8_t next = location;
    if (job && c->milestone >= 5) milestone(c);
    else switch (scene)
    {
        // story.c STORY_1 Done handlers. TCSTORY conditions, exclusions and
        // occurrence limits stay with narrativeEligible, including missed dates.
        case 31981568UL: // beautiful morning
            passMinutes(c, 187);
            until(c, 546);
            set(c->taxi, 61, 1);
            break;
        case 32243712UL: // visiting Sabien
            campaignKnow(c, 9846);
            next = 61;
            break;
        case 35127296UL: until(c, 517); break; // dream
        case 35389440UL: // Rosenblatt
        case 35651584UL: // angry Briggs
        case 35913728UL: // Sabien in Walrus
        case 37748736UL: // missed date
        case 38010880UL: // Sabien calls
        case 38797312UL: // birthday
        case 40370176UL: // think of Sabien
        case 43515904UL: // missed date 2
        case 44302336UL: break; // fetch Jaguar
        case 36175872UL: // dinner
            until(c, 1210);
            passMinutes(c, 160);
            next = LONDON_WALRUS;
            break;
        case 36438016UL: // tombola
        case 36700160UL: c->present = 1; break; // present at hotel
        case 36962304UL: // police information is knowledge, not Tower access
            if (c->present)
            {
                c->buildings[TOWER].exactlyness = 175;
                next = LONDON_WATLING;
            }
            break;
        case 37224448UL: until(c, 1220); until(c, 424); break; // rainy evening
        case 38273024UL: next = 61; break; // reunion
        case 39059456UL: c->inLove = 1; break; // walk
        case 39321600UL: c->wallet.money += 15000; break; // agent
        case 40108032UL: // explosion
            marketSet(&c->shop.owned, JAGUAR, 0);
            next = LONDON_CARS;
            break;
        case 40632320UL: // confess
            if (choice > 1) return LONDON_NONE;
            c->choices.confession = choice + 1;
            if (choice) { c->ending = CAMPAIGN_FAMILY; next = LONDON_NONE; }
            else { campaignAdvance(c, 2713); next = 63; }
            break;
        case 41418752UL: // Sabien unknown
        case 44040192UL: // without Sabien
            c->phase = CAMPAIGN_SOUTH;
            next = 63;
            break;
        default:
        {
            // Only dispatch supported post-opening STORY_0 scenes. In
            // particular, a stale Fahndung cannot issue another job's rewards.
            if (!job && scene != NARRATIVE_FREE_RIDE && scene != NARRATIVE_GLUDO &&
                scene != NARRATIVE_DANNER && scene != 25165824UL && scene != 25427968UL && scene != 26738688UL &&
                scene != 27000832UL && scene != 27787264UL && scene != 28049408UL &&
                scene != 28311552UL && scene != 30932992UL && scene != 31195136UL &&
                scene != 31457280UL && scene != 46399488UL) return LONDON_NONE;
            unsigned last = scene == NARRATIVE_GLUDO ? 3 :
                            scene == NARRATIVE_DANNER || scene == 31457280UL || scene == 30932992UL ? 2 :
                            scene == NARRATIVE_FREE_RIDE ? 0 : 1;
            if (choice > last) return LONDON_NONE;
            NarrativeFacts facts = {c->wallet.money, c->room, c->identityCard, c->loot[9634 - MARKET_LOOT] != 0};
            Response response = {c, choice};
            uint32_t dest = narrativePlay(scene, &facts, apply, &response);
            if (!dest) return LONDON_NONE;
            if (scene == NARRATIVE_GLUDO) c->choices.gludo = choice + 1;
            if (scene == NARRATIVE_DANNER && facts.money < 10) c->choices.danner = choice + 1;
            if (scene == 25165824UL) c->choices.sailor = choice + 1;
            if (scene == 31457280UL && facts.ring) c->choices.pooly = choice + 1;
            if (scene == 30932992UL) c->choices.raid = choice + 1;
            if (scene == 31195136UL && !facts.identityCard) c->choices.dart = choice + 1;
            if (job) ++c->milestone;
            if (dest == NARRATIVE_NEW_GAME)
            {
                c->ending = scene == 31195136UL ? CAMPAIGN_DART : CAMPAIGN_PRISON;
                return LONDON_NONE;
            }
            return narrativeScene(dest)->location;
        }
    }
    done(c, scene);
    return next;
}

static const CampaignCrew tower = {CAMPAIGN_TOWER, {MARKET_MATT, BRIGGS, MOHAMMED, MARKET_MARC}, MARKET_MARC, 5, 0};
static const CampaignCrew starford = {CAMPAIGN_STARFORD, {MARKET_MATT, KEN, BRIGGS, MARKET_MARC}, MARKET_MARC, 5, 1};

const CampaignCrew *campaignForced(const Campaign *c)
{
    if (c->ending) return 0;
    if (c->phase == CAMPAIGN_TOWER_JOB) return &tower;
    if (c->phase == CAMPAIGN_LAST_JOB) return &starford;
    return 0;
}

static void forceCrew(Campaign *c, const CampaignCrew *crew)
{
    // Remove joined_by, not join: Mohammed remains a recruit after Ken arrives.
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i) c->contacts.people[i].flags &= ~MARKET_CREW;
    for (unsigned i = 0; i < 4; ++i)
    {
        unsigned p = crew->people[i];
        MarketContact *contact = &c->contacts.people[p - MARKET_MATT];
        contact->flags |= MARKET_CREW | MARKET_JOIN;
        if (p != MARKET_MATT) campaignKnow(c, p);
    }
}

// Reconstruct the compression defaults without spending gameplay draws
// or moving anyone while replaying the checkpoint's clock changes.
static int checkpointEvent(void *context, const NarrativeEvent *e)
{
    Campaign *c = ((Response *)context)->campaign;
    switch (e->kind)
    {
        case NARRATIVE_TIME: advanceClock(c, e->value); break;
        case NARRATIVE_TOMORROW: ++c->day; c->minute = e->value; break;
        case NARRATIVE_DONE:
            narrativeRecord(&c->history, e->value);
            advanceClock(c, e->amount);
            break;
        default: return apply(context, e);
    }
    return 0;
}

// Use the original event stream for the initial taxi list and jobs 1..5,
// then the same later milestone handler as live play. No dialogue, RNG or
// player rewards are replayed. A cancelled police follow-up stays pending.
int campaignCheckpoint(Campaign *c, uint32_t completed, unsigned pending,
                       unsigned phase, int inLove, int accepted)
{
    if (completed >> 28 || (completed & (3UL << TOWER)) || phase > CAMPAIGN_LAST_JOB) return 0;
    campaignInit(c);
    c->inLove = inLove;
    c->room = 2;
    marketContact(&c->contacts, 9844)->flags |= MARKET_KNOWS; // hotel reception
    set(c->taxi, 1, 1);
    set(c->taxi, 2, 1);
    narrativeRecord(&c->history, NARRATIVE_ARRIVAL);
    narrativeRecord(&c->history, NARRATIVE_HOTEL);
    narrativeRecord(&c->history, NARRATIVE_MAMI);
    narrativeRecord(&c->history, narrativeLocation(LONDON_ROOM)->id);
    Response response = {c, !accepted};
    if (!narrativePlay(NARRATIVE_BRIGGS, 0, checkpointEvent, &response)) return 0;
    c->loot[9634 - MARKET_LOOT] = 0; // the ring may have been sold
    c->shop.owned = marketInitial.owned;
    for (unsigned i = 0; i < 28; ++i)
        if (completed & (1UL << i)) ++c->burglaries;
    if (c->burglaries > 9 || pending > c->burglaries ||
        (c->burglaries - pending == 9) != (phase != CAMPAIGN_LONDON)) return 0;
    while (c->milestone < c->burglaries - pending)
    {
        uint32_t id = milestones[c->milestone];
        if (c->milestone < 5)
        {
            if (!narrativePlay(id, 0, checkpointEvent, &response)) return 0;
            ++c->milestone;
        }
        else
        {
            milestone(c);
            narrativeRecord(&c->history, id);
        }
    }
    if (pending) narrativeRecord(&c->history, NARRATIVE_SEARCH);
    for (unsigned i = 0; i < 28; ++i)
        if (completed & (1UL << i))
        {
            c->buildings[i] = (CampaignBuilding){255, i == KIOSK && accepted ? 5 : 10, 0, 1};
            set(c->taxi, stops[i], 0);
        }
    c->phase = phase;
    if (phase >= CAMPAIGN_TOWER_JOB)
    {
        c->buildings[TOWER].has = 1;
        c->buildings[TOWER].completed = phase == CAMPAIGN_LAST_JOB;
        c->buildings[STARFORD].has = phase == CAMPAIGN_LAST_JOB;
        forceCrew(c, campaignForced(c));
    }
    // Historic compression defaults never encoded relationship order.
    for (unsigned i = 0; i < sizeof c->met; ++i) c->met[i] = 0;
    return 1;
}

void campaignEnterSouth(Campaign *c, uint16_t (*randomBelow)(void *, uint16_t), void *context)
{
    if (c->ending || (c->phase != CAMPAIGN_SOUTH && c->phase != CAMPAIGN_TOWER_JOB)) return;
    campaignAdvance(c, 560 + (randomBelow ? randomBelow(context, 270) : 0));
    if (c->southStarted) return;
    c->southStarted = 1;
    while (c->day < 713518UL) c->day += 29 + (randomBelow ? randomBelow(context, 2) : 0);
}

unsigned campaignSouth(Campaign *c, uint16_t minutes)
{
    static const uint16_t thresholds[] = {420, 1020, 1500, 2100};
    if (c->ending || !c->southStarted || minutes < 180 || minutes >= 300 ||
        (c->phase != CAMPAIGN_SOUTH && c->phase != CAMPAIGN_TOWER_JOB)) return 0;
    passMinutes(c, minutes);
    if (c->phase == CAMPAIGN_TOWER_JOB) return 0; // the first stay's timers are over
    c->southMinutes += minutes;
    unsigned old = c->southEvents;
    for (unsigned i = 0; i < 4; ++i)
        if (c->southMinutes > thresholds[i]) c->southEvents |= 1u << i;
    if (c->southEvents & 8)
    {
        c->phase = CAMPAIGN_TOWER_JOB;
        c->buildings[TOWER].has = 1;
        c->share = 25;
        forceCrew(c, &tower);
        marketSet(&c->shop.owned, tower.car, 1);
        // tcInitTowerBurglary grants 9502..9524, ladder and radio (not punch card).
        for (uint16_t tool = 9502; tool <= 9527; ++tool)
            if (tool != 9525) marketSet(&c->shop.owned, tool, 1);
    }
    return old ^ c->southEvents;
}

void campaignPrepare(const CampaignCrew *crew, MarketPerson people[4], MarketCar *car)
{
    if (!crew) return;
    if (people[0].ability[1] < 210) people[0].ability[1] = 210;
    if (people[0].ability[4] < 251) people[0].ability[4] = 251;
    people[3].ability[0] = 255;
    if (crew->building == CAMPAIGN_TOWER) people[2].ability[6] = 255;
    car->state = car->motor = car->tyres = 255;
    car->body = 180;
    car->strike = 80;
}

int campaignStarfordOK(uint16_t left, uint16_t right, int document, const CrewActor actors[4],
                       uint16_t carX, uint16_t carY)
{
    if ((left & CREW_OFF) || !(right & CREW_OFF) || !document || !actors) return 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        int32_t dx = (int32_t)actors[i].x - carX, dy = (int32_t)actors[i].y - carY;
        int inside = dx >= -40 && dx <= 40 && dy >= -40 && dy <= 40;
        if (inside != (i != 0)) return 0;
    }
    return 1;
}

int campaignFinal(Campaign *c, uint32_t building, unsigned escape, int starfordOK)
{
    const CampaignCrew *crew = campaignForced(c);
    if (!crew || building != crew->building || (escape != POLICE_ESCAPED && escape != POLICE_NOT_ESCAPED)) return 0;
    // Both handlers test nonzero plPlayer, not FAHN_ESCAPED. No car search,
    // crew forgetting, normal-job count or loot requirement at the Tower.
    if (building == CAMPAIGN_TOWER)
    {
        c->buildings[TOWER].completed = 1;
        c->jewels = c->loot[CAMPAIGN_CROWN - MARKET_LOOT] != 0;
        passMinutes(c, 420); // tcDoneMafia
        done(c, 43778048UL);
        c->phase = CAMPAIGN_LAST_JOB;
        forceCrew(c, &starford);
        c->buildings[STARFORD].has = 1;
        c->buildings[STARFORD].exactlyness = 255;
    }
    else
    {
        if (starfordOK)
        {
            c->buildings[STARFORD].completed = 1;
            c->ending = c->inLove ? CAMPAIGN_WITH_SABIEN : CAMPAIGN_ALONE;
        }
        else prison(c);
        done(c, 47448064UL);
    }
    return 1;
}
