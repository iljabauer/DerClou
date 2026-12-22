#ifndef CLOU_PATROLS_H
#define CLOU_PATROLS_H

#include "job.h"

typedef struct
{
    uint32_t building, tools; // .PLN TOOB mask, informational; never grants inventory
    const CrewTrack *guards, *script; // ROM descriptors; script excludes Matt
    uint8_t guardCount, scriptCount;
} PatrolDef;

// Every building has a row, even an unguarded one. Unknown IDs return null.
const PatrolDef *patrolFind(uint32_t building);
uint32_t patrolRomBytes(void);

// Prepare before jobInit. Caller supplies a zeroed JobPlan (live Matt) or
// its own burglar tracks (Matt first); all equipment, stats and RNG hooks stay
// caller-owned. When scripted is nonzero and a .PLN exists, supply only Matt:
// the other burglar slots come from ROM. Always appends the real guards.
// slots may equal plan->tracks; capacity counts CrewTrack entries. The array
// is needed only until jobInit copies it; caller action bytes must outlive play.
// Returns 0 on invalid roster/building or insufficient space, without writes.
enum { PATROL_SLOTS = CREW_BURGLARS + CREW_GUARDS };
int patrolPlan(JobPlan *plan, uint32_t building, CrewTrack *slots, unsigned capacity, int scripted);

#endif
