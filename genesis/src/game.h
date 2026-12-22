#ifndef CLOU_GAME_H
#define CLOU_GAME_H

// Host long can be 64 bits; some 68000 compilers use 16-bit int.
#if __SIZEOF_INT__ == 4
typedef unsigned int GameU32;
#else
typedef unsigned long GameU32;
#endif

// Completed milestones. GAME_ESCAPED ends at the start of Fahndung.
enum {
    GAME_ARRIVED = 1, GAME_MET_BRIGGS = 2, GAME_ACCEPTED = 4, GAME_ESCAPED = 8,
    GAME_ADVENTURE = 16, GAME_ORGANIZED = 32, GAME_SETTLED = 64, GAME_CLEARED = 128
};

// Matt's outgoing SDL relations and selected object numbers (tcdata.h).
enum { GAME_HAS = 4, GAME_KNOWS = 5, GAME_JOIN = 7, GAME_JOINED_BY = 8, GAME_TAXI = 16 };
enum { GAME_FIAT = 15, GAME_CROWBAR = 9510, GAME_CASH = 9602, GAME_BRIGGS = 9805 };
#define GAME_KIOSK 509000UL

// Opening detours. Danner only gives money if Matt has less than the room price.
enum {
    GAME_FREE_RIDE = 1, GAME_BADGE = 2, GAME_LOAN = 4, GAME_DANNER = 8,
    GAME_GIFT = 16, GAME_PAID_ROOM = 32
};

// Tutorial only. Relations is a mask indexed by the ROM table.
// Loot is unsold Loot_Geld, separate from money.
typedef struct
{
    GameU32 day, money, relations;
    unsigned short minute, loot, ticks;
    unsigned char location, events, exactlyness, strike, carState, burglaries;
    // Adventure only. Zero for shortcut states.
    GameU32 tools, cars; // MarketInventory bit sets
    unsigned short driver;
    unsigned char share; // Matt's percentage
    unsigned char trip;
} GameState;

void gameNew(GameState *game);
int gameValid(const GameState *game);
int gameAdvance(GameState *game, unsigned short minutes);
int gameMeet(GameState *game);
unsigned short gameTripMoney(unsigned char trip);
int gamePub(GameState *game, unsigned char trip); // Travel has already advanced the clock.
int gameAccept(GameState *game); // Includes gameMeet for the pub shortcut.
int gameOrganize(GameState *game, GameU32 money, GameU32 tools, GameU32 cars,
                 unsigned short driver, unsigned char share, unsigned short minutes);
// Only call on successful escape; ticks includes replay's terminal tick.
int gameFinish(GameState *game, unsigned short loot, unsigned short ticks);
int gameClear(GameState *game, unsigned char share, unsigned short minutes);
int gameSettle(GameState *game, GameU32 money); // Total balance after the dealer sale.
// 0 if absent, 1 for unparameterized relations, otherwise the value.
unsigned short gameRelation(const GameState *game, unsigned char kind, GameU32 object);

#endif
