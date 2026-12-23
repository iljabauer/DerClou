#ifndef CLOU_RANDOM_GAME_H
#define CLOU_RANDOM_GAME_H

#include <stdint.h>

// xorshift32, starting from a nonzero state. Scale the high word so the
// product fits in 32 bits on the 68000. Even a bound of one costs a draw.
static inline uint16_t gameDraw(uint32_t *state, uint16_t exclusive)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (uint16_t)(((x >> 16) * exclusive) >> 16);
}

static inline uint16_t gameDrawBelow(void *context, uint16_t exclusive)
{
    return gameDraw(context, exclusive);
}

#endif
