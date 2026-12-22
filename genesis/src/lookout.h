#ifndef CLOU_LOOKOUT_H
#define CLOU_LOOKOUT_H

#include "crew.h"

struct JobPlan;

// Replay only. Reset for each job; never written to passwords.
typedef struct
{
    uint32_t deriTime;           // Search.DeriTime, seconds of plan deviation
    uint16_t warningCount;
    int16_t callValue;           // manual encouragement only; planned signals leave this zero
    uint8_t mood, fled;          // last sample and latched PLAYER_FLUCHT
    uint8_t quietMask;           // subset of this tick's warnings detecting CREW_QUIET

    // Optional bounded draws for replaying a trace. Leave null for the local
    // generator. Never point these at JobPlan's patrol/radio/police stream.
    uint16_t (*randomBelow)(void *context, uint16_t exclusive);
    void *context;
    uint32_t seed, ticks;
    uint32_t waitTicks[CREW_BURGLARS], workTicks[CREW_BURGLARS];
    uint16_t flags;
    uint8_t baseMood, skill[CREW_BURGLARS];
    uint8_t radio, nerves[CREW_BURGLARS], known[CREW_BURGLARS];
} Lookout;

// After jobInit, pass &world->plan (resolved people), and the same independent
// seed on every replay of the plan. Returns zero for an incomplete roster.
int lookoutInit(Lookout *s, const struct JobPlan *plan, uint32_t seed);

// PLAND.TXT PLAYER_RADIO_1 (team) and PLAYER_RADIO_2 (one burglar).
// Manual calls count as evidence. They don't send a planned signal, advance
// time or resample mood. Personal calls update the replay's copy of Known.
enum { CALL_PRAISE, CALL_PUSH, CALL_HURRY, CALL_CALM, CALL_GLUDO, CALL_COUNT };
int lookoutCall(Lookout *s, Crew *crew, unsigned message, unsigned slot);

// Observe every jobTick, including the terminal tick, before drawing or
// batching another. Returns PLAYER_WATCHDOG slots as bits, Matt = bit 0.
// Neither the warning nor the flight request changes Crew, alarms or time.
uint8_t lookoutTick(Lookout *s, const Crew *crew);

// Optional scheduler hook immediately after security(), before actors move.
// Returns nonzero to request emergency escape. lookoutTick also runs this
// check for observers, who cannot prevent that tick's actor effects.
int lookoutClock(Lookout *s, const Crew *crew);

#endif
