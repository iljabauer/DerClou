#ifndef CLOU_ORGANIZE_H
#define CLOU_ORGANIZE_H

#include "game.h"

// After accepting Briggs's offer. Only a confirmed, complete job is committed.
// Returns 1 to enter kiosk planning, 0 to return to the title.
int organize(GameState *game);

// After escape. Unsold cash remains loot until Matt accepts a dealer's offer.
void settle(GameState *game);

#endif
