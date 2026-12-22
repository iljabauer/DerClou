// Host link as for tests/mission.c. Only Matt's track is supplied by the test.
#include "mission.h"
#include "panel.h"
#include <assert.h>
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

#define GO(dir,n) {CREW_GO,n,CREW_##dir,0}
#define WAIT(n) {CREW_WAIT,n,0,0}
#define CALL(id) {CREW_SIGNAL,15,id,0}
#define OPEN(id,n) {CREW_OPEN,n,id,0}
#define USE(id,tool,n) {CREW_USE,n,id,tool}

// Matt is the empty 9801 ACLI in KASEETA1.PLN. Follow Briggs through his
// window, reverse both power panels and disable the alarm on the exit doors.
static const CrewAction entry[] = {
    WAIT(775), GO(DOWN,1), GO(RIGHT,1), GO(DOWN,13), GO(RIGHT,2), GO(DOWN,83),
    GO(RIGHT,177), GO(UP,1), GO(RIGHT,9), USE(440170,0,18),
    GO(RIGHT,36), GO(UP,9), GO(RIGHT,1), GO(DOWN,3), GO(RIGHT,1), GO(UP,6),
    GO(RIGHT,9), GO(UP,28), OPEN(440228,24), USE(440228,9520,78),
    GO(DOWN,31), GO(LEFT,46), GO(UP,21), GO(LEFT,23), GO(UP,15), GO(LEFT,58),
    GO(UP,14), GO(LEFT,24), GO(UP,1), GO(DOWN,1), OPEN(440221,24), USE(440221,9520,78),
    GO(RIGHT,10), GO(UP,1), GO(DOWN,1), OPEN(440220,15), USE(440220,9520,150),
    // Calls begin at 2054, 2699 and 5790.
    WAIT(265), CALL(9803), WAIT(630), CALL(9805), WAIT(3076), CALL(9805)
};

static Mission mission;
static Campaign campaign;
static Job world;
static uint8_t bytes[512];

static void append(const CrewAction *actions, unsigned count)
{
    CrewTrack *matt = &mission.slots[0];
    for (unsigned i = 0; i < count; ++i)
    {
        uint16_t n = crewWrite(bytes + matt->size, sizeof bytes - matt->size, actions[i]);
        assert(n);
        matt->size += n;
    }
}

static void run(unsigned tick)
{
    while (world.crew.ticks < tick) assert(jobTick(&world) == CREW_RUNNING);
    assert(!world.skipped);
}

// Reference: SDL tcInitTowerBurglary, Kaserne roster, srand(1), plPlayerAction
// with Matt selected. Tick 6090: 17 calls, flags 0x62, result 2, KaserneOk=1.
int main(void)
{
    campaignInit(&campaign);
    campaign.phase = CAMPAIGN_SOUTH;
    campaignEnterSouth(&campaign, 0, 0);
    for (unsigned i = 0; i < 11; ++i) campaignSouth(&campaign, 210);
    assert(campaignFinal(&campaign, CAMPAIGN_TOWER, POLICE_ESCAPED, 0));
    assert(missionPrepare(&mission, &campaign, campaignForced(&campaign)));
    assert(mission.plan.burglars == 4 && mission.plan.guards == 3 && !mission.slots[0].size);
    mission.slots[0].data = bytes;
    append(entry, sizeof entry / sizeof *entry);
    assert(jobInit(&world, &mission.plan));
    assert(!world.selected);
    Crew *c = &world.crew;
    CrewActor *a = c->actors;
    PoliceReport report;
    run(363);
    assert(a[4].guardState == CREW_KO);
    run(1122);
    assert(a[5].guardState == CREW_KO);
    run(1788);
    assert(a[0].x == 203 && a[0].y == 81 && !(jobState(&world, CAMPAIGN_LEFT) & CREW_OFF));
    assert((jobState(&world, CAMPAIGN_RIGHT) & CREW_OFF) && (jobState(&world, 440220) & CREW_OFF));
    run(1969);
    assert(a[6].guardState == CREW_KO);
    run(3034);
    assert(!c->flags && c->calls == 10 && a[2].area == 508046 && a[2].x == 111 && a[2].y == 63);
    assert(jobState(&world, 470164) & CREW_WIRED);
    run(3035);
    assert(!c->flags && a[2].action.target == 470164 && a[2].action.ticks == 246);
    run(3333);
    assert(a[2].x == 167 && a[2].y == 55);
    run(5195);
    assert(!c->flags && jobLoot(&world, CAMPAIGN_DOCUMENT) == 300000);
    run(6089);
    assert(jobTick(&world) == CREW_FINISHED && c->calls == 17 && !jobAtCar(&world));
    assert(a[0].x == 203 && a[0].y == 81);
    assert(a[1].x == 299 && a[1].y == 232 && a[2].x == 289 && a[2].y == 235);
    assert(a[3].x == 275 && a[3].y == 234);
    assert(missionFinish(&mission, &campaign, &world, &report) == LONDON_NONE);
    assert(campaign.ending == CAMPAIGN_ALONE && report.escape == POLICE_ESCAPED && report.flags == 0x62);
    assert(mission.retained == 300000 && report.seconds == 2030);

    // View Briggs instead. His living changes area before the visible floor
    // switches. Floor-specific alarm links must follow the latter.
    assert(jobInit(&world, &mission.plan));
    world.selected = 2;
    run(2225);
    assert(a[2].area == 508045 && (world.scheduler.inspect(&world, 440148) & CREW_WIRED));
    run(2248);
    assert(!(world.scheduler.inspect(&world, 440148) & CREW_WIRED));
    run(3035);
    assert(c->flags == (CREW_ALARM | CREW_TOUCH));
    puts("Starford: three guards, 17 calls, document and successful ending at tick 6090");
}
