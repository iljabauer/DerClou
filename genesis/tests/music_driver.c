/* Host stand-ins for SGDK. Trace the real audio.c decoder's YM writes. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
static u32 vtimer;
static bool pal, tracing;
#define IS_PAL_SYSTEM pal
#define TRUE true
#define Z80_getAndRequestBus(wait) false
#define Z80_releaseBus() ((void)0)
#define PSG_reset()
#define PSG_NOISE_FREQ_CLOCK2 0
#define PSG_NOISE_FREQ_CLOCK8 2
#define PSG_setNoise(type, freq) YM2612_writeReg(2, 3, freq)
#define PSG_setEnvelope(channel, level) YM2612_writeReg(3, channel, level)
#define PSG_setFrequency(channel, freq) ((void)(freq))
#define PSG_setTone(channel, tone) YM2612_writeReg(2, channel, tone)
#define YM2612_reset()
#define YM2612_write(port, value)
void effectsInit(void) {}
void effectsStop(void) {}
void effectsTick(void) {}

static u8 carriers[2][3];
static u8 mode;
static void YM2612_writeReg(u16 port, u16 reg, u16 value)
{
    if (reg >= 0x48 && reg <= 0x4a) carriers[port][reg - 0x48] = value;
    if (reg == 0x27) mode = value;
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
    if (mode != 0x40) return 1;
    // Check the lead fade after one second and its reset on track change.
    audioPlay(MUSIC_END);
    audioTick();
    if (carriers[1][0] != 13 + 63) return 1;
    for (unsigned frame = 1; frame < (pal ? 50 : 60); ++frame)
    {
        ++vtimer;
        // A skipped observation can process many game minutes per VBlank.
        audioService();
        audioService();
    }
    if (carriers[1][0] != 13 + 52) return 1;
    tracing = true;
    printf("-1 -1");
    audioPlay(testTracks[index].track);
    putchar('\n');
    const u8 *end = song + testTracks[index].size - 1;
    for (unsigned frame = 0; frame < 50000; ++frame)
    {
        if (row > end || (!*row && row != end)) return 1;
        tracing = untilRow <= frameStep;
        bool repeat = tracing && row == end;
        if (tracing) printf("%u %u", (frame * frameStep + untilRow) / clockRate, frame);
        ++vtimer;
        audioService();
        audioService();
        if (tracing) printf(" %d\n", (hat == 3) | ((kick == 4) << 1));
        if (repeat) return row > song && row < end ? 0 : 1;
    }
    return 1;
}
