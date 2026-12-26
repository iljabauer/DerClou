// Host link as for tests/tower.c. Compare the same steel door and crew with
// A's automatic power drill and the slower brace selected through Z.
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
static unsigned short pad[3000];
static unsigned frame, length, choices, replayed, quiet;
static uint16_t duration;
static uint8_t noise;

void panelClear(void) {}
void panelShow(void) {}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    assert(frame < length);
    if (world.plan.randomBelow && frame && pad[frame - 1] == PAD_C && !pad[frame])
    {
        unsigned tick = world.crew.ticks;
        if (tick == 765)
            assert(!quiet && world.crew.flags == (CREW_QUIET | CREW_LOUD));
        else
            assert((tick == 136 || tick == 387) && !world.crew.flags);
    }
    return pad[frame++];
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)color;
    assert(x + strlen(text) <= 40 && y < 8);
    if (y != 2 || x != 12) return;
    // Matt cannot use the explosives or electric hammer. Left and Right
    // must both wrap between the two remaining legal tools.
    assert(!strcmp(text, choices % 2 ? "Bohrwinde" : "Bohrmaschine"));
    ++choices;
    assert(world.crew.ticks == 762 && !world.crew.flags);
}

void plannerDraw(const Job *j, unsigned short slot)
{
    const CrewActor *a = &j->crew.actors[slot];
    assert(!slot && !j->skipped);
    if (a->action.type != CREW_USE || a->action.target != 430142) return;
    assert(a->action.param == (quiet ? 9513u : 9512u));
    if (j->plan.randomBelow)
    {
        assert(a->action.ticks == duration && a->noise == noise);
        replayed = 1;
    }
    else
    {
        duration = a->action.ticks;
        noise = a->noise;
    }
}

static void hold(unsigned short key, unsigned frames)
{
    assert(length + frames <= sizeof pad / sizeof *pad);
    while (frames--) pad[length++] = key;
}

static void tap(unsigned short key) { hold(key, 1); hold(0, 1); }
static void walk(unsigned short key, unsigned steps) { while (steps--) tap(key); }

static void run(unsigned manual)
{
    campaignInit(&campaign);
    campaign.phase = CAMPAIGN_SOUTH;
    campaignEnterSouth(&campaign, 0, 0);
    for (unsigned i = 0; i < 11; ++i) campaignSouth(&campaign, 210);
    gameDraw(&campaign.rng, 120); // Southampton Plan
    assert(missionPrepare(&mission, &campaign, campaignForced(&campaign)));
    quiet = manual;
    frame = length = choices = replayed = 0;
    // Pass the east patrol, then climb to the steel door at (306,76).
    for (unsigned i = 0; i < 5; ++i)
    {
        tap(PAD_C); tap(PAD_DOWN);
        if (!i) walk(PAD_RIGHT,4);
        if (i >= 2) tap(PAD_LEFT);
        tap(PAD_A); hold(0,12);
    }
    walk(PAD_LEFT,11); walk(PAD_UP,4); walk(PAD_RIGHT,116); walk(PAD_UP,32);
    walk(PAD_RIGHT,15); walk(PAD_UP,8); walk(PAD_RIGHT,16); walk(PAD_UP,35);
    tap(PAD_Z); // stairs appear as a single action
    tap(PAD_A); walk(PAD_LEFT,5); walk(PAD_DOWN,1);
    tap(PAD_Z); tap(PAD_LEFT); tap(PAD_B); // cancel without recording
    if (manual)
    {
        hold(PAD_Z, 2); hold(0, 1);
        tap(PAD_RIGHT); tap(PAD_RIGHT); tap(PAD_LEFT);
    }
    tap(PAD_A); hold(0, 32);
    tap(PAD_A); // open the unlocked door
    tap(PAD_START); tap(PAD_START); hold(PAD_A, 1);
    // Same two false warnings as tower.c, then the drill's quiet alarm.
    hold(PAD_C, (136 * 60 + 95) / 96);
    hold(0, 1);
    hold(PAD_C, ((387 - 136) * 60 - 3 + 95) / 96);
    hold(0, 1);
    if (!manual)
    {
        hold(PAD_C, ((765 - 387) * 60 - 3 + 95) / 96);
        hold(0, 1);
    }
    hold(PAD_C, 510);
    assert(playPlan(&mission.plan, 60, &world) == 1);
    assert(choices == (manual ? 6u : 2u) && replayed);
    assert(world.lookout.warningCount == 2 && world.lookout.deriTime == 27);
    assert(jobState(&world, 430142) & CREW_OPENED);
    assert(world.crew.ticks == 762u + duration + 21 + 1);
    assert(world.crew.flags == (CREW_EMERGENCY | (manual ? 0 : CREW_QUIET | CREW_LOUD)));
    printf("Tower door: %s %u ticks, noise %u, flags %x\n",
           marketTool(manual ? 9513 : 9512)->name, duration, noise, world.crew.flags);
}

int main(void)
{
    run(0);
    unsigned drill = duration, loud = noise;
    run(1);
    assert(duration > drill && noise < loud);
}
