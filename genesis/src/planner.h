#ifndef CLOU_PLANNER_H
#define CLOU_PLANNER_H

#include "job.h"
#include "editor.h"

// Caller provides the building renderer and an eight-row panel, with display on.
extern void plannerDraw(const Job *job, unsigned short selected);

// C opens the command menu. During replay with a radio, Up pauses for calls:
// Left/Right recipient, Up/Down message, A sends, B/C/Start cancels.
// Each call to playPlan starts a new temporary plan.
// hz = 50 or 60. Nonempty configuration tracks are read-only. Keep the
// configuration and its streams separate from the caller-owned world. Returns
// 1 for settlement (including confirmed flight), -1 if caught, 0 on exit or bad
// configuration. Replay tracks in world live until the next call (one editor).
int playPlan(const JobPlan *configuration, unsigned short hz, Job *world);

// Like playPlan, but initialize editable steps once before the first preview.
// The callback may append records; the editor remains owned by the planner.
int playPlanFrom(const JobPlan *configuration, unsigned short hz, Job *world, int (*prepare)(Editor *));

#endif
