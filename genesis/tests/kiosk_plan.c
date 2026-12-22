#include "kiosk_plan.h"
#include <assert.h>
#include <stdio.h>

static Editor editor;
static Job job;

// Import every prefix, including the frame before and after each interaction.
static void check(const GameState *game, const Plan *quick)
{
    KioskPlan session;
    assert(kioskPrepare(&session, game));
    JobPlan *config = &session.config;
    assert(config->burglars == (game->driver ? 2 : 1));
    assert(config->tracks[1].id == game->driver);
    assert(config->tools == (game->driver ? game->tools :
           marketInitial.owned.tools | (1UL << (GAME_CROWBAR - MARKET_TOOL))));
    assert(editorInit(&editor, GAME_KIOSK, config->tracks, config->burglars));
    assert(kioskImport(&editor, quick));
    assert(editor.actors[0].ticks == quick->end.ticks);
    assert(editorTracks(&editor, session.tracks) == config->burglars);
    assert(jobInit(&job, config));
    for (unsigned n = 0; n < quick->end.ticks; ++n) assert(jobTick(&job) == CREW_RUNNING);
    assert(jobTick(&job) == CREW_FINISHED && !job.skipped);
    assert(job.crew.actors[0].x == quick->end.x && job.crew.actors[0].y == quick->end.y);
    assert(jobLoot(&job, GAME_CASH) == quick->end.loot);
    assert(!!(jobState(&job, 20032) & CREW_OPENED) == (quick->end.landscape >= INSIDE));
    assert(!!(jobState(&job, 20039) & CREW_OPENED) == (quick->end.landscape == REGISTER_OPEN));
    if (game->driver)
    {
        assert(!session.tracks[1].size && editorEditable(&editor, 1));
        assert(editorAppend(&editor, 1, (CrewAction){CREW_WAIT, 90, 0, 0}));
    }
    if (quick->count) assert(editorUndo(&editor, 0));
}

int main(void)
{
    GameState solo, team;
    KioskPlan session;
    gameNew(&solo);
    team = solo;
    assert(!kioskPrepare(&session, &solo));
    assert(gameAccept(&solo));
    assert(gameAdvance(&team, 77) && gamePub(&team, 0) && gameAccept(&team));
    assert(!kioskPrepare(&session, &team));
    MarketShop shop = marketInitial;
    uint32_t money = team.money;
    assert(marketBuy(&shop, &money, GAME_CROWBAR, 0) == MARKET_OK);
    assert(marketBuy(&shop, &money, 9503, 0) == MARKET_OK);
    assert(gameOrganize(&team, money, shop.owned.tools, team.cars, 9840, 53, 168));
    Plan quick;
    planReset(&quick);
    check(&solo, &quick);
    check(&team, &quick);
    static const unsigned route[][2] = {
        {GO_RIGHT,23}, {GO_UP,5}, {OPEN_DOOR,1}, {GO_UP,32}, {GO_RIGHT,5},
        {OPEN_TILL,1}, {TAKE_CASH,1}, {GO_LEFT,5}, {GO_DOWN,37}, {GO_LEFT,23}
    };
    for (unsigned i = 0; i < sizeof route / sizeof *route; ++i)
        for (unsigned n = 0; n < route[i][1]; ++n)
        {
            assert(planRecord(&quick, route[i][0]));
            check(&solo, &quick);
            check(&team, &quick);
        }
    assert(quick.end.ticks == 214 && jobAtCar(&job) && job.crew.ticks == 215);
    assert(gameFinish(&team, 190, 215) && !kioskPrepare(&session, &team));
    planReset(&quick);
    for (unsigned i = 0; i < sizeof quick.actions; ++i)
        assert(planRecord(&quick, i & 1 ? GO_LEFT : GO_RIGHT));
    assert(editorInit(&editor, GAME_KIOSK, (CrewTrack[]){{.id = MARKET_MATT}}, 1));
    assert(kioskImport(&editor, &quick) && editor.used == 4096);
    puts("Kiosk: every prefix of the solo and adventure plans imported; full track fits");
}
