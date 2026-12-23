#ifndef CLOU_KIOSK_RESULT_H
#define CLOU_KIOSK_RESULT_H

#include "game.h"
#include "job.h"

// Pass the terminal world from playPlan. Success commits the kiosk once,
// even on an empty escape. Only carried cash and cigars reach aftermath.
// Failure leaves both inputs untouched so the caller can retry.
int kioskFinishPlan(GameState *game, const Job *world);
int kioskFinishQuick(GameState *game, uint16_t loot, uint16_t ticks);

#endif
