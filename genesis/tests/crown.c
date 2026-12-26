// Tower after a full watch from Southampton. Only the pad and display are stubs.
#include "chapters.h"
#include "followup.h"
#include "mission.h"
#include "panel.h"
#include "password.h"
#include "planner.h"
#include "random_game.h"
#include "streets.h"
#include "travel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Campaign campaign;
static Mission mission;
static Job world;
static unsigned short pad[4000]; // one Step or the full accelerated replay
static unsigned length, frame, waitIndex, pickup;

void panelClear(void) {}
void panelShow(void) {}
void streetObserve(int active) { (void)active; }
void travelScene(unsigned short location) { assert(location == 47); }
void streetStoryMusic(unsigned long scene) { (void)scene; assert(0); }
void streetIllustration(unsigned short picture) { (void)picture; assert(0); }
void streetTimed(unsigned short picture, short ticks) { (void)picture; (void)ticks; assert(0); }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
}
unsigned short padRead(void) { return 0; }

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && j->selected == slot && !j->skipped && !j->crew.flags);
    if (!j->plan.randomBelow) return; // replay only
    const CrewActor *matt = j->crew.actors;
    if (matt->action.type == CREW_TAKE)
    {
        assert(matt->area == 508043 && matt->x == 292 && matt->y == 54);
        assert(matt->action.target == 450163 && matt->action.param == CAMPAIGN_CROWN);
        assert(matt->action.ticks == 9 && j->crew.ticks == 4881u + matt->elapsed);
        assert(!(jobState(j, 450163) & CREW_WIRED));
        pickup = 1;
    }
}

static void hold(unsigned short key, unsigned frames)
{
    assert(length + frames <= sizeof pad / sizeof *pad);
    while (frames--) pad[length++] = key;
}

static void tap(unsigned short key)
{
    hold(key, 1);
    // The longest seek is switching back to Matt at tick 2437 (16 ticks/frame).
    hold(0, key == PAD_A ? 164 : 1);
}

static void waitFor(unsigned ticks)
{
    static const unsigned durations[] = {1, 3, 15, 30, 90, 180, 540};
    for (int i = 6; i >= 0; --i)
        while (ticks >= durations[i])
        {
            tap(PAD_C);
            tap(PAD_DOWN);
            while (waitIndex != (unsigned)i)
            {
                int right = ((i + 7 - waitIndex) % 7) <= 3;
                tap(right ? PAD_RIGHT : PAD_LEFT);
                waitIndex = (waitIndex + (right ? 1 : 6)) % 7;
            }
            tap(PAD_A);
            ticks -= durations[i];
        }
}

// Same notation as longplay.py, plus W = wait ticks.
static void taps(const char *route)
{
    while (*route)
    {
        char key = *route++;
        unsigned count = 0;
        while (*route >= '0' && *route <= '9') count = count * 10 + *route++ - '0';
        if (key == 'W') { waitFor(count); continue; }
        static const unsigned short buttons[] = {
            PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN, PAD_A, PAD_C, PAD_Z
        };
        const char *keys = "LRUDACZ", *p = strchr(keys, key);
        assert(p);
        if (!count) count = 1;
        while (count--) tap(buttons[p - keys]);
    }
}

