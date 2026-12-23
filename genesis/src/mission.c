#include "mission.h"

_Static_assert(sizeof(Mission) <= 640, "mission RAM budget");

static int eligible(const Campaign *c, const CampaignCrew *crew)
{
    const CampaignCrew *forced = campaignForced(c);
    if (!forced)
        return crew->building != CAMPAIGN_TOWER && crew->building != CAMPAIGN_STARFORD &&
               !crew->mandatoryPlan && campaignCheck(c, crew->building, crew->car, crew->driver) == CAMPAIGN_READY;
    // tcDoneSouthhampton calls plPlaner directly, even at zero knowledge.
    // Require Briggs's assignment; use the actual knowledge for tool times.
    const CampaignBuilding *target = campaignBuilding(c, forced->building);
    if (!target->has || target->completed) return 0;
    for (unsigned i = 0; i < CREW_BURGLARS; ++i)
        if (crew->people[i] != forced->people[i]) return 0;
    return crew->building == forced->building && crew->mandatoryPlan == forced->mandatoryPlan &&
           crew->car == forced->car && crew->driver == forced->driver;
}

int missionPrepare(Mission *m, Campaign *c, const CampaignCrew *crew)
{
    if (!m) return 0;
    m->ready = 0;
    if (!c || !crew || c->ending || !c->rng) return 0;
    m->crew = *crew;
    if (!m->crew.people[0])
    {
        unsigned count = 0;
        for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
            if (c->contacts.people[i].flags & MARKET_CREW)
            {
                if (count == CREW_BURGLARS) return 0;
                m->crew.people[count++] = (uint16_t)(MARKET_MATT + i);
            }
    }
    const CampaignBuilding *b = campaignBuilding(c, crew->building);
    if (!b || !campaignCar(c, crew->car, &m->car) ||
        !eligible(c, &m->crew) || m->crew.people[0] != MARKET_MATT) return 0;
    m->retained = m->discarded = 0;
    m->plan = (JobPlan){.tracks = m->slots, .tools = c->shop.owned.tools, .rng = c->rng,
                        .uncertainty = (uint8_t)(255 - b->exactlyness)};
    unsigned count = 0;
    int driver = 0;
    for (unsigned i = 0; i < CREW_BURGLARS; ++i)
    {
        uint16_t id = m->crew.people[i];
        if (!id) continue;
        const MarketPerson *p = marketPerson(id);
        if (!p || i != count || (i && id <= m->crew.people[i - 1])) return 0;
        if (id == crew->driver) driver = 1;
        m->slots[i] = (CrewTrack){.id = id};
        m->people[i] = *p;
        m->people[i].known = c->contacts.people[id - MARKET_MATT].known;
        m->plan.people[i] = &m->people[i];
        ++count;
    }
    if (!driver || count > m->car.seats) return 0;
    m->people[0].popularity = c->contacts.popularity;
    campaignPrepare(campaignForced(c), m->people, &m->car);
    // Starford's ROM descriptors fill the three non-player burglar slots.
    m->plan.burglars = crew->mandatoryPlan ? 1 : (uint8_t)count;
    if (!patrolPlan(&m->plan, crew->building, m->slots, PATROL_SLOTS, crew->mandatoryPlan) ||
        m->plan.burglars != count) return 0;
    for (unsigned i = 0; i < count; ++i)
        if (m->slots[i].id != m->crew.people[i]) return 0;
    m->ready = MISSION_READY;
    return 1;
}

// Layout shared with job.c: owners 1..burglars hold loot. Zero is still at
// the source; higher values belong to bags left on a floor. A value of zero
// on a *carried* link still represents an item (DOWNETA0's plans).
static int carried(const Job *j, uint32_t *values, int *document)
{
    if (!j || !j->building) return 0;
    int found = 0;
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        for (unsigned i = 0; i < f->linkCount; ++i)
        {
            unsigned owner = j->owner[f->firstLink - j->start->firstLink + i];
            if (!owner || owner > j->plan.burglars) continue;
            const BuildingLink *l = buildingLink(f, i);
            if (l->kind != BUILDING_LOOT) continue;
            if (!values) return 1;
            values[l->target - MARKET_LOOT] += l->value;
            if (l->target == CAMPAIGN_DOCUMENT) *document = 1;
            found = 1;
        }
    }
    return found;
}

