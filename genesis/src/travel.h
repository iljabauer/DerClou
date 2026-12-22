#ifndef CLOU_TRAVEL_H
#define CLOU_TRAVEL_H

#include "game.h"

// Render the background, initialize a ten-row panel and enable the display.
void travelScene(unsigned short location);

// From the station after arrival. 1 = begin Briggs dialogue (gamePub applied),
// 0 = cancel the excursion, returning to the station with the original state.
int travel(GameState *game);

#endif
