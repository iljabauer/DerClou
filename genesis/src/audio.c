#include "audio.h"
#include "effects.h"
#include "voice.h"
#include "music.h"

static const u8 *song, *row;
static const u16 *notes;
static u16 clockRate, untilRow;
static u8 click, hat, kick;
static u8 levels[6], attenuation;

// Algorithm 4: use the first modulator/carrier pair and leave the other
// pair keyed off. The register order is operator 1, 3, 2, 4.
static const u8 patchRegs[] = {0x30, 0x38, 0x40, 0x48, 0x50, 0x58, 0x60, 0x68, 0x70, 0x78, 0x80, 0x88, 0xb0};
static const u8 patches[][13] = {
    {2, 1, 32, 22, 31, 29, 15, 11, 6, 5, 0x5a, 0x49, 0x14}, // keys
    {1, 1, 28, 17, 26, 22, 12, 10, 5, 4, 0x49, 0x38, 0x1c}, // lead
    {1, 1, 36, 24, 26, 22, 12, 10, 5, 4, 0x49, 0x38, 0x14}, // echo
    {1, 1, 22, 14, 31, 31, 17, 12, 9, 8, 0x6a, 0x49, 0x24}  // bass
};
static const u8 patchForVoice[] = {0, 0, 0, 1, 2, 3};
// Put the echo on FM6 so DAC one-shots never mask the bass. All six FM
// voices keep advancing, including the hidden echo while the DAC is on.
static const u8 key[] = {0, 1, 2, 4, 6, 5};

void audioInit(void)
{
    effectsInit();
    PSG_reset();
    PSG_setNoise(PSG_NOISE_TYPE_WHITE, PSG_NOISE_FREQ_CLOCK2);
    YM2612_reset();
    attenuation = 0;
    clockRate = IS_PAL_SYSTEM ? 500 : 600;
    bool taken = Z80_getAndRequestBus(TRUE);
    for (u16 i = 0; i < 6; i++)
        for (u16 j = 0; j < sizeof(patchRegs); j++)
            YM2612_writeReg(i / 3, patchRegs[j] + (key[i] & 3), patches[patchForVoice[i]][j]);
    if (!taken) Z80_releaseBus();
    audioPlay(MUSIC_TITLE);
}

// Keep tracker fades independent of speech. One YM level step is 0.75 dB.
static void setLevel(u16 i)
{
    YM2612_writeReg(i / 3, 0x48 + (key[i] & 3), levels[i] + attenuation);
}

static void resetVoices(void)
{
    for (u16 i = 0; i < 6; i++)
    {
        YM2612_writeReg(0, 0x28, key[i]);
        levels[i] = patches[patchForVoice[i]][3];
        setLevel(i);
    }
    row = song;
}

void audioPlay(Music track)
{
    if (track == MUSIC_TITLE)
    {
        effectsStop();
        voiceStop();
        attenuation = 0;
    }
    song = tracks[track];
    notes = (IS_PAL_SYSTEM ? palNotes : ntscNotes) + noteOffsets[track];
    bool taken = Z80_getAndRequestBus(TRUE);
    resetVoices();
    YM2612_write(0, 0x2a); // restore DAC address before letting the Z80 run
    if (!taken) Z80_releaseBus();
    untilRow = 0;
    hat = kick = 0;
    PSG_setEnvelope(2, 15);
    PSG_setEnvelope(3, 15);
}

static void playRow(void)
{
    bool taken = Z80_getAndRequestBus(TRUE);
    // Packed stream from convert_music.py. Zero duration loops; flags give
    // six changed voices and two drum hits. No unaligned word reads.
    if (!*row) resetVoices();
    u8 ticks = *row++, flags = *row++;
    for (u16 i = 0; i < 6; i++)
    {
        if (!(flags & (1 << i))) continue;
        u8 note = *row++;
        u16 port = i / 3, channel = key[i] & 3;
        if (note & 0x80)
        {
            levels[i] = patches[patchForVoice[i]][3] + *row++;
            setLevel(i);
            note &= 0x7f;
        }
        if (!note) continue;
        if (note == 127)
        {
            YM2612_writeReg(0, 0x28, key[i]);
            continue;
        }
        // Bit 15 marks a slide. Leave the key and envelope alone, including
        // slides during release. The other bits are the two YM registers.
        u16 pitch = notes[note - 1];
        if (!(pitch & 0x8000)) YM2612_writeReg(0, 0x28, key[i]);
        YM2612_writeReg(port, 0xa4 + channel, (pitch >> 8) & 0x3f);
        YM2612_writeReg(port, 0xa0 + channel, pitch & 255);
        if (!(pitch & 0x8000)) YM2612_writeReg(0, 0x28, 0x30 | key[i]);
    }
    YM2612_write(0, 0x2a);
    if (!taken) Z80_releaseBus();
    if (flags & 0x40) hat = 4;
    if (flags & 0x80) kick = 5;
    untilRow += clockRate * ticks;
}

void audioClick(bool back, bool moving)
{
    PSG_setFrequency(0, moving ? 880 : (back ? 440 : 660));
    click = moving ? 3 : 5;
}

void audioTick(void)
{
    u8 target = voiceActive() ? 16 : 0;
    if (target != attenuation)
    {
        attenuation = target;
        bool taken = Z80_getAndRequestBus(TRUE);
        for (u16 i = 0; i < 6; ++i) setLevel(i);
        YM2612_write(0, 0x2a);
        if (!taken) Z80_releaseBus();
    }
    // HSC ticks at 18.2 Hz, including frames spent uploading dialogue tiles.
    if (untilRow <= 182) playRow();
    untilRow -= 182;
    effectsTick();
    if (click) PSG_setEnvelope(0, 15 - 2 * --click);
    if (hat) PSG_setEnvelope(3, 15 - (attenuation ? 1 : 2) * --hat);
    if (kick)
    {
        PSG_setTone(2, 1020 - (kick - 1) * 112);
        PSG_setEnvelope(2, 15 - (attenuation ? 1 : 2) * --kick);
    }
}
