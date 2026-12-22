#include "game.h"
#include "market.h"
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
    assert(game.relations == 0x7ffffU && !game.tools && !game.cars && !game.driver && !game.share);
    assert(gameAccept(&shortcut) && !memcmp(&game, &shortcut, sizeof(game)));
    assert(game.money == 18 && game.minute == 603 && game.carState == 80);
    assert(game.exactlyness == 255 && game.strike == 5);
    assert(gameRelation(&game, GAME_HAS, GAME_KIOSK));
    assert(gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(gameRelation(&game, GAME_TAXI, 104) && gameRelation(&game, GAME_TAXI, 159));
    assert(!gameRelation(&game, GAME_HAS, GAME_CASH));
    assert(!gameRelation(&game, GAME_HAS, GAME_CIGARS));
    assert(!gameAccept(&game) && !gameFinish(&game, 0, 215));
    assert(!gameFinish(&game, 90, 215) && !gameFinish(&game, 280, 215));
    assert(!gameFinish(&game, 190, 150)); // SDL incomplete escape, still at register
    assert(!gameFinish(&game, 191, 215) && !gameFinish(&game, 190, 0));
    assert(!gameFinish(&game, 190, 1107) && !memcmp(&game, &shortcut, sizeof(game)));

    // SCRATCHPAD.md: SDL plPlayer's successful solo trace, including end tick.
    assert(gameFinish(&game, 190, 215) && gameValid(&game));
    assert(game.relations == 0xfe7ffU && !game.tools && !game.cars && !game.driver && !game.share);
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
    game = saved;
    game.cigars = game.replay.cigars = 100;
    assert(!gameValid(&game)); // the quick route has no safe
    game = shortcut;
    game.relations |= 0x80000000U;
    assert(!gameValid(&game) && !gameFinish(&game, 190, 215));
}

