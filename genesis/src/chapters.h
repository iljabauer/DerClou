#ifndef CLOU_CHAPTERS_H
#define CLOU_CHAPTERS_H

#include "campaign.h"
#include "game.h"

// Import a cleared adventure kiosk save, including unsold cash. For later
// saves use progressLoad, not a second import. Returns zero on invalid input.
int chaptersResume(Campaign *c, const GameState *game);

// Call at a London stop (before its menu) or with campaignFinish's return
// location. Normal travel time belongs to the caller. Pending milestones
// resume at their scripted locations. The ninth job runs through
// Southampton to the Tower or the family ending. Check ending and phase.
// After campaignFinal commits the Tower, call once at 66 for Ken's briefing.
void chaptersNext(Campaign *c, unsigned short location);

// Call once for a terminal job result. CAMPAIGN_ALONE uses playEnding in
// the caller; WITH_SABIEN has its own epilogue. Family and Dart appear in Next.
void chaptersEnding(Campaign *c);

#endif
