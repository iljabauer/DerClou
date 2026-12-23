#ifndef CLOU_UNLOCK_H
#define CLOU_UNLOCK_H

// Zero-initialize once at boot. Only a fresh title C can start an attempt.
typedef struct { unsigned char matched; } TitleUnlock;
typedef enum { UNLOCK_PASS, UNLOCK_CONSUME, UNLOCK_DONE } UnlockResult;

static inline int unlockEnabled(const TitleUnlock *state)
{
    return state->matched == 18;
}

void unlockBegin(TitleUnlock *state, unsigned pressed, unsigned buttons);
UnlockResult unlockPress(TitleUnlock *state, unsigned pressed, unsigned buttons);

#endif
