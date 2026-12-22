#ifndef CLOU_SAVE_H
#define CLOU_SAVE_H

#include "game.h"
#include "plan.h"

int saveStore(unsigned short slot, const GameState *game, const Plan *plan);
int saveRestore(unsigned short slot, GameState *game, Plan *plan);
int savePresent(unsigned short slot);
int slotMenu(GameState *game, Plan *plan, int writing);

#endif
