#ifndef CLOU_VOICE_H
#define CLOU_VOICE_H

#if defined(__m68k__) || defined(VOICE_TEST)
// A new key replaces any unrendered speech. NULL or an unknown key stops it.
void voicePlay(const char *key);
void voiceStop(void);
int voiceActive(void);

// Unsigned 6 kHz mono. Return the number written, without padding at EOF.
unsigned voiceRender(unsigned char *dst, unsigned capacity);
#else
static inline void voicePlay(const char *key) { (void)key; }
static inline void voiceStop(void) {}
#endif

#endif
