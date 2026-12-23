#include <genesis.h>
#include "effects.h"
#include "voice.h"

typedef struct
{
    const u8 *data;
    u16 length;
} Sample;

#include "effects_data.h"
_Static_assert(sizeof(samples) / sizeof(samples[0]) == SFX_COUNT, "Missing PCM cue");

// Z80 reads a 256-byte local ring, never the main bus (ROM, SRAM or DMA).
// The 68000 owns the YM address latch and leaves it at $2a after FM writes.
// 560 T-states/sample before BUSREQ pauses, approximately 6 kHz in both regions.
enum { WRITE_POS = 0x100, READ_POS = 0x101, RING = 0x200 };
static const u8 player[] = {
    0xf3,                       //      di
    0x21, 0x00, RING >> 8,      //      ld hl,$0200
    0x3a, 0x00, WRITE_POS >> 8, // next:ld a,($0100)
    0xbd,                       //      cp l
    0x28, 0xfa,                 //      jr z,next
    0x7e,                       //      ld a,(hl)
    0x32, 0x01, 0x40,           //      ld ($4001),a
    0x2c,                       //      inc l
    0x7d,                       //      ld a,l
    0x32, 0x01, READ_POS >> 8,  //      ld ($0101),a
    0x06, 37,                   //      ld b,37
    0x10, 0xfe,                 // wait:djnz wait
    0x18, 0xeb                  //      jr next
};

static Sample pending;
static u8 writePos;
static bool active;
static u8 mix[176];

void effectsInit(void)
{
    // playIntro has just unloaded the bell driver. Replace SGDK's idle loop
    // in place: reloading a full sound driver would clear 8 KiB twice. Reset
    // also resets the YM, so do this only BEFORE installing the FM patches.
    SYS_disableInts();
    Z80_requestBus(TRUE);
    Z80_upload(0, player, sizeof(player));
    Z80_write(WRITE_POS, 0);
    Z80_write(READ_POS, 0);
    Z80_startReset();
    Z80_releaseBus();
    waitSubTick(50);
    Z80_endReset();
    SYS_enableInts();
    pending.length = writePos = 0;
    active = FALSE;
    voiceStop();
}

void effectsPlay(Effect cue)
{
    if ((unsigned)cue < SFX_COUNT) pending = samples[cue];
}

void effectsStop(void)
{
    pending.length = 0; // let the Z80 drain the short queue
}

// The Jaguar explosion can overlap the narrator. Leave the effect at
// half volume under speech and resume it at full volume after the last byte.
static u16 render(u16 capacity)
{
    u16 speech = voiceRender(mix, capacity);
    u16 length = min(capacity, pending.length);
    for (u16 i = 0; i < length; ++i)
    {
        u8 sample = *pending.data++;
        if (i < speech)
        {
            s16 value = mix[i] + (sample >> 1) - 64;
            mix[i] = value < 0 ? 0 : value > 255 ? 255 : value;
        }
        else mix[i] = sample;
    }
    pending.length -= length;
    return max(speech, length);
}

void effectsTick(void)
{
    bool speaking = voiceActive();
    if (!active && !pending.length && !speaking) return;
    bool taken = Z80_getAndRequestBus(TRUE);
    u8 queued = writePos - Z80_read(READ_POS);
    if (speaking || pending.length)
    {
        // Let the Z80 keep playing during decode. It can only free more
        // space before we reacquire the bus. Leave extra headroom for the
        // next frame's decode and tile uploads during speech.
        u16 count;
        const u8 *src;
        if (speaking)
        {
            if (!taken) Z80_releaseBus();
            count = render(min(sizeof(mix), 224U - queued));
            if (!taken) Z80_requestBus(TRUE);
            src = mix;
        }
        else
        {
            count = queued < 176 ? min(pending.length, 176 - queued) : 0;
            src = pending.data;
            pending.length -= count;
            pending.data += count;
        }
        // Publish only once all bytes (including a wrap) are valid.
        u16 first = min(count, 256 - writePos);
        vu8 *dst = (vu8 *)(Z80_RAM + RING + writePos);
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
        active = FALSE;
    }
    if (!taken) Z80_releaseBus();
}
