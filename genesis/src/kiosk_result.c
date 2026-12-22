#include "kiosk_result.h"
#include "police.h"

int kioskFinishPlan(GameState *game, const Job *world)
{
    if (!game || !world || !(game->events & GAME_ACCEPTED) || (game->events & GAME_ESCAPED) ||
        ((game->events & GAME_ADVENTURE) && !(game->events & GAME_ORGANIZED))) return 0;

    const Crew *crew = &world->crew;
    const JobPlan *plan = &world->plan;
    unsigned count = game->driver ? 2 : 1;
    GameU32 tools = (game->events & GAME_ADVENTURE) ? game->tools :
                    marketInitial.owned.tools | (1UL << (GAME_CROWBAR - MARKET_TOOL));
    if (crew->result != CREW_FINISHED || crew->job != &world->scheduler ||
        plan->building != GAME_KIOSK || world->building != buildingFind(GAME_KIOSK) ||
        world->start != buildingFloor(world->building, 0) || plan->burglars != count ||
        plan->guards || plan->tracks != world->tracks || (plan->tools & ~tools) ||
        crew->job->burglars != count || crew->job->tracks != world->tracks ||
        world->tracks[0].id != MARKET_MATT || (game->driver && world->tracks[1].id != game->driver) ||
        (!(crew->flags & CREW_EMERGENCY) && !jobAtCar(world))) return 0;

    // The safe's £90 and £100 in cigars also total £190. The opening
    // dealer scene settles only the register cash, carried by either actor.
    GameU32 cash = jobLoot(world, GAME_CASH);
    if (jobLoot(world, 0) != cash) return 0;
    for (unsigned i = 0; i < world->start->linkCount; ++i)
        if (world->owner[i] > count && world->owner[i] <= CREW_BURGLARS) return 0;

    GameReplay replay = {.count = count, .flags = crew->flags, .alarmSecond = crew->alarmSecond,
                         .calls = crew->calls, .mood = world->lookout.mood};
    for (unsigned i = 0; i < count; ++i)
    {
        const CrewActor *a = &crew->actors[i];
        if (a->area != world->start->id || (!a->ended && !(crew->flags & CREW_EMERGENCY))) return 0;
        replay.people[i] = (GameTrail){a->walkTicks, a->waitTicks, a->workTicks, a->x, a->y};
        replay.known[i] = world->lookout.known[i];
    }

    // A finished track can still lose the car chase or be betrayed during
    // questioning. Losing the only car also deadlocks this opening job.
    // Resolve before consuming access, time or the cash award.
    static PoliceReport report;
    GameState next = *game;
    uint8_t share;
    if (!gameStageReplay(&next, cash, crew->ticks, &replay) ||
        policeKioskResult(&report, &next, &share) != POLICE_ESCAPED || report.caught || report.carFound) return 0;
    *game = next;
    return 1;
}