int missionHasLoot(const Job *j) { return carried(j, 0, 0); }

static int retain(Mission *m, Campaign *c, const Job *j)
{
    // plCarTooFull counts one volume per distinct ID, including unsold
    // possessions. Preserve existing loot; without SDL's discard dialog load
    // the document first, then the most valuable remaining relations.
    uint32_t values[MARKET_LOOTS] = {0};
    int document = 0;
    carried(j, values, &document);
    uint32_t volume = 0;
    for (unsigned i = 0; i < MARKET_LOOTS; ++i)
        if (c->loot[i] || (i == CAMPAIGN_DOCUMENT - MARKET_LOOT && c->downingDocument))
            volume += marketLoot((uint16_t)(MARKET_LOOT + i))->volume;
    int keptDocument = 0;
    for (;;)
    {
        unsigned best = MARKET_LOOTS;
        if (document) best = CAMPAIGN_DOCUMENT - MARKET_LOOT;
        else for (unsigned i = 0; i < MARKET_LOOTS; ++i)
            if (values[i] && (best == MARKET_LOOTS || values[i] > values[best])) best = i;
        if (best == MARKET_LOOTS) break;
        uint16_t id = (uint16_t)(MARKET_LOOT + best);
        uint32_t extra = c->loot[best] || (document && c->downingDocument) ? 0 : marketLoot(id)->volume;
        if (volume + extra <= m->car.capacity)
        {
            volume += extra;
            campaignRetain(c, id, values[best]);
            m->retained += values[best];
            if (document) keptDocument = 1;
        }
        else m->discarded += values[best];
        values[best] = 0;
        document = 0;
    }
    return keptDocument;
}

static int resolve(const Mission *m, Campaign *c, Job *j, PoliceReport *r)
{
    const CampaignBuilding *b = campaignBuilding(c, m->crew.building);
    uint32_t year = c->day / 365;
    uint32_t age = year > m->car.year ? year - m->car.year : 1;
    PoliceJob police = {.crew = &j->crew, .building = j->building, .car = &m->car,
                        .startArea = j->start->id, .driver = -1, .carId = m->crew.car,
                        .carAge = age > 255 ? 255 : (uint8_t)age, .buildingStrike = b->strike,
                        .jobOffers = c->contacts.jobOffers, .profidisk = 1, .moveResidents = 1,
                        .gloves = marketHas(&c->shop.owned, 9506), .mask = marketHas(&c->shop.owned, 9508)};
    for (unsigned i = 0; i < m->plan.burglars; ++i)
    {
        const MarketPerson *p = &m->people[i];
        police.people[i] = p;
        police.killTicks[i] = j->killTicks[i];
        if (m->crew.people[i] == m->crew.driver && p->ability[0]) police.driver = p->ability[0];
    }
    police.teamMood = j->lookout.mood;
    int escape = policeEscape(r, &police);
    if (escape == POLICE_INVALID || campaignForced(c)) return escape;
    // PlayStory completes the room after plPlayer (including the chase)
    // and before tcInitFahndung. The two resident draws belong here.
    const NarrativeScene *room = narrativeLocation(LONDON_ROOM);
    c->rng = j->plan.rng;
    narrativeRecord(&c->history, room->id);
    campaignAdvance(c, room->minutes);
    j->plan.rng = c->rng;
    if (escape == POLICE_ESCAPED) policeInvestigate(r, &police);
    return escape;
}

