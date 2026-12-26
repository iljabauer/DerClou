#ifndef CLOU_PLANNER_H
#define CLOU_PLANNER_H

#include "job.h"
#include "mission.h"

// Caller provides the building renderer and an eight-row panel, with display on.
extern void plannerDraw(const Job *job, unsigned short selected);

// X/Y select the previous/next nearby target. A records the suggestion,
// Z lists actions, B undoes and C opens crew commands. In either menu,
// A confirms and B/C cancels. Wait: Left/Right preset, Z for fine adjustment
// (Up/Down seconds, Left/Right ticks). Start reviews the plan: A switches tracks,
// X/Y seek by action, Left/Right by tick, Up/Down by second, C goes to
// zero, Z to the track end. B resumes editing; Start asks to commit.
// A commits irreversibly. During playback Start asks to flee; B alone
// has no effect. Both questions accept B/C to cancel.
// During replay with a radio, Up pauses for calls:
// Left/Right recipient, Up/Down message, A sends, B/C/Start cancels.
// In playback X pauses for recent reports (Up/Down, X/B closes). Hold C
// for 32x; after a warning release C and press it again to accelerate.
// Each call to playPlan starts a new temporary plan.
// hz = 50 or 60. Nonempty configuration tracks are read-only. Keep the
// configuration and its streams separate from the caller-owned world. Returns
// 1 for settlement (including confirmed flight), -1 if caught, 0 on exit or bad
// configuration. Replay tracks in world live until the next call (one editor).
int playPlan(const JobPlan *configuration, unsigned short hz, Job *world);

// For prepared campaign missions. Keep one editor in work RAM across exits;
// call with fresh job data each visit. A nonzero result consumes the draft
// without invalidating the world's tracks. C then X leaves with all tracks;
// C then Y asks to discard. B on an empty track keeps the other tracks too.
int playDraft(Mission *mission, Campaign *campaign, unsigned short hz, Job *world);
// Borrowed until the next planner call. Includes selections for a blank plan.
const CampaignCrew *plannerCrew(void);

#endif
