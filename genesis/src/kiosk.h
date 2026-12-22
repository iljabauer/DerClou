#ifndef KIOSK_H
#define KIOSK_H

#include "game.h"
#include "job.h"

// Nonzero requests the campaign after all kiosk/editor frames have unwound.
int playKiosk(GameState *game, Job *world);

#endif
