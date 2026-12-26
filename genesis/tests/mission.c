// Host link: mission, campaign, residents, narrative, police, job, patrols, market,
// buildings, crew, lookout. Uses the normal generated headers in project/inc.
#include "mission.h"
#include "panel.h"
#include "random_game.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

static Mission m;
static Campaign c;
static Job world;
static PoliceReport report;

static uint32_t afterAdvances(uint32_t rng, unsigned count)
{
    for (unsigned i = 0; i < 2 * count; ++i) gameDraw(&rng, MARKET_PEOPLE - 1);
    return rng;
}

static void fullInventoryFits(void)
{
    // plPlayer merges old and new loot by ID. tcMakeLootList adds each
    // volume once, even for the zero-value document, regardless of pounds.
    uint64_t volume = 0;
    for (unsigned i = 0; i < MARKET_LOOTS; ++i)
        volume += marketLoot(MARKET_LOOT + i)->volume;
    assert(volume == 536614);

    uint32_t smallest = UINT32_MAX;
    for (unsigned i = 0; i < MARKET_CARS; ++i)
    {
        uint32_t capacity = marketCar(MARKET_CAR + i)->capacity;
        if (capacity < smallest) smallest = capacity;
    }
    assert(smallest == 900000);
    assert(volume <= smallest); // plCarTooFull cannot trigger with the Profi data.
}

static void setup(uint32_t id)
{
    campaignInit(&c);
    marketSet(&c.shop.owned, 15, 1);
    marketSet(&c.shop.owned, 9510, 1);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_GIVE, .value = id});
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_EXACT, .value = id, .amount = 255});
    CampaignCrew crew = {id, {MARKET_MATT, 9802}, 9802, 15, 0};
    assert(missionPrepare(&m, &c, &crew));
    assert(m.plan.burglars == 2 && m.plan.tools == c.shop.owned.tools && !m.plan.uncertainty);
    assert(m.plan.people[1]->ability[0] == 160 && m.plan.rng == c.rng);
}

#define GO(dir,n) {CREW_GO,n,CREW_##dir,0}
#define FORCE(id,n) {CREW_USE,n,id,9510}
static const CrewAction kiosk[] = {
    GO(RIGHT,23), GO(UP,5), FORCE(20032,45), GO(UP,32), GO(RIGHT,5),
    FORCE(20039,30), {CREW_TAKE,9,20039,9602}, GO(LEFT,5), GO(DOWN,37), GO(LEFT,23)
};
static const CrewAction emma[] = {
    GO(RIGHT,19), GO(UP,4), FORCE(40029,45), GO(UP,2), GO(RIGHT,10), GO(UP,9),
    FORCE(40079,30), {CREW_TAKE,9,40079,9602}, GO(DOWN,1), GO(LEFT,10), GO(DOWN,14), GO(LEFT,19)
};

static void replay(const CrewAction *actions, unsigned count, unsigned ticks, unsigned loot)
{
    uint8_t bytes[128], wait[3];
    JobPlan plan = m.plan;
    CrewTrack tracks[2] = {plan.tracks[0], plan.tracks[1]};
    plan.tracks = tracks;
    tracks[0].data = bytes;
    tracks[1].data = wait;
    for (unsigned i = 0; i < count; ++i)
    {
        uint16_t n = crewWrite(bytes + tracks[0].size, sizeof bytes - tracks[0].size, actions[i]);
        assert(n);
        tracks[0].size += n;
    }
    tracks[1].size = crewWrite(wait, sizeof wait, (CrewAction){CREW_WAIT,ticks-1,0,0});
    uint32_t start = c.rng;
    assert(jobInit(&world, &plan));
    assert(jobTick(&world) == CREW_RUNNING && world.plan.rng != start && c.rng == start);
    assert(!missionCommit(&m, &c, &world)); // already ticking
    assert(jobInit(&world, &plan) && world.plan.rng == start);
    assert(missionCommit(&m, &c, &world) && !missionCommit(&m, &c, &world));
    start = afterAdvances(start, 1);
    assert(c.rng == start && world.plan.rng == start);
    assert(!missionHasLoot(&world));
    assert(missionFinish(&m, &c, &world, &report) == LONDON_NONE && m.ready);
    for (unsigned i = 1; i < ticks; ++i) assert(jobTick(&world) == CREW_RUNNING);
    assert(jobTick(&world) == CREW_FINISHED && jobAtCar(&world));
    assert(missionHasLoot(&world) && jobLoot(&world, 9602) == loot);
    uint32_t beforePolice = world.plan.rng;
    assert(c.rng == start && beforePolice != start);
    assert(missionFinish(&m, &c, &world, &report) == LONDON_ROOM);
    uint32_t afterPolice = world.plan.rng;
    uint32_t settled = afterAdvances(afterPolice, 1); // only search; delays consumed in order
    assert(afterPolice != beforePolice && c.rng == settled);
    assert(report.seconds == ticks / 3 && report.escape == POLICE_ESCAPED && !report.caught);
    assert(report.flags == POLICE_STANDARD && report.people[0].trail[POLICE_WORK]);
    assert(!m.ready && c.burglaries == 1 && c.share < 100 && c.share > 0);
    assert(c.skills[0] == 55 && c.skills[4] == 176 && c.skills[5] == 30 && c.skills[6] == 60);
    assert(c.contacts.people[0].capability == 186 && c.contacts.people[1].capability == 207);
    assert(campaignBuilding(&c, m.crew.building)->completed && campaignPending(&c));
    assert(m.retained + m.discarded == loot && c.loot[2] == m.retained);
    assert(missionFinish(&m, &c, &world, &report) == LONDON_NONE && c.loot[2] == m.retained);
    assert(c.rng == settled && world.plan.rng == afterPolice);
}

