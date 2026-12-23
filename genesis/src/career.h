#ifndef CLOU_CAREER_H
#define CLOU_CAREER_H

#include "game.h"
#include "unlock.h"

// Play the kiosk, then continue into London if requested at settlement.
void careerStart(GameState *game);
void careerDecline(const GameState *pub);
int careerPassword(TitleUnlock *unlock);
void careerDemo(void);

#endif
