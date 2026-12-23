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
#define VOICE_TEST
static bool speaking;
int voiceActive(void) { return speaking; }
void voiceStop(void) { speaking = false; }
void effectsInit(void) {}
void effectsStop(void) {}
void effectsTick(void) {}

static u8 carriers[2][3];
static void YM2612_writeReg(u16 port, u16 reg, u16 value)
{
    if (reg >= 0x48 && reg <= 0x4a) carriers[port][reg - 0x48] = value;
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
    // Cover a tracker fade during speech and recovery without a key-on.
    audioPlay(MUSIC_END);
    speaking = true;
    audioTick();
    if (carriers[1][0] != 17 + 63 + 16) return 1;
    for (unsigned frame = 1; frame < (pal ? 50 : 60); ++frame) audioTick();
    if (carriers[1][0] != 17 + 52 + 16) return 1;
    speaking = false;
    audioTick();
    if (carriers[1][0] != 17 + 52) return 1;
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
