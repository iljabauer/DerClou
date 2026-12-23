#include <stdint.h>
#include <genesis.h>
#include "effects.h"
#include "voice.h"

typedef struct
{
    const u8 *data;
    u16 length;
} Sample;

typedef struct
{
    const char *key;
    const uint8_t *data;
    uint32_t length;
} VoiceClip;

#include "effects_data.h"
#include "voice_data.h"
_Static_assert(sizeof(samples) / sizeof(samples[0]) == SFX_COUNT, "Missing PCM cue");

// dac.s80: effects use a local 256-byte ring. The intro and station have
// no simultaneous effects, so the Z80 can read their PCM directly from ROM.
extern const u8 dac[256];
enum { WRITE_POS = 0x100, READ_POS, REQUEST, FINISHED, BANK, PAGE, PAGES,
       REGION = 0x108, RING = 0x200 };
static Sample pending;
static u8 writePos, request;
static bool active;
static const VoiceClip *voiceClip;

void effectsInit(void)
{
    // Replace SGDK's idle loop after the bells, before installing FM patches.
    SYS_disableInts();
    Z80_requestBus(TRUE);
    Z80_upload(0, dac, sizeof(dac));
    Z80_write(WRITE_POS, 0);
    Z80_write(READ_POS, 0);
    Z80_write(REQUEST, 0);
    Z80_write(FINISHED, 0);
    Z80_write(REGION, IS_PAL_SYSTEM ? 1 : 0);
    Z80_startReset();
    Z80_releaseBus();
    waitSubTick(50);
    Z80_endReset();
    SYS_enableInts();
    pending.length = writePos = request = 0;
    active = FALSE;
    voiceClip = 0;
}

void effectsPlay(Effect cue)
{
    if ((unsigned)cue < SFX_COUNT) pending = samples[cue];
}

void effectsStop(void)
{
    pending.length = 0; // let the Z80 drain the short queue
}

static void enableDAC(void)
{
    YM2612_writeReg(0, 0x2a, 128);
    YM2612_enableDAC();
    YM2612_write(0, 0x2a);
    active = TRUE;
}

// The request number lets the Z80 acknowledge completion without clobbering
// a newer play/stop command, even when interrupted during a bank change.
static void setVoice(const VoiceClip *clip)
{
    if (!clip && !voiceClip) return;
    bool taken = Z80_getAndRequestBus(TRUE);
    u16 pages = 0;
    if (clip)
    {
        uintptr_t address = (uintptr_t)clip->data;
        Z80_write(BANK, address >> 15);
        Z80_write(PAGE, (address >> 8) | 0x80);
        pages = (clip->length + 255) >> 8;
        if (!active) enableDAC();
    }
    Z80_write(PAGES, pages & 255);
    Z80_write(PAGES + 1, pages >> 8);
    ++request;
    Z80_write(REQUEST, request);
    voiceClip = clip;
    if (!taken) Z80_releaseBus();
}

void voiceStop(void)
{
    setVoice(0);
}

int voiceActive(void)
{
    return voiceClip != 0;
}

void voicePlay(const char *key)
{
    if (key)
        for (u16 i = 0; i < sizeof(voiceClips) / sizeof(*voiceClips); ++i)
        {
            const char *a = key, *b = voiceClips[i].key;
            while (*a && *a == *b) { ++a; ++b; }
            if (*a == *b)
            {
                setVoice(&voiceClips[i]);
                return;
            }
        }
    voiceStop();
}

void effectsTick(void)
{
    if (!active && !pending.length) return;
    bool taken = Z80_getAndRequestBus(TRUE);
    if (voiceClip && Z80_read(FINISHED) == request) voiceClip = 0;
    if (!voiceClip)
    {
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
            if (!active) enableDAC();
        }
        else if (!queued)
        {
            YM2612_disableDAC();
            YM2612_write(0, 0x2a);
            active = FALSE;
        }
    }
    if (!taken) Z80_releaseBus();
}
