#include "save.h"
#include "storage.h"

// Bytes on cartridge: schema, generation (BE32), then state or packed plan.
// The generation prevents an interrupted update pairing a new route with an
// old character. Keep the staging area off the 68000 stack.
enum { SCHEMA = 2, PREFIX = 5, LEGACY_SIZE = PREFIX + 24, STATE_SIZE = LEGACY_SIZE + 11 };
static unsigned char packed[PREFIX + 1 + sizeof(((Plan *)0)->actions)];
_Static_assert(sizeof(packed) <= STORAGE_PLAN_CAPACITY && (unsigned)STATE_SIZE <= STORAGE_GAME_CAPACITY,
               "SRAM slot too small");

static void put32(unsigned char *p, GameU32 value)
{
    p[0] = value >> 24;
    p[1] = value >> 16;
    p[2] = value >> 8;
    p[3] = value;
}

static GameU32 get32(const unsigned char *p)
{
    return ((GameU32)p[0] << 24) | ((GameU32)p[1] << 16) | ((GameU32)p[2] << 8) | p[3];
}

static int readState(unsigned short slot, unsigned char *state)
{
    unsigned short length = storageRead(slot, STORAGE_GAME, state, STATE_SIZE);
    return (length == STATE_SIZE && state[0] == SCHEMA) || (length == LEGACY_SIZE && state[0] == 1);
}

int saveStore(unsigned short slot, const GameState *game, const Plan *plan)
{
    if (!gameValid(game) || !(game->events & GAME_ACCEPTED) ||
        ((game->events & GAME_ADVENTURE) && !(game->events & GAME_ORGANIZED))) return 0;
    unsigned char state[STATE_SIZE];
    GameU32 generation = readState(slot, state) ? get32(state + 1) + 1 : 1;
    state[0] = packed[0] = SCHEMA;
    put32(state + 1, generation);
    put32(packed + 1, generation);
    put32(state + 5, game->day);
    put32(state + 9, game->money);
    put32(state + 13, game->relations);
    state[17] = game->minute >> 8;
    state[18] = game->minute;
    state[19] = game->loot >> 8;
    state[20] = game->loot;
    state[21] = game->ticks >> 8;
    state[22] = game->ticks;
    state[23] = game->location;
    state[24] = game->events;
    state[25] = game->exactlyness;
    state[26] = game->strike;
    state[27] = game->carState;
    state[28] = game->burglaries;
    put32(state + 29, game->tools);
    put32(state + 33, game->cars);
    state[37] = game->driver >> 8;
    state[38] = game->driver;
    state[39] = game->share;
    unsigned short length = planPack(plan, packed + PREFIX, sizeof(packed) - PREFIX);
    return length && storageWrite(slot, STORAGE_PLAN, packed, length + PREFIX) &&
           storageWrite(slot, STORAGE_GAME, state, STATE_SIZE);
}

static int readPair(unsigned short slot, GameState *game, Plan *plan)
{
    unsigned char state[STATE_SIZE];
    if (!readState(slot, state)) return 0;
    unsigned short length = storageRead(slot, STORAGE_PLAN, packed, sizeof(packed));
    if (length <= PREFIX || packed[0] != state[0] || get32(state + 1) != get32(packed + 1)) return 0;
    GameState next = {
        .day = get32(state + 5), .money = get32(state + 9), .relations = get32(state + 13),
        .minute = (state[17] << 8) | state[18], .loot = (state[19] << 8) | state[20],
        .ticks = (state[21] << 8) | state[22], .location = state[23], .events = state[24],
        .exactlyness = state[25], .strike = state[26], .carState = state[27], .burglaries = state[28]
    };
    if (state[0] == SCHEMA)
    {
        next.tools = get32(state + 29);
        next.cars = get32(state + 33);
        next.driver = (state[37] << 8) | state[38];
        next.share = state[39];
    }
    if (!gameValid(&next) || !(next.events & GAME_ACCEPTED) ||
        ((next.events & GAME_ADVENTURE) && !(next.events & GAME_ORGANIZED))) return 0;
    if (plan && !planUnpack(plan, packed + PREFIX, length - PREFIX)) return 0;
    if (game) *game = next;
    return 1;
}

int savePresent(unsigned short slot)
{
    return readPair(slot, 0, 0);
}

int saveRestore(unsigned short slot, GameState *game, Plan *plan)
{
    return readPair(slot, game, plan);
}
