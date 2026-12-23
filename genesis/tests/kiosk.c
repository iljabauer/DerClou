// Host regression against the SDL plPlayer trace in SCRATCHPAD.md.
#include <assert.h>
#include <stdio.h>
#include "kiosk_trace.h"

enum { GO_RIGHT, GO_UP, OPEN_DOOR, OPEN_TILL, TAKE_CASH, GO_LEFT, GO_DOWN };
enum { LOCKED, INSIDE, REGISTER_OPEN };

static const struct
{
    unsigned short action, count, ticks, x, y, state, loot;
} route[] = {
    {GO_RIGHT, 23, 23, 90, 174, LOCKED, 0},
    {GO_UP, 5, 28, 90, 164, LOCKED, 0},
    {OPEN_DOOR, 1, 73, 90, 164, INSIDE, 0},
    {GO_UP, 32, 105, 90, 100, INSIDE, 0},
    {GO_RIGHT, 5, 110, 100, 100, INSIDE, 0},
    {OPEN_TILL, 1, 140, 100, 100, REGISTER_OPEN, 0},
    {TAKE_CASH, 1, 149, 100, 100, REGISTER_OPEN, 190},
    {GO_LEFT, 5, 154, 90, 100, REGISTER_OPEN, 190},
    {GO_DOWN, 37, 191, 90, 174, REGISTER_OPEN, 190},
    {GO_LEFT, 23, 214, 44, 174, REGISTER_OPEN, 190},
};

int main(void)
{
    static Job job;
    CrewTrack tracks[] = {{.id = MARKET_MATT}, {.id = 9840}};
    JobPlan plan = {.building = GAME_KIOSK, .tracks = tracks, .burglars = 2,
                    .tools = 1u << (GAME_CROWBAR - MARKET_TOOL)};
    for (unsigned n = 1; n <= 10; ++n)
    {
        assert(registerPlan(&job, &plan, n));
        for (unsigned i = 0; i < n; ++i)
        {
            while (job.crew.ticks < route[i].ticks) assert(jobTick(&job) == CREW_RUNNING);
            const CrewActor *matt = &job.crew.actors[0];
            assert(matt->x == route[i].x && matt->y == route[i].y && !job.skipped);
            assert(jobLoot(&job, GAME_CASH) == route[i].loot);
            assert(!!(jobState(&job, 20032) & CREW_OPENED) == (route[i].state >= INSIDE));
            assert(!!(jobState(&job, 20039) & CREW_OPENED) == (route[i].state == REGISTER_OPEN));
            if (i == 1) assert(!jobCanMove(&job, 0, CREW_UP));
        }
        assert(jobTick(&job) == CREW_FINISHED && job.crew.ticks == route[n-1].ticks + 1U);
        if (n == 7) assert(!jobAtCar(&job) && job.crew.ticks == 150);
        if (n == 10) assert(jobAtCar(&job) && job.crew.ticks == 215);
    }
    puts("Kiosk: all ten SDL register prefixes, collision, incomplete and completed escape passed");
}
