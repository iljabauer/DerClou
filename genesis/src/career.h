#ifndef CLOU_CAREER_H
#define CLOU_CAREER_H

#include "game.h"

// After the tutorial, the larger campaign replaces the fixed kiosk state.
void careerStart(const GameState *completed);
void careerDecline(const GameState *pub);
int careerLoad(unsigned short slot);
int careerSave(unsigned short slot);
void careerResume(void);
void careerDemo(void);

#endif
