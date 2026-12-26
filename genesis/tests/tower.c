// Host link: tests/mission.c modules plus planner and editor.
// Only the display and pad are replaced. Start from the Southampton chapter.
#include "mission.h"
#include "panel.h"
#include "planner.h"
#include "random_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Campaign campaign;
static Mission mission;
static Job world;
static unsigned short pad[6000];
static unsigned length, frame, rate, upstairs;
static int inject;
static unsigned draws, warned, cleared;

// Optional stdin from desktop/lookout_trace.py. Only substitute the
// lookout rolls; patrol, radio and police retain the cartridge sequence.
static uint16_t trace(void *context, uint16_t bound)
{
    unsigned tick, limit, value;
    assert(context == &world && scanf("%u%u%u", &tick, &limit, &value) == 3);
    assert(world.crew.ticks == tick && bound == limit && value < limit);
    ++draws;
    return (uint16_t)value;
}

void panelClear(void) {}
void panelShow(void) {}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)color;
    if (!inject || !world.plan.randomBelow) return;
    if (y == 2 && !strcmp(text, "Achtung, Leute! Ich glaube,") && !warned)
    {
        assert(world.crew.ticks == 1718);
        warned = frame;
    }
    if (y == 2 && !strcmp(text, "Blick:") && warned && !cleared) cleared = frame;
}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    assert(frame < length);
    return pad[frame++];
}

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && !slot && !j->skipped && !j->crew.flags);
    if (inject && j->plan.randomBelow && !j->crew.ticks)
    {
        world.lookout.context = &world;
        world.lookout.randomBelow = trace;
    }
    if (j->plan.randomBelow && j->crew.actors[0].area == 508042)
    {
        const CrewAction *a = &j->crew.actors[0].action;
        if (a->target == 430188 && a->type == CREW_USE)
        {
            assert(a->param == 9520 && a->ticks == 174);
            upstairs = 1;
        }
    }
}

static void hold(unsigned short key, unsigned frames)
{
    assert(length + frames <= sizeof pad / sizeof *pad);
    while (frames--) pad[length++] = key;
}

static void tap(unsigned short key) { hold(key, 1); hold(0, 1); }
static void walk(unsigned short key, unsigned steps) { hold(key, steps * (rate / 10)); hold(0, 1); }

// Wait duration persists between visits to the command menu.
static void waitFor(int clicks)
{
    tap(PAD_C); tap(PAD_DOWN);
    while (clicks > 0) { tap(PAD_RIGHT); --clicks; }
    while (clicks < 0) { tap(PAD_LEFT); ++clicks; }
    tap(PAD_A);
    hold(0, 34); // seek advances 16 ticks/frame, longest wait 540 ticks
}

