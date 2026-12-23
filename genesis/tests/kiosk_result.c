#include "kiosk_result.h"
#include "police.h"
#include "campaign.h"
#include "random_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { JUSTIN = 9840 };
static Job world;
static uint8_t bytes[2][128];

static GameState prepare(void)
{
    GameState game;
    gameNew(&game);
    assert(gameAdvance(&game, 77) && gamePub(&game, 0) && gameAccept(&game));
    MarketInventory items = {game.tools, game.cars};
    marketSet(&items, GAME_CROWBAR, 1);
    assert(gameOrganize(&game, 12, items.tools, items.cars, JUSTIN, 53, 159));
    return game;
}

static void add(CrewTrack *t, unsigned slot, CrewAction a)
{
    uint16_t n = crewWrite(bytes[slot] + t->size, sizeof bytes[slot] - t->size, a);
    assert(n);
    t->size += n;
}

static void init(const GameState *game, CrewTrack tracks[2])
{
    JobPlan plan = {.building = GAME_KIOSK, .tracks = tracks, .burglars = 2, .tools = game->tools,
                    .rng = game->opening ? game->opening->rng : 0};
    assert(jobInit(&world, &plan));
}

// The driver starts ten steps closer to the door and can do the whole job.
static void start(const GameState *game, unsigned thief, unsigned wait, unsigned partnerWait)
{
    CrewTrack tracks[2] = {{.id = MARKET_MATT, .data = bytes[0]}, {.id = game->driver, .data = bytes[1]}};
    CrewAction steps[] = {
        {CREW_GO, thief ? 13 : 23, CREW_RIGHT, 0}, {CREW_GO, 5, CREW_UP, 0},
        {CREW_USE, 45, 20032, GAME_CROWBAR}, {CREW_GO, 32, CREW_UP, 0},
        {CREW_GO, 5, CREW_RIGHT, 0}, {CREW_USE, 30, 20039, GAME_CROWBAR},
        {CREW_TAKE, 9, 20039, GAME_CASH}, {CREW_GO, 5, CREW_LEFT, 0},
        {CREW_GO, 37, CREW_DOWN, 0}, {CREW_GO, thief ? 13 : 23, CREW_LEFT, 0}
    };
    if (!gameRelation(game, GAME_HAS, GAME_CROWBAR))
    {
        steps[2].param = 9504; // axe
        steps[5].param = 9503; // hammer
    }
    if (wait) add(&tracks[thief], thief, (CrewAction){CREW_WAIT, wait, 0, 0});
    for (unsigned i = 0; i < sizeof steps / sizeof *steps; ++i) add(&tracks[thief], thief, steps[i]);
    if (partnerWait) add(&tracks[!thief], !thief, (CrewAction){CREW_WAIT, partnerWait, 0, 0});
    init(game, tracks);
}

static void run(void)
{
    while (jobTick(&world) == CREW_RUNNING) assert(world.crew.ticks < 70000);
    assert(world.crew.result == CREW_FINISHED && jobAtCar(&world) && !world.skipped);
}

static void finish(void)
{
    run();
    assert(jobLoot(&world, GAME_CASH) == 190 && !jobLoot(&world, GAME_CIGARS));
}

static void reject(GameState *game)
{
    GameState before = *game;
    Job original = world;
    unsigned long rng = game->opening ? game->opening->rng : 0;
    assert(!kioskFinishPlan(game, &world));
    assert(!memcmp(game, &before, sizeof before) && !memcmp(&world, &original, sizeof original));
    if (game->opening) assert(game->opening->rng == rng);
}

