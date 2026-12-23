#ifndef CLOU_AUDIO_H
#define CLOU_AUDIO_H

#include <genesis.h>

// New cues use their .BK names. Keep HOTEL through planning; on a normal
// replay switch BRUCH1 -> BRUCH2 after 20% of the longest plan (player.c).
typedef enum
{
    MUSIC_TITLE, MUSIC_STATION, MUSIC_PUB,
    MUSIC_HOTEL, MUSIC_INVEST, MUSIC_BRUCH1, MUSIC_BRUCH2, MUSIC_FINAL,
    MUSIC_OK, MUSIC_FAILED, MUSIC_FAHNDUNG, MUSIC_END,
    MUSIC_SHOP, MUSIC_CARS, MUSIC_DEALER, MUSIC_PARKER, MUSIC_MALOYA,
    MUSIC_BAR1, MUSIC_GLUDO, MUSIC_SABIEN, MUSIC_SOUTH, MUSIC_STREET1, MUSIC_STREET2,
    MUSIC_SND21, MUSIC_SND22, MUSIC_SND23, MUSIC_SND24,
    MUSIC_SND25, MUSIC_SND26, MUSIC_SND27, MUSIC_SND28
} Music;

void audioInit(void);
void audioPlay(Music track);
void audioTick(void);
void audioService(void); // during long simulations, only if a VBlank elapsed
void audioClick(bool back, bool moving);

#endif