static void checkAdventure(void)
{
    // reference/pc_story.json: station, hotel, Mami, Holland, pub.
    GameState game;
    gameNew(&game);
    assert(!gamePub(&game, GAME_GIFT) && !gamePub(&game, GAME_PAID_ROOM));
    assert(!gamePub(&game, GAME_FREE_RIDE | GAME_BADGE | GAME_DANNER));
    assert(gameAdvance(&game, 77) && gamePub(&game, 0) && gameValid(&game));
    assert(game.minute == 627 && game.location == 4 && game.money == 3);
    assert(game.events == (GAME_ARRIVED | GAME_ADVENTURE | GAME_MET_BRIGGS));
    assert(gameRelation(&game, GAME_TAXI, 96) && gameRelation(&game, GAME_TAXI, 97));
    assert(gameRelation(&game, GAME_KNOWS, GAME_BRIGGS) && !gamePub(&game, 0));
    assert(game.tools == marketInitial.owned.tools && !game.cars);
    assert(gameAccept(&game) && gameValid(&game) && !gameAccept(&game));
    assert(game.minute == 660 && game.money == 18 && game.carState == 80);
    assert(gameRelation(&game, GAME_HAS, GAME_FIAT) && !gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(!gameFinish(&game, 190, 215));

    MarketContacts contacts;
    marketInitContacts(&contacts);
    enum { PAUL = 9802 };
    assert(marketRecruit(&contacts, PAUL, 1));
    marketContact(&contacts, PAUL)->flags |= MARKET_CREW;
    unsigned char share = marketMattShare(&contacts);
    assert(share == 30);
    MarketShop shop = marketInitial;
    shop.owned = (MarketInventory){game.tools, game.cars};
    uint32_t money = game.money;
    assert(marketBuy(&shop, &money, GAME_CROWBAR, 0) == MARKET_OK && money == 12);
    GameU32 tools = shop.owned.tools, cars = shop.owned.cars;
    GameState unarmed = game;
    assert(gameOrganize(&unarmed, 18, game.tools, cars, PAUL, share, 152));
    assert(gameValid(&unarmed) && !gameFinish(&unarmed, 190, 215));
    assert(!gameOrganize(&game, 18, tools, cars, PAUL, share, 152));
    assert(!gameOrganize(&game, 12, tools, cars, MARKET_MATT, share, 152));
    assert(!gameOrganize(&game, 12, tools, cars, GAME_BRIGGS, share, 152));
    assert(!gameOrganize(&game, 12, tools, cars, PAUL, 0, 152));
    assert(!gameOrganize(&game, 12, tools, cars, PAUL, 100, 152));
    assert(!gameOrganize(&game, 12, tools, 0, PAUL, share, 152));
    assert(!gameOrganize(&game, 12, tools, cars | 0x80000000U, PAUL, share, 152));
    assert(!gameOrganize(&game, 12, tools | 2, cars, PAUL, share, 152)); // not stocked yet
    assert(game.minute == 660 && game.money == 18 && gameValid(&game));

    // Additional purchases and sales in the same trip are legal.
    GameState extra = game;
    assert(marketBuy(&shop, &money, 9503, 0) == MARKET_OK);
    assert(marketBuy(&shop, &money, 9504, 0) == MARKET_OK);
    assert(marketSellTool(&shop, &money, 9504, 0) == MARKET_OK);
    assert(gameOrganize(&extra, money, shop.owned.tools, cars, PAUL, share, 179));
    assert(gameValid(&extra) && gameRelation(&extra, GAME_HAS, 9503) && extra.money == 10);

    assert(gameOrganize(&game, 12, tools, cars, PAUL, share, 152) && gameValid(&game));
    assert(game.location == 3 && game.minute == 812 && game.driver == PAUL && game.share == 30);
    assert(gameRelation(&game, GAME_HAS, GAME_CROWBAR) && gameRelation(&game, GAME_JOINED_BY, PAUL));
    assert(!gameOrganize(&game, 12, tools, cars, PAUL, share, 152) && !gameSettle(&game, 64));
    assert(gameFinish(&game, 190, 215) && gameValid(&game));
    assert(game.day == 712897 && game.minute == 615 && game.location == 59);
    assert(game.burglaries == 1 && game.money == 12 && game.loot == 190);
    assert(!gameRelation(&game, GAME_HAS, GAME_KIOSK) && !gameRelation(&game, GAME_TAXI, 104));
    assert(gameRelation(&game, GAME_HAS, GAME_FIAT) && gameRelation(&game, GAME_HAS, GAME_CROWBAR));

    MarketWallet wallet = {game.money, 0, 0};
    MarketQuote quote = marketQuote(&contacts, 53, 2, 27);
    uint32_t loot = game.loot;
    assert(marketSellLoot(&contacts, &wallet, quote, GAME_CASH, &loot, game.share));
    assert(wallet.stolen == 175 && wallet.myStolen == 52);
    assert(!gameSettle(&game, 12) && !gameSettle(&game, 70));
    assert(gameSettle(&game, wallet.money) && gameValid(&game));
    assert((game.events & GAME_SETTLED) && game.money == 64 && !game.loot);
    assert(!gameRelation(&game, GAME_HAS, GAME_CASH) && !gameRelation(&game, GAME_JOINED_BY, PAUL));
    assert(!gameSettle(&game, 116) && !gameFinish(&game, 190, 215));
    extra = game;
    extra.driver = MARKET_MATT;
    assert(!gameValid(&extra));
    game.events &= ~GAME_ORGANIZED;
    assert(!gameValid(&game));
}

static void checkReplay(void)
{
    GameState game;
    gameNew(&game);
    assert(gamePub(&game, 0) && gameAccept(&game));
    MarketInventory items = {game.tools, game.cars};
    marketSet(&items, GAME_CROWBAR, 1);
    assert(gameOrganize(&game, 12, items.tools, items.cars, 9840, 53, 159));
    GameState before = game;
    GameReplay replay = {.count = 2, .people = {{0, 180, 0, 44, 174}, {114, 0, 87, 64, 174}}};
    assert(!gameStageReplay(&game, 100, 202, &replay));
    assert(!gameStageReplay(&game, 65536UL + 90, 202, &replay));
    replay.cigars = 99;
    assert(!gameStageReplay(&game, 90, 202, &replay));
    replay.cigars = 100;
    assert(!gameStageReplay(&game, 90, 201, &replay)); // missing terminal tick
    replay.cash = 190;
    assert(!gameStageReplay(&game, 90, 202, &replay));
    assert(!memcmp(&game, &before, sizeof game));

    replay.cash = 0; // the argument supplies the original cash amount
    assert(gameStageReplay(&game, 90, 202, &replay) && gameValid(&game));
    GameState broken = game;
    broken.loot = 190;
    assert(!gameValid(&broken));
    broken = game;
    broken.replay.cigars = 0;
    assert(!gameValid(&broken));
    assert(gameClear(&game, 62, 262) && gameSettle(&game, 67) && gameValid(&game));
    assert(!game.loot && game.replay.cash == 90 && game.cigars == 100 && game.replay.cigars == 100);
    broken = game;
    ++broken.money; // maximum is £12 + floor(£90 * 62%)
    assert(!gameValid(&broken));
    broken = game;
    broken.cigars = 0;
    assert(!gameValid(&broken));
    broken = game;
    broken.replay.cash = 89;
    assert(!gameValid(&broken));

    game = before;
    replay = (GameReplay){.count = 2, .people = {{0, 3, 0, 44, 174}, {0, 0, 0, 64, 174}}};
    assert(!gameStageReplay(&game, 90, 4, &replay)); // no pickup
    assert(gameStageReplay(&game, 0, 4, &replay) && gameClear(&game, 62, 251));
    assert(gameValid(&game) && !gameSettle(&game, 13));
    game.events |= GAME_SETTLED;
    assert(!gameValid(&game));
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
    checkAdventure();
    checkReplay();
    checkClock();
    printf("GameState: %zu bytes; shortcut, adventure, market, settlement and clock passed\n", sizeof(GameState));
}
