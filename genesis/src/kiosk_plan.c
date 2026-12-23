#include "kiosk_plan.h"
#include "campaign.h"

int kioskPrepare(KioskPlan *session, const GameState *game)
{
    if (!session || !game || (game->opening && !game->opening->rng) ||
        !gameValid(game) || !(game->events & GAME_ORGANIZED) ||
        (game->events & GAME_ESCAPED)) return 0;
    session->tracks[0] = (CrewTrack){.id = MARKET_MATT};
    session->tracks[1] = (CrewTrack){.id = game->driver};
    session->config = (JobPlan){
        .building = GAME_KIOSK, .tools = game->tools, .tracks = session->tracks,
        .burglars = 2, .uncertainty = 255 - game->exactlyness,
        .rng = game->opening ? game->opening->rng : CAMPAIGN_INITIAL_RNG
    };
    const Campaign *live = game->opening ? game->opening->live : 0;
    if (live)
    {
        for (unsigned i = 0; i < 2; ++i)
        {
            uint16_t id = session->tracks[i].id;
            session->people[i] = *marketPerson(id);
            session->people[i].known = live->contacts.people[id - MARKET_MATT].known;
            session->config.people[i] = &session->people[i];
        }
        session->people[0].popularity = live->contacts.popularity;
    }
    return 1;
}

int kioskImport(Editor *editor, const Plan *quick)
{
    static const uint8_t directions[] = {CREW_UP, CREW_DOWN, CREW_RIGHT, CREW_LEFT};
    if (!editorEditable(editor, 0) || editor->building->id != GAME_KIOSK ||
        editor->actors[0].size || !quick || quick->count > sizeof quick->actions) return 0;
    for (unsigned i = 0; i < quick->count; ++i)
    {
        unsigned step = quick->actions[i];
        if (step >= NO_ACTION) return 0;
        CrewAction action = {.ticks = planDuration[step]};
        if (step < OPEN_DOOR)
        {
            action.type = CREW_GO;
            action.target = directions[step];
            // Import a long walk with one append, even on a full 1,024-step plan.
            while (i + 1 < quick->count && quick->actions[i + 1] == step)
            {
                ++i;
                ++action.ticks;
            }
        }
        else
        {
            action.type = step == TAKE_CASH ? CREW_TAKE : CREW_USE;
            action.target = step == OPEN_DOOR ? 20032 : 20039;
            action.param = step == TAKE_CASH ? GAME_CASH : GAME_CROWBAR;
        }
        if (!editorAppend(editor, 0, action)) return 0;
    }
    return 1;
}
