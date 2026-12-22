#ifndef CLOU_PLANNER_H
#define CLOU_PLANNER_H

#include "job.h"

// Caller provides the building renderer and a six-row panel, with display on.
extern void plannerDraw(const Job *job, unsigned short selected);

// C commands: Down past Clear to save/load; Left/Right selects plan slot.
// Load requires the same target, roster and at least the original tools.
// hz = 50 or 60. Nonempty configuration tracks are read-only. Keep the
// configuration and its streams separate from the caller-owned world. Returns
// 1 after replay reaches the car with loot, -1 if caught, 0 on exit or bad
// configuration. Replay tracks in world live until the next call (one editor).
int playPlan(const JobPlan *configuration, unsigned short hz, Job *world);

#endif
