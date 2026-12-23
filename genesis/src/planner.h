#ifndef CLOU_PLANNER_H
#define CLOU_PLANNER_H

#include "job.h"
#include "campaign.h"

// Caller provides the building renderer and an eight-row panel, with display on.
extern void plannerDraw(const Job *job, unsigned short selected);

// X/Y select the previous/next nearby target. A records the suggestion,
// Z lists actions, B undoes and C opens crew commands. In either menu,
// A confirms and B/C cancels. Wait: Left/Right preset, Z for fine adjustment
// (Up/Down seconds, Left/Right ticks). Start reviews the plan: A switches tracks,
// X/Y seek by action, Left/Right by tick, Up/Down by second, C goes to
// zero, Z to the track end. B resumes editing; Start begins playback.
// During replay with a radio, Up pauses for calls:
// Left/Right recipient, Up/Down message, A sends, B/C/Start cancels.
// Each call to playPlan starts a new temporary plan.
// hz = 50 or 60. Nonempty configuration tracks are read-only. Keep the
// configuration and its streams separate from the caller-owned world. Returns
// 1 for settlement (including confirmed flight), -1 if caught, 0 on exit or bad
// configuration. Replay tracks in world live until the next call (one editor).
int playPlan(const JobPlan *configuration, unsigned short hz, Job *world);

// Campaign entry: supply fresh mission data every visit. C then X keeps all
// tracks, C then Y asks to discard. A nonzero result consumes the draft
// without invalidating the world's tracks for settlement.
int playDraft(const JobPlan *configuration, const CampaignCrew *crew, unsigned short hz, Job *world);
// Borrowed until the next planner call. Includes selections for a blank plan.
const CampaignCrew *plannerCrew(void);

#endif
