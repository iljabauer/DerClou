#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void checkStory(void)
{
    GameState game, shortcut, saved;
    gameNew(&game);
    assert(gameValid(&game));
    assert(game.day == 712878 && game.minute == 550 && game.location == 58);
    assert(game.events == GAME_ARRIVED && game.money == 3 && !game.loot);
    assert(gameRelation(&game, GAME_HAS, 174) == 40); // locks
    assert(gameRelation(&game, GAME_HAS, 9501) && gameRelation(&game, GAME_HAS, 9525));
    assert(gameRelation(&game, GAME_JOINED_BY, 9801) && gameRelation(&game, GAME_JOIN, 9801));
    assert(gameRelation(&game, GAME_TAXI, 95) && gameRelation(&game, GAME_TAXI, 152));
    assert(!gameRelation(&game, GAME_KNOWS, GAME_BRIGGS));
    assert(!gameFinish(&game, 190, 215));
    shortcut = game;

    assert(gameMeet(&game) && gameValid(&game));
    assert(game.location == 4 && game.minute == 570 && game.money == 3);
    assert(gameRelation(&game, GAME_KNOWS, GAME_BRIGGS));
    assert(!gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(!gameRelation(&game, GAME_HAS, GAME_KIOSK));
    assert(!gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(!gameMeet(&game) && !gameFinish(&game, 190, 215));

    assert(gameAccept(&game) && gameValid(&game));
    assert(gameAccept(&shortcut) && !memcmp(&game, &shortcut, sizeof(game)));
    assert(game.money == 18 && game.minute == 603 && game.carState == 80);
    assert(game.exactlyness == 255 && game.strike == 5);
    assert(gameRelation(&game, GAME_HAS, GAME_KIOSK));
    assert(gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(gameRelation(&game, GAME_TAXI, 104) && gameRelation(&game, GAME_TAXI, 159));
    assert(!gameRelation(&game, GAME_HAS, GAME_CASH));
    assert(!gameAccept(&game) && !gameFinish(&game, 0, 215));
    assert(!gameFinish(&game, 190, 150)); // SDL incomplete escape, still at register
    assert(!gameFinish(&game, 191, 215) && !gameFinish(&game, 190, 0));
    assert(!gameFinish(&game, 190, 1107) && !memcmp(&game, &shortcut, sizeof(game)));

    // SCRATCHPAD.md: SDL plPlayer's successful solo trace, including end tick.
    assert(gameFinish(&game, 190, 215) && gameValid(&game));
    assert(game.money == 18 && game.loot == 190 && game.ticks == 215 && game.burglaries == 1);
    assert(game.location == 59 && game.day == 712897 && game.minute == 396);
    assert(gameRelation(&game, GAME_HAS, GAME_CASH) == 190);
    assert(gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(!gameRelation(&game, GAME_HAS, GAME_KIOSK));
    assert(!gameRelation(&game, GAME_TAXI, 104) && gameRelation(&game, GAME_TAXI, 106));
    saved = game;
    assert(!gameFinish(&game, 190, 216) && !gameMeet(&game) && !gameAccept(&game));
    assert(!memcmp(&game, &saved, sizeof(game)));

    game.relations = shortcut.relations;
    assert(!gameValid(&game));
    game = saved;
    game.events &= ~GAME_ESCAPED;
    assert(!gameValid(&game) && !gameFinish(&game, 190, 215));
    game = saved;
    game.money += game.loot;
    assert(!gameValid(&game));
    game = shortcut;
    game.relations |= 0x80000000U;
    assert(!gameValid(&game) && !gameFinish(&game, 190, 215));
}

static void checkClock(void)
{
    GameState game;
    gameNew(&game);
    assert(gameAdvance(&game, 890) && game.day == 712879 && !game.minute);
    assert(gameAdvance(&game, 1439) && gameAdvance(&game, 65535));
    assert(game.day == 712925 && game.minute == 734);
    game.minute = 1440;
    assert(!gameValid(&game));
    game.day = 0xffffffffU;
    game.minute = 1400;
    GameState before = game;
    assert(gameValid(&game) && !gameAccept(&game) && !gameAdvance(&game, 40));
    assert(!memcmp(&game, &before, sizeof(game)));
}

int main(void)
{
    checkStory();
    checkClock();
    printf("GameState: %zu bytes; station, Briggs, kiosk, replay guards and clock passed\n", sizeof(GameState));
}