static void sequence(int quick)
{
    GameState game = prepare();
    Opening opening = {.rng = CAMPAIGN_INITIAL_RNG};
    game.opening = &opening;
    uint32_t expected = opening.rng;
    if (quick)
    {
        assert(!kioskFinishQuick(&game, 190, 1) && opening.rng == expected);
        assert(kioskFinishQuick(&game, 190, 215));
        assert(!kioskFinishQuick(&game, 190, 215));
    }
    else
    {
        start(&game, 0, 0, 214);
        finish();
        assert(opening.rng == expected);
        world.crew.flags = CREW_QUIET | CREW_PATROL;
        world.crew.alarmSecond = 20;
        reject(&game); // a lost chase publishes neither playback nor police draws
        world.crew.flags = world.crew.alarmSecond = 0;
        for (unsigned i = 0; i < 490; ++i) gameDraw(&expected, 1);
        assert(world.plan.rng == expected);
        assert(kioskFinishPlan(&game, &world));
        reject(&game);
    }
    assert(game.policeRng == expected && !policeKioskCommit(&game, expected));
    for (unsigned i = 0; i < (quick ? 42u : 43u); ++i) gameDraw(&expected, 1);
    assert(expected == (quick ? 0x66bb3273UL : 0x5f3208d2UL) && opening.rng == expected);
    // Both the inquiry and chapter import read the original report, even
    // when another gameplay draw intervenes (for example a dealer quote).
    for (unsigned review = 0; review < 2; ++review)
    {
        PoliceReport report;
        uint8_t share;
        assert(policeKioskResult(&report, &game, &share) == POLICE_ESCAPED);
        assert(!report.caught && !report.carFound && share == 62 && report.minutes == (quick ? 20 : 13));
        assert(opening.rng == expected);
        if (!review)
        {
            assert(gameClear(&game, share, 251 + report.minutes));
            gameDraw(&expected, 255);
            opening.rng = expected;
        }
    }
}

// desktop/kiosk.c: Justin takes both safe items, Matt takes the other routes.
// Also try each cash source separately and leave the dropped cash behind.
enum { SAFE = 1, CIGARS = 2, TILL = 4, DROP = 8, HANDOFF = 16 };

static void haul(unsigned route, unsigned ticks, unsigned cash, unsigned cigars)
{
    GameState game = prepare();
    CrewTrack tracks[2] = {{.id = MARKET_MATT, .data = bytes[0]}, {.id = JUSTIN, .data = bytes[1]}};
    unsigned thief = route == (SAFE | CIGARS);
    unsigned across = thief ? 13 : 23;
    if (!route) add(&tracks[0], 0, (CrewAction){CREW_WAIT, 3, 0, 0});
    else
    {
        CrewTrack *t = &tracks[thief];
        add(t, thief, (CrewAction){CREW_GO, across, CREW_RIGHT, 0});
        add(t, thief, (CrewAction){CREW_GO, 5, CREW_UP, 0});
        add(t, thief, (CrewAction){CREW_USE, 45, 20032, GAME_CROWBAR});
        add(t, thief, (CrewAction){CREW_GO, 39, CREW_UP, 0});
        add(t, thief, (CrewAction){CREW_USE, 24, 20036, GAME_CROWBAR});
        if (thief) add(t, thief, (CrewAction){CREW_TAKE, 9, 20036, GAME_CIGARS});
        if (route & SAFE) add(t, thief, (CrewAction){CREW_TAKE, 9, 20036, GAME_CASH});
        if (!thief && (route & CIGARS)) add(t, thief, (CrewAction){CREW_TAKE, 9, 20036, GAME_CIGARS});
        if (route & DROP)
        {
            add(t, thief, (CrewAction){CREW_CLOSE, 9, 20036, 0});
            add(t, thief, (CrewAction){CREW_OPEN, 9, 20036, 0});
        }
        add(t, thief, (CrewAction){CREW_GO, 7, CREW_DOWN, 0});
        if (route & TILL)
        {
            add(t, thief, (CrewAction){CREW_GO, 5, CREW_RIGHT, 0});
            add(t, thief, (CrewAction){CREW_USE, 30, 20039, GAME_CROWBAR});
            add(t, thief, (CrewAction){CREW_TAKE, 9, 20039, GAME_CASH});
            if (route & DROP) add(t, thief, (CrewAction){CREW_DROP, 9, JOB_FIRST_BAG, GAME_CASH});
            add(t, thief, (CrewAction){CREW_GO, 5, CREW_LEFT, 0});
        }
        add(t, thief, (CrewAction){CREW_GO, 37, CREW_DOWN, 0});
        add(t, thief, (CrewAction){CREW_GO, across, CREW_LEFT, 0});
        add(&tracks[!thief], !thief, (CrewAction){CREW_WAIT, 180, 0, 0});
        if (route & HANDOFF)
        {
            add(&tracks[1], 1, (CrewAction){CREW_GO, 13, CREW_RIGHT, 0});
            add(&tracks[1], 1, (CrewAction){CREW_GO, 33, CREW_UP, 0});
            add(&tracks[1], 1, (CrewAction){CREW_WAIT, 9, 0, 0});
            add(&tracks[1], 1, (CrewAction){CREW_TAKE, 9, JOB_FIRST_BAG, GAME_CASH});
            add(&tracks[1], 1, (CrewAction){CREW_GO, 33, CREW_DOWN, 0});
            add(&tracks[1], 1, (CrewAction){CREW_GO, 13, CREW_LEFT, 0});
        }
    }
    init(&game, tracks);
    run();
    assert(world.crew.ticks == ticks && jobLoot(&world, GAME_CASH) == cash &&
           jobLoot(&world, GAME_CIGARS) == cigars);
    if (route & HANDOFF)
        for (unsigned i = 0; i < world.start->linkCount; ++i)
            if (buildingLink(world.start, i)->target == GAME_CASH) assert(world.owner[i] == 2);
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(game.burglaries == 1 && game.ticks == ticks && !gameRelation(&game, GAME_HAS, GAME_KIOSK));
    assert(game.loot == cash && gameRelation(&game, GAME_HAS, GAME_CASH) == cash);
    assert(game.cigars == cigars && gameRelation(&game, GAME_HAS, GAME_CIGARS) == cigars);
    reject(&game);
    PoliceReport report;
    uint8_t share;
    assert(policeKioskResult(&report, &game, &share) == POLICE_ESCAPED);
    assert(gameClear(&game, share, 251 + report.minutes) && gameValid(&game));
    GameU32 balance = game.money + marketPayout(cash, share);
    assert(!gameSettle(&game, balance + 1));
    if (cash) assert(gameSettle(&game, balance));
    assert(!!(game.events & GAME_SETTLED) == !!cash && (game.events & GAME_CLEARED));
    assert(game.replay.cash == cash && game.replay.cigars == cigars);
    assert(game.money == balance && !game.loot && game.cigars == cigars && gameValid(&game));
    assert(!gameRelation(&game, GAME_HAS, GAME_CASH) && gameRelation(&game, GAME_HAS, GAME_CIGARS) == cigars);
    assert(!gameSettle(&game, balance + 1) && gameAdvance(&game, 1));
    reject(&game);
}

