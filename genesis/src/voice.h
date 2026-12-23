#ifndef CLOU_VOICE_H
#define CLOU_VOICE_H

#if defined(__m68k__) || defined(VOICE_TEST)
// Only the intro and Victoria Station use speech. NULL or an unknown key stops it.
void voicePlay(const char *key);
void voiceStop(void);
int voiceActive(void);

#else
static inline void voicePlay(const char *key) { (void)key; }
static inline void voiceStop(void) {}
#endif

#endif
