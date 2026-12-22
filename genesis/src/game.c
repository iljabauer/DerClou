#include "game.h"

_Static_assert((unsigned char)-1 == 255 && (unsigned short)-1 == 65535 &&
               (GameU32)-1 == 0xffffffffUL, "GameState requires 8/16/32-bit unsigned types");

typedef struct
{
    GameU32 object;
    unsigned char kind, value;
} Relation;

#include "game_data.h"

unsigned short gameRelation(const GameState *game, unsigned char kind, GameU32 object)
{
    for (unsigned i = 0; i < sizeof(edges) / sizeof(edges[0]); ++i)
    {
        if (edges[i].kind == kind && edges[i].object == object)
        {
            if (!(game->relations & ((GameU32)1 << i))) return 0;
            return object == GAME_CASH && kind == GAME_HAS ? game->loot : edges[i].value;
        }
    }
    return 0;
}

// AddVTime (gameplay/gp.c). Simulation ticks are separate from story minutes.
static int advance(GameState *game, unsigned short minutes)
{
    GameU32 total = (GameU32)game->minute + minutes;
    GameU32 days = total / 1440;
    if (days > ~game->day) return 0;
    game->day += days;
    game->minute = (unsigned short)(total % 1440);
    return 1;
}

void gameNew(GameState *game)
{
    // PrepareStory starts at 09:03. Resume after tcDoneArrival at Victoria.
    *game = (GameState){
        .day = START_DAY, .minute = 543 + ARRIVAL_TIME, .location = STATION,
        .events = GAME_ARRIVED, .relations = INITIAL_EDGES | ARRIVAL_EDGES,
        .money = START_MONEY, .exactlyness = KIOSK_EXACT, .strike = KIOSK_STRIKE
    };
}

// Station -> pub is still a shortcut. Charge the station scene's duration,
// skipping hotel, travel and shopping. Matt knows Briggs before choosing.
static int meet(GameState *game)
{
    if (!advance(game, STATION_TIME)) return 0;
    game->location = PUB;
    game->relations |= MEET_EDGES;
    game->events |= GAME_MET_BRIGGS;
    return 1;
}

static int acceptOffer(GameState *game)
{
    if (!advance(game, BRIGGS_TIME)) return 0;
    // tcDoneMeetBriggs, normal money. The crowbar is a prototype loan.
    game->relations |= KIOSK_EDGES | OFFER_EDGES;
    game->money += 15;
    game->exactlyness = 255;
    game->strike = KIOSK_STRIKE > 250 ? 255 : KIOSK_STRIKE + 5;
    game->carState = FIAT_STATE;
    game->events |= GAME_ACCEPTED;
    return 1;
}

static int escape(GameState *game, unsigned short ticks)
{
    // StdHandle(PLAN) charges 27153 minutes on committing the organization.
    // Defer it to success here so editing/replaying is free. tcBurglary drops
    // building and taxi access; plPlayer transfers loot, dealer.c pays later.
    if (!advance(game, 27153)) return 0;
    game->relations &= ~(GameU32)KIOSK_EDGES;
    game->relations |= LOOT_EDGE;
    game->loot = REGISTER_CASH;
    game->ticks = ticks;
    game->events |= GAME_ESCAPED;
    game->location = OFFICE; // tcInitFahndung
    ++game->burglaries;
    return 1;
}

static int validTicks(unsigned short ticks)
{
    // plan.c: three mandatory actions, up to 1021 moves and one terminal tick.
    // At 2 px/step, reaching till 20039 requires x >= 96, y <= 120 from
    // (44,174), then at least 19 steps to reach either Fiat band. This is a
    // lower bound only; the caller checks the actual route with atCar().
    enum { FIXED = 45 + 30 + 9 + 1, MIN_MOVES = 26 + 27 + 19 };
    return ticks >= FIXED + MIN_MOVES && ticks <= FIXED + 1024 - 3;
}

int gameValid(const GameState *game)
{
    // Reconstruct the reachable inventory and earliest time for this story
    // prefix. Reject inconsistent saves before they can reopen a spent job.
    GameState expected;
    gameNew(&expected);
    if (game->events & GAME_MET_BRIGGS) meet(&expected);
    if (game->events & GAME_ACCEPTED)
    {
        if (!(expected.events & GAME_MET_BRIGGS)) return 0;
        acceptOffer(&expected);
    }
    if (game->events & GAME_ESCAPED)
    {
        if (!(expected.events & GAME_ACCEPTED) || !validTicks(game->ticks)) return 0;
        escape(&expected, game->ticks);
    }
    return game->events == expected.events && game->location == expected.location &&
           game->minute < 1440 && (game->day > expected.day ||
           (game->day == expected.day && game->minute >= expected.minute)) &&
           game->relations == expected.relations && game->money == expected.money &&
           game->loot == expected.loot && game->ticks == expected.ticks &&
           game->exactlyness == expected.exactlyness && game->strike == expected.strike &&
           game->carState == expected.carState && game->burglaries == expected.burglaries;
}

int gameAdvance(GameState *game, unsigned short minutes)
{
    return gameValid(game) && advance(game, minutes);
}

int gameMeet(GameState *game)
{
    return !(game->events & GAME_MET_BRIGGS) && gameValid(game) && meet(game);
}

int gameAccept(GameState *game)
{
    if ((game->events & GAME_ACCEPTED) || !gameValid(game)) return 0;
    GameState next = *game;
    if (!(next.events & GAME_MET_BRIGGS) && !meet(&next)) return 0;
    if (!acceptOffer(&next)) return 0;
    *game = next;
    return 1;
}

int gameFinish(GameState *game, unsigned short loot, unsigned short ticks)
{
    if (!(game->events & GAME_ACCEPTED) || (game->events & GAME_ESCAPED)) return 0;
    return loot == REGISTER_CASH && validTicks(ticks) && gameValid(game) && escape(game, ticks);
}
