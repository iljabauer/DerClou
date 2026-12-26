/* Simulate the Z80 consuming the effect ring at 6 kHz. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef volatile u8 vu8;
typedef uint16_t u16;
#define TRUE true
#define FALSE false
#define min(a,b) ((a) < (b) ? (a) : (b))
static bool takenBus, enabled;
const u8 dac[256] = {0};
static u8 Z80_RAM[8192];
#define SYS_disableInts()
#define SYS_enableInts()
#define Z80_upload(pos, data, length) memcpy(Z80_RAM + pos, data, length)
#define Z80_read(pos) Z80_RAM[pos]
#define Z80_write(pos, value) (Z80_RAM[pos] = (value))
#define Z80_requestBus(wait) (takenBus = true)
#define Z80_releaseBus() (takenBus = false)
#define Z80_startReset()
#define Z80_endReset()
#define waitSubTick(n)
#define YM2612_writeReg(port, reg, value) assert(takenBus)
#define YM2612_write(port, value) assert(takenBus && (value) == 0x2a)
#define YM2612_enableDAC() (enabled = true)
#define YM2612_disableDAC() (enabled = false)

static bool Z80_getAndRequestBus(bool wait)
{
    assert(wait && !takenBus);
    takenBus = true;
    return false;
}

#include "../src/effects.c"

static void consume(const u8 *expected, unsigned count)
{
    assert(enabled && !takenBus);
    for (unsigned i = 0; i < count; ++i)
    {
        u8 pos = Z80_read(READ_POS);
        assert(pos != Z80_read(WRITE_POS));
        assert(Z80_RAM[RING + pos] == expected[i]);
        Z80_write(READ_POS, pos + 1);
    }
}

int main(void)
{
    for (unsigned hz = 50; hz <= 60; hz += 10)
    {
        unsigned perFrame = 6000 / hz;
        effectsInit();
        for (unsigned cue = 0; cue < SFX_COUNT; ++cue)
        {
            const Sample *sample = &samples[cue];
            assert(sample->length);
            effectsPlay(cue);
            for (unsigned played = 0; played < sample->length; played += perFrame)
            {
                effectsTick();
                consume(sample->data + played, min(perFrame, sample->length - played));
            }
            effectsTick();
            assert(!enabled && !takenBus && !pending.length);
        }

        // Replacement and stop both preserve samples already queued.
        effectsPlay(SFX_BLAST);
        effectsTick();
        consume(samples[SFX_BLAST].data, perFrame);
        effectsPlay(SFX_RING);
        effectsTick();
        consume(samples[SFX_BLAST].data + perFrame, 176 - perFrame);
        effectsStop();
        effectsTick();
        consume(samples[SFX_RING].data, perFrame);
        effectsTick();
        assert(!enabled && !takenBus && !pending.length);

        // Two ticks can share one VBlank. Protect the attack from a WC,
        // give a coincident police arrival priority, and defer a chase.
        effectsPlay(SFX_WC);
        effectsPlay(SFX_ALARM);
        effectsPlay(SFX_WC);
        assert(pending.data == samples[SFX_ALARM].data);
        effectsPlay(SFX_CAR);
        for (unsigned i = 0; i < 3000 / perFrame; ++i)
        {
            effectsTick();
            consume(samples[SFX_ALARM].data + i * perFrame, perFrame);
        }
        effectsTick();
        assert(playing == SFX_CAR);
        effectsPlay(SFX_ALARM);
        effectsPlay(SFX_POLICE);
        effectsPlay(SFX_ALARM);
        effectsPlay(SFX_WC);
        assert(pending.data == samples[SFX_POLICE].data);
        effectsStop();
    }
    printf("50/60 Hz: %d PCM effects, ring wrap, replacement and stop OK\n", SFX_COUNT);
}
