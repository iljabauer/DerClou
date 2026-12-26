#ifndef GENESIS_CREW_H
#define GENESIS_CREW_H

#include <stdint.h>

// Action and direction numbers are those of planing/system.h (.PLN/.GUA).
enum { CREW_GO = 1, CREW_WAIT, CREW_SIGNAL, CREW_WAIT_SIGNAL, CREW_USE,
       CREW_TAKE, CREW_DROP, CREW_OPEN, CREW_CLOSE, CREW_CONTROL };
enum { CREW_LEFT = 1, CREW_RIGHT = 2, CREW_UP = 4, CREW_DOWN = 8 };
enum { CREW_BURGLARS = 4, CREW_GUARDS = 4, CREW_RADIO_TICKS = 15 };
enum { CREW_PATROLLING, CREW_HELD, CREW_KO, CREW_ALERT };
enum { CREW_RUNNING, CREW_FINISHED, CREW_CAUGHT };
// A negative collision result permits motion without walking noise or evidence.
enum { CREW_OFF_FLOOR = -1, CREW_CLEAR = 0, CREW_BLOCKED = 1 };

// Search.EscapeBits (scenes/evidence.h). Dispatch uses whole seconds.
enum {
    CREW_ALARM = 1, CREW_LOUD = 2, CREW_RADIO = 4, CREW_PATROL = 8,
    CREW_SURROUNDED = 16, CREW_EMERGENCY = 32, CREW_QUIET = 64, CREW_TOUCH = 256,
    CREW_TIMECLOCK = 512, CREW_POWER = 1024, CREW_TIMER = 2048,
    CREW_MICRO = 4096, CREW_GUARD = 8192
};

typedef struct
{
    uint8_t type;
    uint16_t ticks;          // 1/3 seconds. WAIT_SIGNAL takes one successful tick.
    uint32_t target, param;  // direction, peer ID or object ID; tool/loot ID
} CrewAction;

// ROM or RAM stream: type:u8, ticks:u16, GO direction:u8 or (except WAIT)
// target:u32, then param:u32 for USE/TAKE/DROP. Big endian, no padding.
// Returns bytes written (3..11); zero on invalid action or insufficient space.
uint16_t crewWrite(uint8_t *dst, uint16_t capacity, CrewAction action);

typedef struct
{
    uint32_t id, area;
    uint16_t x, y;           // living coordinates after plPrepareSprite offsets
    const uint8_t *data;
    uint16_t size;
    uint8_t combat;
} CrewTrack;

// Decode one action at a byte offset; return its size, or zero at end/error.
uint16_t crewRead(const CrewTrack *track, uint16_t pos, CrewAction *action);

typedef struct
{
    uint32_t area;
    uint16_t left, top, width, height;
} CrewRoom;

typedef struct
{
    uint32_t id;
    uint16_t period, remaining;  // seconds; reset by init, CONTROL and punch card
} CrewClock;

typedef struct
{
    CrewAction action;
    uint32_t area, walkTicks, waitTicks, workTicks;
    uint16_t x, y, next, elapsed;
    uint8_t facing, noise, sending, ended, guardState, exhaustion; // ended: 1 done, 2..31 injured, 32 stunned
} CrewActor;

typedef struct
{
    uint8_t condition[CREW_BURGLARS]; // tcGetGuyState, recomputed on damage
    uint8_t unable, exhausted; // slot masks: UnableToWork latch, new PLAYER_UTW_EXHAUST
    uint8_t ignored; // ignored USE still costs one tick of work and fatigue
} CrewFatigue;

typedef struct Crew Crew;

// inspect returns the BuildingObject state byte plus these high bits:
// MISSING = stolen display piece, WIRED = trips alarm now, PANEL = bypass lock.
enum { CREW_OPENED = 2, CREW_UNLOCKED = 4, CREW_BUSY = 32, CREW_OFF = 64,
       CREW_MISSING = 256, CREW_WIRED = 512, CREW_PANEL = 1024 };
// Work callback results. Only USE needs to report object change counts;
// POWER_CUT means power loss triggered an alarm, TOP_OFF starts a timer.
enum { CREW_OK, CREW_RETRY, CREW_SKIP, CREW_CHANGED, CREW_RESTORED,
       CREW_POWER_CUT, CREW_TOP_OFF };

typedef struct
{
    const CrewTrack *tracks;    // burglars in order (Matt first), then guards
    const CrewRoom *rooms;
    CrewClock *clocks;          // caller-owned mutable array
    uint32_t building;
    uint16_t roomCount, objectCount, policeSeconds;
    uint8_t burglars, guards, clockCount, guardRate, guardStrength;
    uint8_t maxVolume, radioGuarding, softShoes;

    // Optional hooks. Missing hooks mean clear path, no inspection/sensor
    // or random checks, and successful work without landscape changes.
    void *context;
    uint16_t (*randomBelow)(void *context, uint16_t exclusive);
    int (*blocked)(void *context, const CrewActor *actor, uint16_t x, uint16_t y);
    uint8_t (*microLimit)(void *context, const CrewActor *actor); // 255 if inactive
    uint16_t (*inspect)(void *context, uint32_t target);
    // Called each eligible USE/TAKE/DROP/OPEN/CLOSE/CONTROL tick. elapsed
    // is 1-based. Apply object effects at elapsed == action.ticks. Can set
    // area, position, noise or revise USE ticks on first tick. Return SKIP
    // for out of reach, RETRY for obstruction (neither commits effects).
    int (*work)(void *context, Crew *crew, uint8_t slot);
    // Test morale after dispatch and before any action for this tick.
    int (*flee)(void *context, const Crew *crew);
    // Finish this actor's lookout draws before dispatching the next actor.
    void (*afterAction)(void *context, const Crew *crew, uint8_t slot);
    CrewFatigue *fatigue; // caller-owned, requires randomBelow; null during planning
} CrewJob;

struct Crew
{
    const CrewJob *job;
    CrewActor actors[CREW_BURGLARS + CREW_GUARDS];
    uint32_t ticks, alarmSecond;
    uint16_t flags, calls, changes, patrols;
    uint8_t alarmMinutes, result;
};

// Job, tracks, rooms and encoded bytes must stay valid and immutable during
// playback. Returns zero on invalid input. No heap, video or file dependencies.
int crewInit(Crew *crew, const CrewJob *job);
// One simulation tick. A missed signal waits indefinitely as on PC; caller
// handles manual escape. Terminal results are stable on subsequent calls.
int crewStep(Crew *crew, uint8_t *motion);
static inline int crewTick(Crew *crew) { return crewStep(crew, 0); }

#endif
