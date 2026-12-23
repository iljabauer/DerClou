/* Exercise the real DAC queue with a Z80 consumer and two synthetic streams. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef volatile u8 vu8;
typedef uint16_t u16;
typedef int16_t s16;
#define TRUE true
#define FALSE false
#define min(a,b) ((a) < (b) ? (a) : (b))
#define max(a,b) ((a) > (b) ? (a) : (b))
static bool takenBus, dac;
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
#define YM2612_enableDAC() (dac = true)
#define YM2612_disableDAC() (dac = false)

static bool Z80_getAndRequestBus(bool wait)
{
    assert(wait && !takenBus);
    takenBus = true;
    return false;
}

#define VOICE_TEST
#include "../src/effects.c"

static unsigned remaining;
int voiceActive(void) { return remaining != 0; }
void voiceStop(void) { remaining = 0; }

unsigned voiceRender(unsigned char *dst, unsigned capacity)
{
    assert(!takenBus && capacity <= sizeof(mix));
    unsigned n = min(remaining, capacity);
    for (unsigned i = 0; i < n; ++i) dst[i] = (--remaining & 1) ? 250 : 5;
    return n;
}

int main(void)
{
    for (unsigned hz = 50; hz <= 60; hz += 10)
    {
        effectsInit();
        effectsPlay(SFX_BLAST);
        const Sample *blast = &samples[SFX_BLAST];
        remaining = 5000;
        unsigned played = 0;
        while (played < blast->length)
        {
            effectsTick();
            assert(dac && !takenBus);
            unsigned n = min(6000 / hz, blast->length - played);
            for (unsigned i = 0; i < n; ++i, ++played)
            {
                u8 pos = Z80_read(READ_POS);
                assert(pos != Z80_read(WRITE_POS));
                int expected = blast->data[played];
                if (played < 5000)
                {
                    expected = (played % 2 ? 5 : 250) + expected / 2 - 64;
                    expected = max(0, min(expected, 255));
                }
                assert(Z80_RAM[RING + pos] == expected);
                Z80_write(READ_POS, pos + 1);
            }
        }
        effectsTick();
        assert(!dac && !takenBus && !remaining && !pending.length);
        // A skip with the voice queue above the ordinary effect threshold
        // must not underflow the free-space calculation.
        remaining = 1000;
        effectsTick();
        effectsTick();
        voiceStop();
        effectsPlay(SFX_TOOL);
        effectsTick();
        assert(pending.length == samples[SFX_TOOL].length);
        effectsStop();
        Z80_write(READ_POS, Z80_read(WRITE_POS));
        effectsTick();
        assert(!dac && !takenBus);
    }
    puts("50/60 Hz: voice and explosion, saturation, ring wrap, skip and drain OK");
}
