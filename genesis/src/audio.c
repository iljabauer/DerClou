#include "audio.h"
#include "effects.h"
#include "music.h"

static const u8 *song, *row;
static const u16 *notes, *tones;
static u16 clockRate, frameStep, untilRow;
static u8 click, hat, kick, splitKeys;
static u8 hatLevel, kickLevel, kickStep, harmony[2];
static u32 lastTick;

// Algorithm 4: two independent modulator/carrier pairs. FM3 special mode
// gives the second pair its own pitch. Keep the echo on FM6 under the DAC.
static const u8 patchRegs[] = {0x30, 0x38, 0x40, 0x48, 0x50, 0x60, 0x70, 0x80, 0x58, 0x68, 0x78, 0x88};
static const u8 key[] = {0, 1, 2, 4, 6, 5, 2};
static const u8 slot[] = {0, 1, 2, 0, 2, 1, 6};
static const u8 gainTL[] = {18, 18, 18, 13, 19, 12, 19};

static u8 carrierTL(u16 i)
{
    // STREET3's three additive chords lose their second audible operator
    // in algorithm 4. Bring them up 12 dB against the two bass lines.
    return i < 3 && song == score_STREET3 ? 2 : gainTL[i];
}

void audioInit(void)
{
    effectsInit();
    PSG_reset();
    YM2612_reset();
    // Frames per desktop mixer buffer (2423/44100 s), using the console
    // master clock divided by 3420 cycles/line and 313 or 262 lines.
    clockRate = IS_PAL_SYSTEM ? 71 : 2196;
    frameStep = IS_PAL_SYSTEM ? 26 : 667;
    tones = IS_PAL_SYSTEM ? palTones : ntscTones;
    bool taken = Z80_getAndRequestBus(TRUE);
    YM2612_writeReg(0, 0x27, 0x40);
    if (!taken) Z80_releaseBus();
    audioPlay(MUSIC_TITLE);
}

static void setPatch(u16 i, u8 index)
{
    const u8 *patch = patches[index];
    u16 port = key[i] >> 2;
    for (u16 j = 0; j < sizeof(patchRegs); j++)
        YM2612_writeReg(port, patchRegs[j] + slot[i], patch[j] + (j == 3 ? carrierTL(i) : 0));
    // Only the first pair has feedback.
    if (i != 6) YM2612_writeReg(port, 0xb0 + slot[i], patch[12]);
}

static void resetVoices(void)
{
    for (u16 i = 0; i < 6; i++) YM2612_writeReg(0, 0x28, key[i]);
    splitKeys = 0;
    for (u16 i = 0; i < 7; i++)
        if (song[i] != 255) setPatch(i, song[i]);
    row = song + 7;
    hat = kick = harmony[0] = harmony[1] = 0;
    for (u16 i = 1; i < 4; i++) PSG_setEnvelope(i, 15);
}

void audioPlay(Music track)
{
    if (track == MUSIC_TITLE) effectsStop();
    song = tracks[track];
    notes = (IS_PAL_SYSTEM ? palNotes : ntscNotes) + noteOffsets[track];
    bool taken = Z80_getAndRequestBus(TRUE);
    resetVoices();
    YM2612_write(0, 0x2a); // restore DAC address before letting the Z80 run
    if (!taken) Z80_releaseBus();
    untilRow = frameStep / 2;
}

static void gate(u16 i, bool on)
{
    u8 mask = i == 6 ? 0xc0 : 0x30;
    u8 value = on ? mask : 0;
    if (key[i] == 2)
    {
        splitKeys = (splitKeys & ~mask) | value;
        value = splitKeys;
    }
    YM2612_writeReg(0, 0x28, value | key[i]);
}

static void frequency(u16 port, u16 reg, u16 pitch)
{
    YM2612_writeReg(port, reg + 4, (pitch >> 8) & 0x3f);
    YM2612_writeReg(port, reg, pitch & 255);
}

static void playRow(void)
{
    bool taken = Z80_getAndRequestBus(TRUE);
    // Packed stream from convert_music.py. Zero duration loops.
    if (!*row) resetVoices();
    u8 ticks = *row++, flags = *row++;
    u8 drums = ticks & 128 ? *row++ : 0;
    if (flags & 128)
        for (u16 i = 0; i < 2; i++)
        {
            u8 note = *row++;
            if (!note) continue;
            u16 tone = note == 127 ? (15 << 10) : tones[note - 1];
            if (note != 127) PSG_setTone(i + 1, tone & 1023);
            harmony[i] = (15 - (tone >> 10)) * 24;
            PSG_setEnvelope(i + 1, tone >> 10);
        }
    for (u16 i = 0; i < 7; i++)
    {
        if (!(flags & (1 << i))) continue;
        u8 event = *row++, note = event & 127;
        u16 port = key[i] >> 2;
        // Bit 15 marks a slide. Leave the key and envelope alone, including
        // slides during release. The other bits are the two YM registers.
        u16 pitch = note && note != 127 ? notes[note - 1] : 0;
        if (note && !(pitch & 0x8000)) gate(i, false);
        if (event & 0x80)
        {
            u8 command = *row++;
            if (command >= 128) setPatch(i, command - 128);
            else if (command >= 64) YM2612_writeReg(port, 0x40 + slot[i], command - 64 + 8);
            else YM2612_writeReg(port, 0x48 + slot[i], command + carrierTL(i));
        }
        if (!pitch) continue;
        if (i == 2 || i == 6)
        {
            frequency(0, i == 2 ? 0xa9 : 0xa8, pitch);
            frequency(0, i == 2 ? 0xaa : 0xa2, pitch);
        }
        else frequency(port, 0xa0 + slot[i], pitch);
        if (!(pitch & 0x8000)) gate(i, true);
    }
    YM2612_write(0, 0x2a);
    if (!taken) Z80_releaseBus();
    if (drums & 15)
    {
        PSG_setNoise(PSG_NOISE_TYPE_WHITE, drums & 8 ? PSG_NOISE_FREQ_CLOCK2 : PSG_NOISE_FREQ_CLOCK8);
        hat = 4;
        hatLevel = 9 - (drums & 7);
    }
    if (drums >> 4)
    {
        kick = 5;
        kickLevel = 8 - ((drums >> 4) & 7);
        kickStep = drums & 128 ? 160 : 96;
    }
    untilRow += clockRate * (ticks & 127);
}

void audioClick(bool back, bool moving)
{
    PSG_setFrequency(0, moving ? 880 : (back ? 440 : 660));
    click = moving ? 3 : 5;
}

void audioTick(void)
{
    lastTick = vtimer;
    if (untilRow <= frameStep) playRow();
    untilRow -= frameStep;
    effectsTick();
    if (click) PSG_setEnvelope(0, 15 - 2 * --click);
    for (u16 i = 0; i < 2; i++)
        if (harmony[i] && !(--harmony[i] % 24)) PSG_setEnvelope(i + 1, 15 - harmony[i] / 24);
    if (hat)
    {
        u16 level = 15 + hatLevel - 3 * --hat;
        PSG_setEnvelope(3, level > 15 ? 15 : level);
    }
    if (kick)
    {
        PSG_setTone(2, 1020 - (kick - 1) * kickStep);
        u16 level = 15 + kickLevel - 3 * --kick;
        PSG_setEnvelope(2, level > 15 ? 15 : level);
    }
}

void audioService(void)
{
    if (lastTick != vtimer) audioTick();
}
