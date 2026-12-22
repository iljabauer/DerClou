#ifndef CLOU_KIOSK_RESULT_H
#define CLOU_KIOSK_RESULT_H

#include "game.h"
#include "job.h"

// Pass the terminal world from playPlan. Success commits the kiosk once
// and leaves the adventure ready for aftermath. Failure leaves both inputs
// untouched so the caller can retry.
int kioskFinishPlan(GameState *game, const Job *world);

#endif