static int matches(const Mission *m, const Campaign *c, const Job *j)
{
    if (!m || !m->ready || !c || !j || !eligible(c, &m->crew) ||
        !j->plan.rng || m->plan.rng != c->rng ||
        j->crew.job != &j->scheduler || j->building != buildingFind(m->crew.building) ||
        j->plan.burglars != m->plan.burglars || j->plan.guards != m->plan.guards) return 0;
    for (unsigned i = 0; i < m->plan.burglars; ++i)
        if (j->tracks[i].id != m->crew.people[i] || j->plan.people[i] != &m->people[i]) return 0;
    return 1;
}

int missionCommit(Mission *m, Campaign *c, Job *j)
{
    if (!matches(m, c, j) || m->ready != MISSION_READY || j->crew.ticks ||
        j->crew.result != CREW_RUNNING || j->plan.rng != c->rng) return 0;
    // StdHandle(PLAN) calls AddVTime once. Tower and Starford call
    // plPlayer directly. jobInit binds the live draw context to j->plan.rng.
    if (!campaignForced(c)) campaignAdvance(c, 27153);
    m->plan.rng = j->plan.rng = c->rng;
    m->ready = MISSION_LIVE;
    return 1;
}

void missionLeave(Campaign *c)
{
    if (c->phase == CAMPAIGN_LONDON) campaignAdvance(c, 443);
}

uint8_t missionFinish(Mission *m, Campaign *c, Job *j, PoliceReport *r)
{
    if (!r || !matches(m, c, j) || (m->ready != MISSION_LIVE && !campaignForced(c)) ||
        (j->crew.result != CREW_FINISHED && j->crew.result != CREW_CAUGHT)) return LONDON_NONE;
    // Police learning and questioning start from the live radio calls.
    for (unsigned i = 0; i < m->plan.burglars; ++i)
        m->people[i].known = j->lookout.known[i];
    int escape = resolve(m, c, j, r);
    if (escape == POLICE_INVALID) return LONDON_NONE;
    m->ready = 0;
    c->rng = j->plan.rng;
    uint32_t id = m->crew.building;
    int document = retain(m, c, j);
    if (campaignForced(c))
    {
        // These handlers use only plPlayer's escape; no Fahndung, betrayal
        // or car seizure (Marc would otherwise always inform on Matt).
        for (unsigned i = 0; i < m->plan.burglars; ++i)
            c->contacts.people[m->crew.people[i] - MARKET_MATT].known = m->people[i].known;
        *r = (PoliceReport){.seconds = r->seconds, .timeLeft = r->timeLeft, .flags = r->flags,
                            .escape = (uint8_t)escape, .carStrike = m->car.strike};
        int ok = id == CAMPAIGN_STARFORD && campaignStarfordOK(jobState(j, CAMPAIGN_LEFT),
                 jobState(j, CAMPAIGN_RIGHT), document, j->crew.actors, j->building->carX, j->building->carY);
        if (!campaignFinal(c, id, (unsigned)escape, ok)) return LONDON_NONE;
        return c->ending ? LONDON_NONE : 63;
    }
    // campaignFinish visits selected contacts in ascending track ID order.
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
        c->contacts.people[i].flags &= (uint8_t)~MARKET_CREW;
    for (unsigned i = 0; i < m->plan.burglars; ++i)
    {
        MarketContact *contact = &c->contacts.people[m->crew.people[i] - MARKET_MATT];
        contact->flags |= MARKET_CREW;
        // C2 stores aggregate capability only. D3's campaignLearn replaces
        // this first-job adapter with persistent individual abilities.
        if (escape == POLICE_ESCAPED && !c->burglaries)
            contact->capability = marketTrain(&m->people[i], &j->practice[i]);
    }
    uint8_t states[MARKET_CARS];
    for (unsigned i = 0; i < MARKET_CARS; ++i) states[i] = c->cars[i].state;
    return campaignFinish(c, id, m->crew.car, m->crew.driver, r, states);
}
