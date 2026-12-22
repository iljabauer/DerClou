#ifndef CLOU_AUDIO_H
#define CLOU_AUDIO_H

#include <genesis.h>

typedef enum { MUSIC_TITLE, MUSIC_STATION, MUSIC_PUB } Music;

void audioInit(void);
void audioPlay(Music track);
void audioTick(void);
void audioClick(bool back, bool moving);

#endif