// Inject a specific take relation to test capacity/ownership and the final
// scene transition independently of planning a route through these buildings.
static void take(uint16_t loot, uint8_t owner)
{
    for (unsigned n = 0; n < world.building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(world.building, n);
        for (unsigned i = 0; i < f->linkCount; ++i)
        {
            const BuildingLink *l = buildingLink(f, i);
            if (l->kind != BUILDING_LOOT || l->target != loot) continue;
            world.owner[f->firstLink - world.start->firstLink + i] = owner;
            return;
        }
    }
    assert(0);
}

static void finals(void)
{
    campaignInit(&c);
    c.phase = CAMPAIGN_SOUTH;
    campaignEnterSouth(&c, 0, 0);
    for (unsigned i = 0; i < 11; ++i) campaignSouth(&c, 210);
    assert(c.rng == afterAdvances(CAMPAIGN_INITIAL_RNG, 1 + 11 * 210));
    assert(missionPrepare(&m, &c, campaignForced(&c)));
    assert(m.plan.burglars == 4 && m.plan.guards == 2 && m.car.motor == 255);
    assert(m.people[0].ability[4] == 251 && m.people[2].ability[6] == 255);
    assert(jobInit(&world, &m.plan) && world.tracks[2].combat == 255);
    Campaign saved = c;
    missionLeave(&c);
    assert(missionCommit(&m, &c, &world) && !memcmp(&c, &saved, sizeof c));
    assert(jobStart(&world, 0, (CrewAction)GO(LEFT, 1)));
    assert(jobTick(&world) == CREW_RUNNING && world.plan.rng != c.rng);
    assert(lookoutCall(&world.lookout, &world.crew, CALL_GLUDO, 1));
    assert(world.lookout.known[1] == 96 && m.people[1].known == 120);
    take(CAMPAIGN_CROWN, 3);
    assert(jobTick(&world) == CREW_FINISHED);
    uint32_t end = world.plan.rng;
    assert(missionFinish(&m, &c, &world, &report) == 63);
    assert(!memcmp(c.skills, (uint8_t[CAMPAIGN_SKILLS]){0}, sizeof c.skills));
    // Neither final job investigates. The Tower passes 420 individual
    // minutes before completing its scene, then hands off to Starford.
    uint32_t starford = afterAdvances(end, 420 + 1);
    assert(world.plan.rng == end && c.rng == starford);
    assert(!memcmp(c.recognition, saved.recognition, sizeof c.recognition));
    assert(!memcmp(c.carStrike, saved.carStrike, sizeof c.carStrike));
    assert(c.phase == CAMPAIGN_LAST_JOB && c.jewels && !report.traitor && !report.caught && !report.minutes);
    assert(missionPrepare(&m, &c, campaignForced(&c)));
    assert(m.plan.rng == starford && c.rng == starford);
    assert(m.plan.burglars == 4 && m.plan.guards == 3 && !m.slots[0].size);
    assert(m.slots[1].id == 9803 && m.slots[2].id == 9805 && m.slots[3].id == MARKET_MARC);
    assert(m.people[2].known == 96); // Briggs moved from slot 1 to 2, no police learning
    for (unsigned i = 1; i < 7; ++i) assert(m.slots[i].size);
    assert(jobInit(&world, &m.plan));
    saved = c;
    missionLeave(&c);
    assert(missionCommit(&m, &c, &world) && !memcmp(&c, &saved, sizeof c));
    assert(jobTick(&world) == CREW_RUNNING);
    take(CAMPAIGN_DOCUMENT, 2);
    world.states[buildingObjectIndex(world.start, CAMPAIGN_LEFT)] &= ~CREW_OFF;
    world.states[buildingObjectIndex(world.start, CAMPAIGN_RIGHT)] |= CREW_OFF;
    for (unsigned i = 1; i < 4; ++i)
    {
        world.crew.actors[i].x = 284;
        world.crew.actors[i].y = 217;
    }
    world.crew.result = CREW_FINISHED;
    end = world.plan.rng;
    assert(missionFinish(&m, &c, &world, &report) == LONDON_NONE);
    assert(world.plan.rng == end && c.rng == afterAdvances(end, 1)); // Starford scene only
    assert(!memcmp(c.recognition, saved.recognition, sizeof c.recognition));
    assert(!memcmp(c.carStrike, saved.carStrike, sizeof c.carStrike));
    assert(c.ending == CAMPAIGN_ALONE && !report.traitor && !report.minutes);
    assert(!memcmp(c.skills, (uint8_t[CAMPAIGN_SKILLS]){0}, sizeof c.skills));
}

