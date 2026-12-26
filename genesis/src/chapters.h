#ifndef CLOU_CHAPTERS_H
#define CLOU_CHAPTERS_H

#include "campaign.h"
#include "game.h"

// After the adventure refusal page, with the pub and ten-row panel active.
// 1 resumes London with the ring; 0 = holy ending, B cancel or invalid game.
// Cancellation leaves the destination campaign untouched.
int chaptersDecline(Campaign *c, const GameState *game);

// Import the completed tutorial, including unsold cash. Returns zero on invalid input.
int chaptersResume(Campaign *c, const GameState *game);

// Walking in London: resolve the arrival and any scripted successors.
// Returns the resulting LocationNr or LONDON_NONE on cancellation or exit.
unsigned short chaptersArrive(Campaign *c, unsigned short location);

// Call at a London stop (before its menu) or with campaignFinish's return
// location. Normal travel time belongs to the caller. Pending milestones
// resume at their scripted locations. After job nine, hand the returned
// room to walkLondon for GO/WAIT travel until Southampton or retirement.
// After campaignFinal commits the Tower, call once at 66 for Ken's briefing.
// Returns the normal stop actually reached, or LONDON_NONE if interrupted,
// cancelled or blocked. Continue at the returned London stop without
// a second arrival scan. Walking handles optional visits via chaptersArrive.
unsigned short chaptersNext(Campaign *c, unsigned short location);

// Southampton → Tower observation log → Southampton, including both journeys.
void chaptersObserveTower(Campaign *c);
// Both Southampton menus: new event bits, zero for Information or -1 on B.
int chaptersSouthAction(Campaign *c);

// Prison and deadlock only. Successful Starford runs use playEnding in
// the caller. Family and Dart appear in chaptersNext.
void chaptersEnding(Campaign *c);

#endif
