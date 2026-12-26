// Host link as for tests/mission.c. Only Matt's track is supplied by the test.
#include "starford_run.h"
#include "panel.h"
#include <assert.h>
#include <stdio.h>

static Mission mission;
static Campaign campaign;
static Job world;

// For additional controller/timing checks link starford_run.c and compile
// with -DIS_PAL_SYSTEM=0 or =1. Render calls are checked once per frame.
#ifdef IS_PAL_SYSTEM
#include "investigate.h"
#include "planner.h"
#include <string.h>
enum { HZ = IS_PAL_SYSTEM ? 50 : 60 };
static const unsigned stops[] = {3776, 3868, 5805, 6090};
static unsigned frame, active, queued, results, released, expected;
static char rows[FLOOR_PANEL_ROWS][41];

int floorBegin(unsigned long id)
{
    assert(!active && id == CAMPAIGN_STARFORD);
    active = 1;
    return 1;
}
void floorEnd(void) { assert(active && !queued); active = 0; }
void plannerDraw(const Job *job, unsigned short selected)
{
    assert(active && !queued && job == &world && !selected);
    queued = 1;
}
void panelClear(void)
{
    for (unsigned i = 0; i < FLOOR_PANEL_ROWS; ++i) memset(rows[i], ' ', 40);
}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)color;
    assert(y < FLOOR_PANEL_ROWS && x + strlen(text) <= 40);
    memcpy(rows[y] + x, text, strlen(text));
}
void panelShow(void)
{
    assert(queued == 1);
    queued = 2;
    if (world.crew.result == CREW_RUNNING) return;
    assert(strstr(rows[0], "33:50  #6090") && strstr(rows[3], "3/3") && strstr(rows[3], "17"));
    assert(strstr(rows[5], "Dokument gesichert") && strstr(rows[6], "Ziel erreicht"));
    assert(campaign.ending == CAMPAIGN_ALONE && released == 3 && frame == expected);
    ++results;
}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    assert(active && queued != 1);
    queued = 0;
    assert(frame <= HZ + 1 + (6090 * HZ + 95) / 96 + 8);
    if (results) return PAD_A;
    if (frame == HZ) assert(world.crew.ticks == 3);
    if (frame == HZ + 1)
    {
        assert(!world.crew.ticks);
        expected = frame + (stops[0] * HZ + 95) / 96;
    }
    if (strstr(rows[6], "loslassen: x1"))
    {
        assert(released < 3 && frame == expected && world.crew.ticks == stops[released]);
        if (released == 2)
        {
            assert((world.crew.flags & (CREW_LOUD | CREW_QUIET | CREW_ALARM)) == (CREW_LOUD | CREW_QUIET));
            assert(strstr(rows[1], "Matt") && strstr(rows[2], "Herbert"));
            for (unsigned i = 0; i < 8; ++i) assert(!strstr(rows[i], "Alarm"));
        }
        else assert(world.warnings == 1 && strstr(rows[2], "Achtung, Leute!"));
        expected += 1 + ((stops[released+1] - stops[released]) * HZ - 3 + 95) / 96;
        ++frame;
        ++released;
        return 0;
    }
    ++frame;
    return frame <= HZ ? 0 : frame == HZ + 1 ? PAD_START : PAD_C;
}
#else
void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

#endif

static void run(unsigned tick)
{
    while (world.crew.ticks < tick) assert(jobTick(&world) == CREW_RUNNING);
    assert(!world.skipped);
}

// Reference: SDL tcInitTowerBurglary, Kaserne roster, srand(1), plPlayerAction
// with Matt selected. Tick 6090: 17 calls, flags 0x62, result 2, KaserneOk=1.
int main(void)
{
    // The old Extras starting state now intercepts the third signal.
    // Keep that live outcome alongside the successful demonstration.
    assert(starfordReference(&campaign, &mission, &world));
    campaign.rng = mission.plan.rng = 4245953299UL;
    assert(jobInit(&world, &mission.plan));
    run(414);
    assert(!world.crew.flags);
    run(415);
    assert(world.crew.calls == 3 && world.crew.flags == (CREW_QUIET | CREW_RADIO));
    run(953);
    assert(jobTick(&world) == CREW_CAUGHT && (world.crew.flags & CREW_SURROUNDED));

    assert(starfordReference(&campaign, &mission, &world));
    assert(mission.plan.burglars == 4 && mission.plan.guards == 3 && mission.slots[0].size);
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
#ifdef IS_PAL_SYSTEM
    starfordRun(&campaign, &mission, &world);
    assert(!active && results == 1);
    printf("%d Hz, %u frames after restart, three speed resets\n", HZ, expected - HZ - 1);
#endif
    puts("Starford: three guards, 17 calls, document and successful ending at tick 6090");
}
