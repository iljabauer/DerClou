#ifndef KIOSK_H
#define KIOSK_H

#include "game.h"

int loadKiosk(GameState *game);
// Nonzero requests the campaign after all kiosk/editor frames have unwound.
int playKiosk(GameState *game, int resume);

#endif
