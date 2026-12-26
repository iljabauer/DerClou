#ifndef CLOU_CUES_H
#define CLOU_CUES_H

// Only presentation requests sound. Simulating plans and rebuilding
// campaign state must never change playback or consume cosmetic draws.
#if defined(__m68k__) || defined(CUES_TEST)
#include "audio.h"
void cuePlay(Music track);
void cueLocation(unsigned short location);
void cueStreet(unsigned long scene);
void cuePicture(unsigned short picture);
void cueBefore(const char *key);
void cueAfter(const char *key);
void cueTaxi(void);
void cueWC(void);
void cueTick(void);
void cueResult(int escaped);
void cueReport(void);
#else
#define cuePlay(track) ((void)0)
#define cueLocation(location) ((void)0)
#define cueStreet(scene) ((void)0)
#define cuePicture streetIllustration
#define cueBefore(key) ((void)0)
#define cueAfter(key) ((void)0)
#define cueTaxi() ((void)0)
#ifdef REPLAY_EFFECTS_TEST
void cueWC(void);
#else
#define cueWC() ((void)0)
#endif
#endif

#endif
