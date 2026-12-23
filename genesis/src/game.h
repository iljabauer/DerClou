#ifndef CLOU_GAME_H
#define CLOU_GAME_H

#include "opening.h"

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
enum { GAME_FIAT = 15, GAME_CROWBAR = 9510, GAME_CASH = 9602, GAME_CIGARS = 9610, GAME_BRIGGS = 9805 };
#define GAME_KIOSK 509000UL

// Opening detours. Danner only gives money if Matt has less than the room price.
enum {
    GAME_FREE_RIDE = 1, GAME_BADGE = 2, GAME_LOAN = 4, GAME_DANNER = 8,
    GAME_GIFT = 16, GAME_PAID_ROOM = 32
};

// Only the shared planner records these inputs to Fahndung. The kiosk has
// one floor, no guards and at most two burglars. Keep no pointers into Job.
typedef struct
{
    GameU32 walk, wait, work;
    unsigned short x, y;
} GameTrail;

typedef struct
{
    GameTrail people[2];
    GameU32 alarmSecond;
    unsigned short flags, calls;
    unsigned char count, mood, known[2];
    unsigned short cash, cigars; // Original haul, retained after the cash sale.
} GameReplay;

// Tutorial only. Relations is a mask indexed by the ROM table.
// Loot is unsold Loot_Geld, separate from money.
typedef struct
{
    GameU32 day, money, relations;
    GameU32 ticks;
    unsigned short minute, loot;
    unsigned char location, events, exactlyness, strike, carState, burglaries, car;
    unsigned short cigars; // Unsold Loot_Zigarren for London.
    GameU32 tools, cars; // MarketInventory bit sets
    unsigned short driver;
    unsigned char share; // Matt's percentage
    unsigned char trip;
    GameReplay replay; // zero for gameFinish's quick route
    Opening *opening; // Session scratch, never serialized as a pointer.
    GameU32 policeRng; // Snapshot for redisplaying Fahndung and resuming London.
} GameState;

void gameNew(GameState *game);
// Adapt a confirmed two-person agency selection without moving the clock.
int gameFromLondon(GameState *game, Opening *opening, const struct Campaign *campaign,
                   unsigned short car, unsigned short driver);
int gameValid(const GameState *game);
int gameAdvance(GameState *game, unsigned short minutes);
unsigned short gameTripMoney(unsigned char trip);
int gamePub(GameState *game, unsigned char trip); // Travel has already advanced the clock.
int gameAccept(GameState *game); // Requires the campaign meeting with Briggs.
int gameKioskTools(GameU32 tools); // Crowbar or axe (door) plus hammer (till).
int gameOrganize(GameState *game, GameU32 money, GameU32 tools, GameU32 cars,
                 unsigned short driver, unsigned char share, unsigned short minutes);
// Stage a quick escape for kioskFinishQuick; ticks includes the terminal tick.
int gameFinish(GameState *game, unsigned short loot, unsigned short ticks);
// Stage a planner result for police review. Only kioskFinishPlan commits it.
// loot supplies the cash recorded in replay.cash; replay.cigars is separate.
int gameStageReplay(GameState *game, GameU32 loot, GameU32 ticks, const GameReplay *replay);
int gameClear(GameState *game, unsigned char share, unsigned short minutes);
int gameSettle(GameState *game, GameU32 money); // Total balance after selling cash only.
// 0 if absent, 1 for unparameterized relations, otherwise the value.
unsigned short gameRelation(const GameState *game, unsigned char kind, GameU32 object);

#endif
