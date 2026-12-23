#include <genesis.h>
#include "effects.h"

typedef struct
{
    const u8 *data;
    u16 length;
} Sample;

#include "effects_data.h"
_Static_assert(sizeof(samples) / sizeof(samples[0]) == SFX_COUNT, "Missing PCM cue");

// dac.s80 consumes a 256-byte ring in Z80 RAM.
extern const u8 dac[256];
enum { WRITE_POS = 0x100, READ_POS, RING = 0x200 };
static Sample pending;
static u8 writePos;
static bool active;

void effectsInit(void)
{
    // Replace SGDK's idle loop after the bells, before installing FM patches.
    SYS_disableInts();
    Z80_requestBus(TRUE);
    Z80_upload(0, dac, sizeof(dac));
    Z80_write(WRITE_POS, 0);
    Z80_write(READ_POS, 0);
    Z80_startReset();
    Z80_releaseBus();
    waitSubTick(50);
    Z80_endReset();
    SYS_enableInts();
    pending.length = writePos = 0;
    active = FALSE;
}

void effectsPlay(Effect cue)
{
    if ((unsigned)cue < SFX_COUNT) pending = samples[cue];
}

void effectsStop(void)
{
    pending.length = 0; // let the Z80 drain the short queue
}

void effectsTick(void)
{
    if (!active && !pending.length) return;
    bool taken = Z80_getAndRequestBus(TRUE);
    u8 queued = writePos - Z80_read(READ_POS);
    if (pending.length)
    {
        u16 count = min(pending.length, 176 - queued);
        u16 first = min(count, 256 - writePos);
        vu8 *dst = (vu8 *)(Z80_RAM + RING + writePos);
        const u8 *src = pending.data;
        pending.length -= count;
        pending.data += count;
        writePos += count;
        count -= first;
        while (first--) *dst++ = *src++;
        dst = (vu8 *)(Z80_RAM + RING);
        while (count--) *dst++ = *src++;
        Z80_write(WRITE_POS, writePos);
        if (!active)
        {
            YM2612_writeReg(0, 0x2a, 128);
            YM2612_enableDAC();
            YM2612_write(0, 0x2a);
            active = TRUE;
        }
    }
    else if (!queued)
    {
        YM2612_disableDAC();
        YM2612_write(0, 0x2a);
        active = FALSE;
    }
    if (!taken) Z80_releaseBus();
}