static void radio(void)
{
    setup(509013);
    marketSet(&c.shop.owned, 9527, 1);
    m.plan.tools = c.shop.owned.tools;
    assert(jobInit(&world, &m.plan));
    assert(lookoutCall(&world.lookout, &world.crew, CALL_GLUDO, 1));
    assert(world.lookout.known[1] == 44 && m.people[1].known == 55);
    assert(missionFinish(&m, &c, &world, &report) == LONDON_NONE && m.ready);
    assert(m.people[1].known == 55 && c.contacts.people[1].known == 55);
    assert(jobInit(&world, &m.plan) && world.lookout.known[1] == 55 && !world.crew.calls);
    assert(missionCommit(&m, &c, &world));
    assert(lookoutCall(&world.lookout, &world.crew, CALL_GLUDO, 1));
    assert(jobTick(&world) == CREW_FINISHED);
    assert(missionFinish(&m, &c, &world, &report) == LONDON_ROOM);
    assert(report.people[0].trail[POLICE_CALL] == 6 && report.people[1].trail[POLICE_CALL] == 6);
    assert(report.people[1].known == 52 && c.contacts.people[1].known == 52); // 44 + 20%
}

int main(void)
{
    setup(509001);
    CampaignCrew selected = m.crew;
    c.cars[15 - MARKET_CAR] = (CampaignCar){83, 83, 73, 93, 8};
    assert(missionPrepare(&m, &c, &selected));
    assert(m.car.state == 83 && m.car.motor == 83 && m.car.body == 73 &&
           m.car.tyres == 93 && m.car.color == 8);
    assert(marketCar(15)->state == 80 && marketCar(15)->color == 7);

    fullInventoryFits();
    setup(509000);
    replay(kiosk, sizeof kiosk / sizeof *kiosk, 215, 190);
    assert(m.retained == 190);
    setup(509001);
    replay(emma, sizeof emma / sizeof *emma, 173, 128);
    assert(m.retained == 128);
    setup(509000);
    m.car.capacity = 999;
    replay(kiosk, sizeof kiosk / sizeof *kiosk, 215, 190);
    assert(m.discarded == 190);
    setup(509104);
    assert(jobInit(&world, &m.plan));
    assert(missionCommit(&m, &c, &world));
    take(CAMPAIGN_DOCUMENT, 5);
    assert(!missionHasLoot(&world));
    take(CAMPAIGN_DOCUMENT, 2);
    assert(missionHasLoot(&world) && !jobLoot(&world, 0));
    assert(jobTick(&world) == CREW_FINISHED);
    assert(missionFinish(&m, &c, &world, &report) == LONDON_ROOM);
    assert(c.downingDocument && campaignHotel(&c) == CAMPAIGN_PALACE_PLANS);
    setup(509000);
    m.people[0].mood = m.people[1].mood = 35;
    assert(jobInit(&world, &m.plan));
    assert(missionCommit(&m, &c, &world));
    assert(jobStart(&world, 0, (CrewAction)GO(RIGHT, 20)));
    for (unsigned i = 0; i < 14; ++i) assert(jobTick(&world) == CREW_RUNNING);
    assert(jobTick(&world) == CREW_FINISHED && world.lookout.fled);
    assert(missionFinish(&m, &c, &world, &report) == LONDON_ROOM);
    assert(report.seconds == 5 && report.flags == POLICE_EMERGENCY && !m.ready);
    setup(509000);
    assert(jobInit(&world, &m.plan));
    assert(missionCommit(&m, &c, &world));
    world.crew.flags = CREW_SURROUNDED;
    world.crew.result = CREW_CAUGHT;
    uint32_t arrested = world.plan.rng;
    assert(missionFinish(&m, &c, &world, &report) == LONDON_NONE);
    assert(c.ending == CAMPAIGN_PRISON && report.escape == POLICE_NOT_ESCAPED);
    assert(!memcmp(c.skills, (uint8_t[CAMPAIGN_SKILLS]){0}, sizeof c.skills));
    assert(world.plan.rng == afterAdvances(arrested, 1) && c.rng == afterAdvances(arrested, 2));
    radio();
    finals();
    printf("Mission: Kiosk, Tante Emma, capacity, document, arrest and forced crews passed (%zu bytes)\n", sizeof m);
}