typedef struct { unsigned slot, tick; const char *route; } Step;
static const Step steps[] = {
    // Mohammed stops the second guard before the two patrols overlap at
    // 420132. Leave the first guard free to keep punching the clock.
    {2, 0, "CRA"},
    {2, 645, "W519L31U36R15U8R26U9R"},
    {2, 720, "A"}, // chloroform
    {2, 862, "L33U3LD3L8D49R41D4"},

    // Matt disables X3, opens the way for Briggs and waits at the top panel.
    {0, 0, "CRA"},
    {0, 756, "W495L11U4R116U32R15U8R16U35A"},
    {0, 848, "L26U9LD3LUL33U3A"},
    {0, 998, "A"},
    {0, 1069, "CD4AR22D2RD2RU3R18D7"},
    {0, 1330, "ZRA"}, // quiet brace
    {0, 1351, "A"},
    {0, 1434, "R6D32A"},
    {0, 1503, "D13L9DLA"},
    {0, 1620, "L3D7L16DL45A"},
    {0, 1646, "L3UL18U4"},
    {0, 1907, "ZRA"},
    {0, 1928, "A"},
    {0, 1976, "L6U4R2U12A"},
    {0, 2003, "L11U16"},
    {0, 2264, "ZRA"},
    {0, 2285, "A"},
    {0, 2437, "L6U4R27U3RU17R60UA"},

    // Briggs follows through the open doors, cracks the vault and leaves.
    {1, 0, "CA"},
    {1, 766, "W495L21U4R116U32R15U8R16U35A"},
    {1, 2239, "W1260L13D43L13D8L16DL48UL24U8R2U12A"},
    {1, 2404, "L6D18R7DR9D4RU3R42DR20D8R3U8R8UR5U20"},
    {1, 4138, "ZR3A"}, // stethoscope, 1734 ticks
    {1, 4171, "A"},
    {1, 4378, "R6U11L9D3LD5LD12LD9L13DLDLDL46ULD3L27U20R6U3A"},
    {1, 4567, "L2D12R11D8R47DR17UR28U40R10U12"},
    {1, 5278, "W687A"},
    {1, 5551, "L27D21L62D6L48U3LD3L8D49R41D4"},

    // Start the 15-minute timer late enough to return safely with the Crown.
    {0, 2437, "CLA"},
    {0, 4267, "W1278A"},
    {0, 4300, "CD4A"},
    {0, 4667, "L49DLD3L38D17R11D38R7DR9D4RU3R42DR20D8R3U8R8UR15U31R2U30A"},
    {0, 4844, "W27A"},
    {0, 4881, "CD4ALA"},
    {0, 4890, "A"},
    // Clear the open case's alarm icon before walking left (SDL tick 4909).
    {0, 5117, "D13RDLDLD9L4D5L9D4LD5LD12LD9L13DLDLDL46ULD3L27U20R6U3A"},
    {0, 5330, "L2D12R11D8R47DR17UR28U40R10U12A"},
    {0, 5603, "L27D21L62D6L48U3LD3L8D49R41D4"}
};

static unsigned step, hz;
unsigned short nextFrame(void)
{
    if (frame == length)
    {
        assert(!world.plan.randomBelow); // accelerated replay must finish on time
        if (step)
        {
            const Step *s = &steps[step - 1];
            assert(world.selected == s->slot && world.crew.ticks == s->tick);
            assert(jobLoot(&world, CAMPAIGN_CROWN) == (s->slot == 0 && s->tick >= 4890 ? 850000u : 0));
        }
        frame = length = 0;
        if (step < sizeof steps / sizeof *steps) taps(steps[step++].route);
        else
        {
            tap(PAD_START); tap(PAD_START); hold(PAD_A, 1);
            // This seed produces two false lookout reports. Each cancels
            // the rest of the batch and requires a fresh C press.
            hold(PAD_C, (179 * hz + 95) / 96);
            hold(0, 1);
            hold(PAD_C, ((2621 - 179) * hz - 3 + 95) / 96);
            hold(0, 1);
            hold(PAD_C, ((5604 - 2621) * hz - 3 + 95) / 96);
        }
    }
    if (world.plan.building == CAMPAIGN_TOWER && world.plan.randomBelow &&
        frame && pad[frame - 1] == PAD_C && !pad[frame])
    {
        // Check the precise stop before each scripted release of C.
        unsigned count = world.lookout.warningCount;
        assert(count == 1 || count == 2);
        assert(world.crew.ticks == (count == 1 ? 179 : 2621));
        assert(world.lookout.deriTime == (count == 1 ? 8 : 105));
        assert(world.plan.rng == (count == 1 ? 0xa726d87a : 0x885386b4));
    }
    return pad[frame++];
}

static int briefing(void *context, const NarrativeEvent *e)
{
    unsigned *lines = context;
    if (e->kind == NARRATIVE_SAY)
    {
        if (!*lines) assert(e->text == followupText("ST_25_OLD_0"));
        ++*lines;
    }
    return 0;
}

