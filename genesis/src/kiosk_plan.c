#include "kiosk_plan.h"

static uint16_t draw(void *context, uint16_t limit)
{
    KioskPlan *session = context;
    return crewDraw(&session->seed, limit);
}

int kioskPrepare(KioskPlan *session, const GameState *game)
{
    if (!session || !game || !gameValid(game) || !(game->events & GAME_ACCEPTED) ||
        (game->events & GAME_ESCAPED)) return 0;
    int adventure = game->events & GAME_ADVENTURE;
    if (adventure && !(game->events & GAME_ORGANIZED)) return 0;
    // The pub shortcut supplies the crowbar in addition to hand and foot.
    uint32_t tools = adventure ? game->tools :
        marketInitial.owned.tools | (1UL << (GAME_CROWBAR - MARKET_TOOL));
    session->seed = game->day ^ (game->minute * 257UL) ^ GAME_KIOSK;
    session->tracks[0] = (CrewTrack){.id = MARKET_MATT};
    session->tracks[1] = (CrewTrack){.id = game->driver};
    session->config = (JobPlan){
        .building = GAME_KIOSK, .tools = tools, .tracks = session->tracks,
        .burglars = adventure ? 2 : 1, .uncertainty = 255 - game->exactlyness,
        .lookoutSeed = (uint16_t)session->seed, .context = session, .randomBelow = draw
    };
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
