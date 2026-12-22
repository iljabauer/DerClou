#ifndef CLOU_AUDIO_H
#define CLOU_AUDIO_H

#include <genesis.h>

void audioInit(void);
void audioPlay(bool pub);
void audioTick(void);
void audioClick(bool back, bool moving);

#endif
