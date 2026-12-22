#ifndef SLOT_TEST_GENESIS_H
#define SLOT_TEST_GENESIS_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef uint16_t u16;
#define TRUE true
#define FALSE false
static inline void VDP_setEnable(bool on) { (void)on; }
static inline u16 uintToStr(uint32_t value, char *out, u16 width)
{
    return sprintf(out, "%0*u", width, (unsigned)value);
}

#endif
