/* Host stand-ins for SGDK. Trace the real audio.c decoder's YM writes. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef uint8_t u8;
typedef uint16_t u16;
static bool pal, tracing;
#define IS_PAL_SYSTEM pal
#define TRUE true
#define Z80_getAndRequestBus(wait) false
#define Z80_releaseBus() ((void)0)
#define PSG_reset()
#define PSG_setNoise(type, freq)
#define PSG_setEnvelope(channel, level) ((void)(level))
#define PSG_setFrequency(channel, freq) ((void)(freq))
#define PSG_setTone(channel, tone)
#define YM2612_reset()
#define YM2612_write(port, value)
void effectsInit(void) {}
void effectsStop(void) {}
void effectsTick(void) {}

static void YM2612_writeReg(u16 port, u16 reg, u16 value)
{
    if (tracing) printf(" %u %u %u", port, reg, value);
}

#include "../src/audio.c"

int main(int argc, char **argv)
{
    if (argc != 3) return 1;
    unsigned index = atoi(argv[1]);
    if (index >= sizeof(testTracks) / sizeof(testTracks[0])) return 1;
    pal = atoi(argv[2]) == 50;
    audioInit();
    if (clockRate != (pal ? 500 : 600)) return 1;
    audioPlay(testTracks[index].track);
    const u8 *end = song + testTracks[index].size - 1;
    tracing = true;
    unsigned elapsed = 0;
    while (row < end && *row)
    {
        /* Reconstruct tracker time before frame rounding, including merged rests. */
        bool due = untilRow <= 182;
        if (due) printf("%u", (elapsed + untilRow) / clockRate);
        audioTick();
        if (due) printf(" %d\n", (hat == 3) | ((kick == 4) << 1));
        elapsed += 182;
    }
    if (row != end || *row) return 1;
    printf("%u\n", (elapsed + untilRow) / clockRate);
    return 0;
}