static void adventure(void)
{
    GameState game = prepare();
    start(&game, 0, 0, 214);
    finish();
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(game.ticks == 215 && game.minute == 622 && game.loot == 190 && game.burglaries == 1);
    reject(&game);
    memset(&world, 0, sizeof world); // the floor and tracks can be reused before inquiry
    PoliceReport report;
    uint8_t share;
    assert(policeKioskResult(&report, &game, &share) == POLICE_ESCAPED);
    assert(share == 62 && report.minutes == 11 && report.people[0].knownToPolice == 26 &&
           report.people[1].knownToPolice == 15);
    assert(gameClear(&game, share, 251 + report.minutes) && gameAdvance(&game, 8));
    assert(gameSettle(&game, 129) && gameValid(&game) && game.minute == 892);

    game = prepare();
    start(&game, 0, 0, 0);
    finish();
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(policeKioskResult(&report, &game, &share) == POLICE_ESCAPED);
    assert(!report.people[1].knownToPolice && report.minutes == 14);

    game = prepare();
    start(&game, 1, 1200, 0);
    finish();
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(game.ticks > 1106 && game.ticks == world.crew.ticks);
    assert(policeKioskResult(&report, &game, &share) == POLICE_ESCAPED);
    assert(!report.people[0].knownToPolice && report.people[1].trail[POLICE_WAIT] &&
           report.people[1].trail[POLICE_WALK] && report.people[1].trail[POLICE_WORK]);
    assert(gameClear(&game, share, 251 + report.minutes) && gameValid(&game));
    GameState broken = game;
    broken.ticks = 215;
    assert(!gameValid(&broken));
    broken = game;
    broken.replay.people[1].wait = UINT32_MAX;
    assert(!gameValid(&broken));
    broken = game;
    broken.replay.count = 1;
    assert(!gameValid(&broken));
}

