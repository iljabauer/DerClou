#include <assert.h>
#include <stdio.h>
#include "panel.h"
#include "unlock.h"

static const unsigned sequence[] = {
    PAD_C, PAD_RIGHT, PAD_A, PAD_LEFT, PAD_A, PAD_UP,
    PAD_C, PAD_RIGHT, PAD_A, PAD_LEFT, PAD_A, PAD_UP,
    PAD_C, PAD_RIGHT, PAD_A, PAD_LEFT, PAD_A, PAD_UP
};
enum { LENGTH = sizeof sequence / sizeof sequence[0] };

static void expectDisabled(TitleUnlock state, unsigned start)
{
    assert(!unlockEnabled(&state));
    for (unsigned i = start; i < LENGTH; ++i)
        assert(unlockPress(&state, sequence[i], sequence[i]) == UNLOCK_PASS);
    assert(!unlockEnabled(&state));
}

// Neither inserting an extra press nor replacing one with a wrong button or
// chord may succeed. The mismatched press must reach the editor immediately.
static void reject(TitleUnlock state, unsigned index, unsigned pressed, unsigned buttons)
{
    if (!index) unlockBegin(&state, pressed, buttons);
    else assert(unlockPress(&state, pressed, buttons) == UNLOCK_PASS);
    expectDisabled(state, index);
    expectDisabled(state, index + 1);
}

int main(void)
{
    TitleUnlock state = {0};
    for (unsigned i = 0; i < LENGTH; ++i)
    {
        unsigned key = sequence[i];
        assert(!unlockEnabled(&state));
        // All other single buttons and chords, including X/Y/Z and Mode.
        // Also try the right edge while another button is still down.
        for (unsigned mask = 1; mask < 4096; ++mask)
        {
            if (mask == key) continue;
            reject(state, i, mask, mask);
            if (mask & key) reject(state, i, key, mask);
        }
        if (!i) unlockBegin(&state, key, key);
        else
        {
            UnlockResult expected = i == 17 ? UNLOCK_DONE :
                                    i == 6 || i == 12 ? UNLOCK_CONSUME : UNLOCK_PASS;
            assert(unlockPress(&state, key, key) == expected);
        }
        // Holding, idling and releasing generate no additional presses.
        assert(unlockPress(&state, 0, key) == UNLOCK_PASS);
        assert(unlockPress(&state, 0, 0) == UNLOCK_PASS);
        // Another C always cancels immediately after either consumed C.
        if (key == PAD_C)
        {
            TitleUnlock copy = state;
            assert(unlockPress(&copy, PAD_C, PAD_C) == UNLOCK_PASS);
            assert(!unlockEnabled(&copy));
        }
    }
    assert(unlockEnabled(&state));
    unlockBegin(&state, PAD_C, PAD_C);
    for (unsigned i = 1; i < LENGTH; ++i)
        assert(unlockPress(&state, sequence[i], sequence[i]) == UNLOCK_PASS);
    assert(unlockEnabled(&state));

    // Cold boot: no starting inside the editor. Returning to the title
    // partway through starts a fresh attempt, with all 18 presses required.
    state = (TitleUnlock){0};
    expectDisabled(state, 0);
    unlockBegin(&state, PAD_C, PAD_C);
    for (unsigned i = 1; i < 12; ++i)
        assert(unlockPress(&state, sequence[i], sequence[i]) != UNLOCK_DONE);
    unlockBegin(&state, PAD_C, PAD_C);
    for (unsigned i = 1; i < LENGTH; ++i)
    {
        assert(!unlockEnabled(&state));
        unlockPress(&state, sequence[i], sequence[i]);
    }
    assert(unlockEnabled(&state));
    puts("Title unlock: 18 presses, cancel, mismatches, chords and session reset passed");
    return 0;
}
