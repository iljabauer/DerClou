#include "panel.h"
#include "unlock.h"

// Open password entry immediately, even when a chord disqualifies the attempt.
void unlockBegin(TitleUnlock *state, unsigned pressed, unsigned buttons)
{
    if (!unlockEnabled(state))
        state->matched = pressed == PAD_C && buttons == PAD_C;
}

// Feed edges and the complete sample from the same frame. Pass edits through
// as usual; only the two matching cancel presses and final Up are consumed.
UnlockResult unlockPress(TitleUnlock *state, unsigned pressed, unsigned buttons)
{
    static const unsigned char code[] = {PAD_C, PAD_RIGHT, PAD_A, PAD_LEFT, PAD_A, PAD_UP};
    if (!pressed || !state->matched || unlockEnabled(state)) return UNLOCK_PASS;
    if (pressed != buttons || pressed != code[state->matched % sizeof code])
    {
        state->matched = 0;
        return UNLOCK_PASS;
    }
    ++state->matched;
    if (unlockEnabled(state)) return UNLOCK_DONE;
    return pressed == PAD_C ? UNLOCK_CONSUME : UNLOCK_PASS;
}