static void alternative(void)
{
    GameState game;
    gameNew(&game);
    assert(gameAdvance(&game, 77) && gamePub(&game, 0) && gameAccept(&game));
    MarketInventory items = {game.tools, game.cars};
    marketSet(&items, 9504, 1);
    assert(!gameKioskTools(items.tools));
    marketSet(&items, 9503, 1);
    assert(gameKioskTools(items.tools));
    assert(gameOrganize(&game, 11, items.tools, items.cars, JUSTIN, 53, 168));
    assert(!gameRelation(&game, GAME_HAS, GAME_CROWBAR) && !gameFinish(&game, 190, 215));
    start(&game, 1, 0, 180);
    finish();
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(game.replay.people[0].wait == 180 && !game.replay.people[0].work);
    assert(game.replay.people[1].work == 93 + 45 + 9 && game.ticks == 258);
}

static void retry(void)
{
    GameState game = prepare();
    start(&game, 0, 0, 0);
    assert(!kioskFinishPlan(NULL, &world) && !kioskFinishPlan(&game, NULL));
    reject(&game);
    world.crew.flags = CREW_EMERGENCY;
    world.crew.result = CREW_FINISHED;
    reject(&game); // replay has not started
    start(&game, 0, 0, 0);
    assert(jobTick(&world) == CREW_RUNNING);
    world.crew.flags = CREW_EMERGENCY;
    world.crew.result = CREW_FINISHED;
    GameState early = game;
    assert(kioskFinishPlan(&early, &world) && gameValid(&early) && !early.loot && !early.cigars);
    world.owner[1] = UINT8_MAX;
    reject(&game);
    start(&game, 0, 0, 0);
    finish();
    // Replace the register with both safe items. The total is still 190.
    for (unsigned i = 0; i < world.start->linkCount; ++i)
        world.owner[i] = buildingLink(world.start, i)->offset == 36;
    assert(jobLoot(&world, 0) == 190 && jobLoot(&world, GAME_CASH) == 90);
    reject(&game); // the safe was never unlocked
    start(&game, 0, 0, 0);
    finish();
    world.tracks[1].id = MARKET_MALOYA;
    reject(&game);
    world.tracks[1].id = JUSTIN;
    world.crew.result = CREW_CAUGHT;
    reject(&game);
    world.crew.result = CREW_FINISHED;
    world.crew.flags = CREW_QUIET | CREW_PATROL;
    world.crew.alarmSecond = 20;
    reject(&game); // reached the car but the Fiat loses the chase
    start(&game, 0, 0, 0);
    for (unsigned i = 0; i < 149; ++i) assert(jobTick(&world) == CREW_RUNNING);
    assert(!jobAtCar(&world) && jobLoot(&world, GAME_CASH) == 190);
    reject(&game);
    world.crew.result = CREW_FINISHED;
    reject(&game); // stopped inside without confirming flight
    world.crew.flags = CREW_EMERGENCY;
    assert(kioskFinishPlan(&game, &world) && gameValid(&game) && game.ticks == 149);
    PoliceReport report;
    uint8_t share;
    assert(policeKioskResult(&report, &game, &share) == POLICE_ESCAPED);
    assert(report.flags == POLICE_EMERGENCY && report.people[0].trail[POLICE_WALK] >= 80 &&
           !report.people[1].trail[POLICE_WAIT]);
}

static void longWait(void)
{
    GameState game = prepare();
    start(&game, 0, UINT16_MAX, 0);
    finish();
    world.plan.burglars = 1;
    reject(&game);
    world.plan.burglars = 2;
    assert(kioskFinishPlan(&game, &world) && gameValid(&game));
    assert(game.ticks == UINT16_MAX + 215UL && game.loot == 190 && game.minute == 622);
    reject(&game);
}

int main(void)
{
    sequence(0);
    sequence(1);
    adventure();
    alternative();
    haul(SAFE | CIGARS, 202, 90, 100);
    haul(SAFE, 213, 90, 0);
    haul(CIGARS, 213, 0, 100);
    haul(SAFE | TILL, 262, 280, 0);
    haul(CIGARS | TILL, 262, 190, 100);
    haul(SAFE | CIGARS | TILL, 271, 280, 100);
    haul(SAFE | CIGARS | TILL | DROP, 298, 0, 100);
    haul(SAFE | CIGARS | TILL | DROP | HANDOFF, 298, 280, 100);
    haul(0, 4, 0, 0);
    retry();
    longWait();
    puts("Kiosk settlement: safe, till, handoff, empty escape, long waits, flight, failed chase and retry passed");
}
