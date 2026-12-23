#ifndef CLOU_KIOSK_TRACE_H
#define CLOU_KIOSK_TRACE_H

#include "game.h"
#include "job.h"

// Host-only register route. Give the panel diagnostic and the portable
// regressions the same track bytes as the shared planner.
static inline int registerPlan(Job *job, const JobPlan *plan, unsigned steps)
{
    static const CrewAction route[] = {
        {CREW_GO, 23, CREW_RIGHT, 0}, {CREW_GO, 5, CREW_UP, 0},
        {CREW_USE, 45, 20032, GAME_CROWBAR}, {CREW_GO, 32, CREW_UP, 0},
        {CREW_GO, 5, CREW_RIGHT, 0}, {CREW_USE, 30, 20039, GAME_CROWBAR},
        {CREW_TAKE, 9, 20039, GAME_CASH}, {CREW_GO, 5, CREW_LEFT, 0},
        {CREW_GO, 37, CREW_DOWN, 0}, {CREW_GO, 23, CREW_LEFT, 0}
    };
    static uint8_t bytes[96], wait[3];
    if (steps > sizeof route / sizeof *route || plan->burglars != 2 || plan->guards) return 0;
    CrewTrack tracks[] = {{.id = MARKET_MATT, .data = bytes}, {.id = plan->tracks[1].id, .data = wait}};
    unsigned ticks = 0;
    for (unsigned i = 0; i < steps; ++i)
    {
        uint16_t n = crewWrite(bytes + tracks[0].size, sizeof bytes - tracks[0].size, route[i]);
        if (!n) return 0;
        tracks[0].size += n;
        ticks += route[i].ticks;
    }
    tracks[1].size = crewWrite(wait, sizeof wait, (CrewAction){CREW_WAIT, ticks, 0, 0});
    JobPlan replay = *plan;
    replay.tracks = tracks;
    return tracks[1].size && jobInit(job, &replay);
}

// Tests linking game.c alone can supply the recorded 215-tick evidence.
static inline int registerReplay(GameState *game)
{
    GameReplay replay = {.count = 2, .mood = 220, .known = {200, 20},
                         .people = {{130, 0, 84, 44, 174}, {0, 214, 0, 64, 174}}};
    return gameStageReplay(game, 190, 215, &replay);
}

#endif