static void replay(unsigned hz)
{
    campaignInit(&campaign);
    campaign.phase = CAMPAIGN_SOUTH;
    campaignEnterSouth(&campaign, 0, 0);
    for (unsigned i = 0; i < 11; ++i) campaignSouth(&campaign, 210);
    // Southampton assigns the target but grants no knowledge. Neither a
    // missing assignment nor an already completed job can be planned.
    const CampaignBuilding *tower = campaignBuilding(&campaign, CAMPAIGN_TOWER);
    assert(tower->has && !tower->exactlyness && !tower->strike);
    Campaign invalid = campaign;
    invalid.buildings[18].has = 0;
    assert(!missionPrepare(&mission, &invalid, campaignForced(&invalid)));
    invalid = campaign;
    invalid.buildings[18].completed = 1;
    assert(!missionPrepare(&mission, &invalid, campaignForced(&invalid)));
    invalid = campaign;
    invalid.phase = CAMPAIGN_LONDON;
    invalid.buildings[18].exactlyness = 255;
    assert(campaignCheck(&invalid, CAMPAIGN_TOWER, 5, MARKET_MARC) == CAMPAIGN_NO_BUILDING);
    assert(!missionPrepare(&mission, &invalid, campaignForced(&campaign)));
    gameDraw(&campaign.rng, 120); // Southampton Plan
    assert(missionPrepare(&mission, &campaign, campaignForced(&campaign)));
    assert(mission.plan.uncertainty == 255);
    assert(mission.plan.building == CAMPAIGN_TOWER && mission.plan.burglars == 4 && mission.plan.guards == 2);
    assert(marketHas(&campaign.shop.owned, 9507) && marketHas(&campaign.shop.owned, 9520));
    assert(marketHas(&campaign.shop.owned, 9518) && !marketHas(&campaign.shop.owned, 9528));

    rate = hz;
    draws = warned = cleared = 0;
    frame = length = upstairs = 0;
    // Let the east guard leave the stairs. Matt goes in; partners stay at the car.
    waitFor(4); waitFor(0); waitFor(-1); waitFor(-1); waitFor(-1); // 180+180+90+30+15
    walk(PAD_LEFT,11); walk(PAD_UP,4); walk(PAD_RIGHT,116); walk(PAD_UP,32);
    walk(PAD_RIGHT,15); walk(PAD_UP,8); walk(PAD_RIGHT,16); walk(PAD_UP,35);
    tap(PAD_A); // 420144, upstairs at tick 756
    walk(PAD_LEFT,26); walk(PAD_UP,9); walk(PAD_LEFT,1); walk(PAD_DOWN,3);
    walk(PAD_LEFT,1); walk(PAD_UP,1); walk(PAD_LEFT,33); walk(PAD_UP,3);
    tap(PAD_A); tap(PAD_A); hold(0, 12); // open X3, disconnect with the electronics kit
    tap(PAD_C);
    for (unsigned i = 0; i < 4; ++i) tap(PAD_DOWN);
    tap(PAD_A); // close the panel
    walk(PAD_RIGHT,22); walk(PAD_DOWN,2); walk(PAD_RIGHT,1); walk(PAD_DOWN,2);
    walk(PAD_RIGHT,1); walk(PAD_UP,3); walk(PAD_RIGHT,32);
    waitFor(-3); waitFor(-1); // 540+180, re-enter behind the patrol
    tap(PAD_A); // 430178, downstairs at tick 1844
    walk(PAD_LEFT,23); walk(PAD_DOWN,32); walk(PAD_LEFT,2); walk(PAD_DOWN,10);
    walk(PAD_LEFT,1); walk(PAD_DOWN,10); walk(PAD_LEFT,107); walk(PAD_UP,2);
    walk(PAD_LEFT,9); walk(PAD_DOWN,34); walk(PAD_RIGHT,41); walk(PAD_DOWN,4);
    tap(PAD_START); tap(PAD_START); hold(PAD_A, 1);
    if (inject)
    {
        hold(PAD_C, (1718 * hz + 95) / 96 + 2 * hz);
        hold(0, 1);
        hold(PAD_C, ((2120 - 1724) * hz - 3 + 95) / 96);
    }
    else
    {
        // The synthetic Southampton seed now gives two false warnings.
        // Each interrupts a 32x batch; release C for one ordinary frame.
        hold(PAD_C, (136 * hz + 95) / 96);
        hold(0, 1);
        hold(PAD_C, ((387 - 136) * hz - 3 + 95) / 96);
        hold(0, 1);
        hold(PAD_C, ((2120 - 387) * hz - 3 + 95) / 96);
    }
    assert(playPlan(&mission.plan, hz, &world) == 1 && frame == length && upstairs);
    assert(world.crew.result == CREW_FINISHED && world.crew.ticks == 2120 && !world.crew.flags);
    if (inject)
    {
        assert(draws == 2178 && world.lookout.warningCount == 1);
        assert(world.lookout.deriTime == 63 && world.lookout.mood == 124);
        assert(warned && cleared == warned + 2 * hz);
    }
    else
    {
        assert(world.lookout.warningCount == 2 && world.lookout.deriTime == 27);
        assert(world.lookout.mood == 110 && world.plan.rng == 0xa3d63fea);
    }
    assert(world.crew.actors[0].x == 104 && world.crew.actors[0].y == 232 && jobAtCar(&world));
    assert(world.crew.actors[4].x == 97 && world.crew.actors[5].y == 184);
    assert((jobState(&world, 430188) & (CREW_OFF | CREW_OPENED)) == CREW_OFF);
    assert(!(jobState(&world, 430148) & CREW_WIRED) && !missionHasLoot(&world));

    // story.c:tcDoTowerBurglary takes the no-jewels dialogue to the same briefing.
    PoliceReport report;
    assert(missionFinish(&mission, &campaign, &world, &report) == 63);
    assert(report.escape == POLICE_ESCAPED && report.flags == POLICE_STANDARD);
    assert(campaignBuilding(&campaign, CAMPAIGN_TOWER)->completed && !campaign.jewels);
    assert(missionPrepare(&mission, &campaign, campaignForced(&campaign)));
    assert(mission.plan.building == CAMPAIGN_STARFORD && mission.crew.mandatoryPlan);
    assert(mission.plan.burglars == 4 && mission.plan.guards == 3 && !mission.slots[0].size);
    for (unsigned i = 1; i < 7; ++i) assert(mission.slots[i].size);
    assert(jobInit(&world, &mission.plan) && jobTick(&world) == CREW_RUNNING);
}

int main(int argc, char **argv)
{
    (void)argv;
    inject = argc > 1;
    replay(50);
    replay(60);
    puts("Tower: PAL/NTSC controls, X3 off, quiet escape without Crown at tick 2120, Starford started");
}
