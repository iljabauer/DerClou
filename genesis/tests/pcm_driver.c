/* Check the ROM playback commands and simulate the effect ring consumer. */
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

#define VOICE_TEST
static bool pal;
#define IS_PAL_SYSTEM pal
#include "../src/effects.c"

int main(void)
{
    for (unsigned hz = 50; hz <= 60; hz += 10)
    {
        pal = hz == 50;
        effectsInit();
        assert(Z80_read(REGION) == pal);
        voicePlay("short");
        assert(enabled && voiceActive() && !takenBus);
        assert(Z80_read(BANK) == 0x24 && Z80_read(PAGE) == 0xb4);
        assert(Z80_read(PAGES) == 1 && !Z80_read(PAGES + 1));
        u8 previous = Z80_read(REQUEST);
        voicePlay("long");
        assert(Z80_read(BANK) == 0x5f && Z80_read(PAGE) == 0xed);
        assert(Z80_read(PAGES) == 0x13 && Z80_read(PAGES + 1) == 8);
        Z80_write(FINISHED, previous);
        effectsTick();
        assert(enabled && voiceActive());
        Z80_write(FINISHED, Z80_read(REQUEST));
        effectsTick();
        assert(!enabled && !voiceActive());
        voicePlay("long");
        voicePlay("missing");
        assert(!voiceActive() && !Z80_read(PAGES) && !Z80_read(PAGES + 1));
        effectsTick();
        assert(!enabled);
        effectsPlay(SFX_BLAST);
        const Sample *blast = &samples[SFX_BLAST];
        unsigned played = 0;
        while (played < blast->length)
        {
            effectsTick();
            assert(enabled && !takenBus);
            unsigned n = min(6000 / hz, blast->length - played);
            for (unsigned i = 0; i < n; ++i, ++played)
            {
                u8 pos = Z80_read(READ_POS);
                assert(pos != Z80_read(WRITE_POS));
                assert(Z80_RAM[RING + pos] == blast->data[played]);
                Z80_write(READ_POS, pos + 1);
            }
        }
        effectsTick();
        assert(!enabled && !takenBus && !pending.length);
    }
    puts("50/60 Hz: ROM pages, replacement, completion, skip and effect ring OK");
}
