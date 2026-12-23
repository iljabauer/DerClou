#include "kiosk_result.h"
#include "police.h"

int kioskFinishPlan(GameState *game, const Job *world)
{
    if (!game || !world || !(game->events & GAME_ORGANIZED) || (game->events & GAME_ESCAPED)) return 0;

    const Crew *crew = &world->crew;
    const JobPlan *plan = &world->plan;
    const unsigned count = plan->burglars;
    if (crew->result != CREW_FINISHED || crew->job != &world->scheduler ||
        plan->building != GAME_KIOSK || world->building != buildingFind(GAME_KIOSK) ||
        world->start != buildingFloor(world->building, 0) || count < 2 || count > CREW_BURGLARS ||
        plan->guards || plan->tracks != world->tracks || (plan->tools & ~game->tools) ||
        crew->job->burglars != count || crew->job->tracks != world->tracks ||
        (!(crew->flags & CREW_EMERGENCY) && !jobAtCar(world))) return 0;
    for (unsigned i = 0; i < count; ++i)
        if (world->tracks[i].id != game->people[i]) return 0;

    // Both containers total £190. Count carried links by ID, even after
    // a handoff. A closed container remains unlocked. Dropped bags stay behind.
    GameU32 cash = 0, cigars = 0;
    for (unsigned i = 0; i < world->start->linkCount; ++i)
    {
        unsigned owner = world->owner[i];
        if (owner > CREW_BURGLARS + JOB_BAGS) return 0;
        if (!owner || owner > CREW_BURGLARS) continue;
        const BuildingLink *link = buildingLink(world->start, i);
        if (owner > count || link->kind != BUILDING_LOOT ||
            !(jobState(world, world->start->base + link->offset) & BUILDING_UNLOCKED)) return 0;
        if (link->target == GAME_CASH) cash += link->value;
        else if (link->target == GAME_CIGARS) cigars += link->value;
        else return 0;
    }
    if (cigars > UINT16_MAX) return 0;

    GameReplay replay = {.count = count, .flags = crew->flags, .alarmSecond = crew->alarmSecond,
                         .calls = crew->calls, .mood = world->lookout.mood, .cigars = cigars};
    for (unsigned i = 0; i < count; ++i)
    {
        const CrewActor *a = &crew->actors[i];
        if (a->area != world->start->id || (!a->ended && !(crew->flags & CREW_EMERGENCY))) return 0;
        replay.people[i] = (GameTrail){a->walkTicks, a->waitTicks, a->workTicks, a->x, a->y};
        replay.known[i] = world->lookout.known[i];
    }

    // A finished track can still lose the car chase or be betrayed during
    // questioning. Losing the only car also deadlocks this opening job.
    // Resolve before consuming access, time or awarding either item.
    GameState next = *game;
    if (!gameStageReplay(&next, cash, crew->ticks, &replay) ||
        !policeKioskCommit(&next, plan->rng)) return 0;
    *game = next;
    return 1;
}