static void run(unsigned rate)
{
    // Same V1 checkpoint as crown.py. Finish the real watch before planning.
    assert(passwordDecode("DSMCAB5GVYBZJCSPSGTFL23BEDCN659999UEQJTEJAGLCJBZCGEYT4A9JUAFEYAWJB9634ZSEM",
                          &campaign));
    assert(!campaignBuilding(&campaign, CAMPAIGN_TOWER)->exactlyness);
    length = frame = 0;
    taps("CAA");
    chaptersObserveTower(&campaign);
    assert(campaign.day == 713523 && campaign.minute == 759 && campaign.rng == 0x3e3b33c7);
    assert(campaignBuilding(&campaign, CAMPAIGN_TOWER)->strike == 219);
    gameDraw(&campaign.rng, 120); // Southampton Plan rolls actionTime without passing time.
    assert(!campaign.jewels && !campaign.loot[CAMPAIGN_CROWN - MARKET_LOOT]);
    assert(missionPrepare(&mission, &campaign, campaignForced(&campaign)));
    assert(mission.plan.building == CAMPAIGN_TOWER && mission.plan.guards == 2 && !mission.plan.uncertainty);

    hz = rate;
    length = frame = step = pickup = 0;
    waitIndex = 1;
    assert(playDraft(&mission, &campaign, hz, &world) == 1 && frame == length && pickup);
    assert(campaign.day == 713523 && campaign.minute == 759);
    // Keep the live post-Plan sequence. Two false reports add deviation
    // but no alarm or extra elapsed ticks. Tower skips ordinary training.
    assert(campaign.rng == 0x503c0326 && world.plan.rng == 0xbc20cf1e);
    assert(world.lookout.warningCount == 2 && world.lookout.deriTime == 105);
    const MarketPractice practice[4] = {
        {.uses = {[1] = 7, [4] = 3}}, // three braces, four crowbars and three electronics kits
        {.uses = {[3] = 1}},          // Briggs opens the vault
        {.uses = {[6] = 1}},          // Mohammed uses chloroform
        {.uses = {0}}
    };
    assert(!memcmp(world.practice, practice, sizeof practice));
    for (unsigned i = 0; i < 4; ++i)
    {
        assert(world.killSeconds[i] == (i == 2 ? 25 : 0));
        assert(world.health[i] == mission.people[i].health);
    }
    assert(world.crew.result == CREW_FINISHED && world.crew.ticks == 5604);
    assert(!world.skipped && !world.crew.flags && !world.crew.calls && jobAtCar(&world));
    const CrewActor *guards = &world.crew.actors[4];
    assert(guards[0].guardState == CREW_PATROLLING && guards[0].x == 57 && guards[0].y == 120);
    assert(guards[1].guardState == CREW_KO && guards[1].x == 115 && guards[1].y == 126);
    assert(world.crew.alarmMinutes == 7 && world.clocks[0].remaining == 37);
    assert(world.crew.actors[1].walkTicks == 1189 && world.crew.actors[2].walkTicks == 167);
    assert(jobState(&world, 450158) & CREW_OPENED);
    assert((jobState(&world, 450167) & CREW_OFF) && (jobState(&world, 450168) & CREW_OFF));
    assert(missionHasLoot(&world) && jobLoot(&world, CAMPAIGN_CROWN) == 850000);
    for (unsigned i = 0; i < 4; ++i)
        assert(world.crew.actors[i].x == 104 && world.crew.actors[i].y == 232);

    PoliceReport report;
    uint8_t skills[CAMPAIGN_SKILLS];
    memcpy(skills, campaign.skills, sizeof skills);
    assert(missionFinish(&mission, &campaign, &world, &report) == 63);
    assert(!memcmp(skills, campaign.skills, sizeof skills));
    assert(campaign.day == 713523 && campaign.minute == 1186);
    assert(campaign.rng == 0x0b3bb579 && campaign.met[0] == 2 && !campaign.met[1]);
    assert(report.escape == POLICE_ESCAPED && report.flags == POLICE_STANDARD);
    assert(mission.retained == 850000 && !mission.discarded);
    assert(campaign.jewels && campaign.loot[CAMPAIGN_CROWN - MARKET_LOOT] == 850000);
    assert(campaignBuilding(&campaign, CAMPAIGN_TOWER)->completed);
    unsigned lines = 0;
    FollowupView view = {.sink = briefing, .context = &lines};
    assert(followupTower(&campaign, &view) == 0 && lines == 10);
    assert(missionPrepare(&mission, &campaign, campaignForced(&campaign)));
    assert(mission.plan.building == CAMPAIGN_STARFORD && mission.crew.mandatoryPlan);
    assert(jobInit(&world, &mission.plan) && jobTick(&world) == CREW_RUNNING);
}

int main(void)
{
    run(50);
    run(60);
    puts("Tower: PAL/NTSC controls, Crown £850000 at tick 4890, quiet escape 5604, Starford started");
}
