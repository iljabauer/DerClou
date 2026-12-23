#include <genesis.h>
#include "audio.h"
#include "intro.h"
#include "panel.h"
#include "voice.h"

typedef struct
{
    const u16 *palette, *data;
    u16 colors, frames, delay;
} Reel;

#include "intro_data.h"

_Static_assert((TILE_USER_INDEX + INTRO_SLOTS + 40 * 2 + FONT_LEN) * 32 <= 0xC000, "VRAM full");

// Anim_Play uses zero-based reels and one-based frames. The WAV version
// plays INTRO_11 whole at 427, skipping the CD offsets at 445 and 467.
static const struct
{
    u16 reel, frame;
    const char *key;
} speech[] = {
    {2, 100, "INTRO_02"}, {2, 143, "INTRO_03"},
    {3,   5, "INTRO_22"}, {3,  74, "INTRO_07"}, {3,  90, "INTRO_23"},
    {3, 118, "INTRO_08"}, {3, 137, "INTRO_13"}, {3, 177, "INTRO_18"},
    {3, 205, "INTRO_09"}, {3, 222, "INTRO_14"}, {3, 242, "INTRO_19"},
    {3, 260, "INTRO_15"}, {3, 293, "INTRO_20"}, {3, 327, "INTRO_10"},
    {3, 344, "INTRO_16"}, {3, 375, "INTRO_04"}, {3, 427, "INTRO_11"},
    {4,   5, "INTRO_17"}, {4,  44, "INTRO_21"}, {4,  66, "INTRO_05"},
    {4, 115, "INTRO_12"}, {4, 153, "INTRO_06"}
};

static u16 map[40 * 25];
static u16 held;

static bool tick(bool music)
{
    SYS_doVBlankProcess();
    if (music) audioTick();
    requirePad(music);
    u16 buttons = JOY_readJoypad(JOY_1);
    u16 pressed = buttons & ~held;
    held = buttons;
    return !(pressed & (BUTTON_A | BUTTON_B | BUTTON_START));
}

static const u16 *patchMap(const u16 *data)
{
    while (*data)
    {
        u16 count = *data++;
        u16 offset = *data++;
        while (count--) map[offset++] = TILE_USER_INDEX + *data++;
    }
    return data + 1;
}

static bool playReel(u16 index)
{
    const Reel *reel = &reels[index];
    const u16 *data = reel->data;
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    const bool music = index >= 2;
    const u16 cues = sizeof(speech) / sizeof(speech[0]);
    u16 cue = 0;
    while (cue < cues && speech[cue].reel < index) ++cue;
    u16 time = 0;
    VDP_setEnable(FALSE);
    PAL_setColors(0, reel->palette, reel->colors, CPU);
    // Load the first picture with the display off. Subsequent pictures
    // can reuse its patterns and only need a small number of new ones.
    while (*data)
    {
        u16 count = *data++;
        u16 slot = *data++;
        VDP_loadTileData((const u32 *)data, TILE_USER_INDEX + slot, count, DMA);
        data += count * 16;
    }
    data = patchMap(data + 1);
    VDP_setTileMapDataRect(BG_B, map, 0, 1, 40, 25, 40, CPU);
    VDP_setEnable(TRUE);

    for (u16 frame = 1; frame <= reel->frames; ++frame)
    {
        if ((index == 0 && (frame == 1 || frame == 5)) ||
            (index == 1 && (frame == 2 || frame == 27 || frame == 39 || frame == 53)))
            SND_PCM_startPlay((const u8 *)church_bell, sizeof(church_bell), SOUND_PCM_RATE_11025,
                              SOUND_PAN_CENTER, FALSE);
        if (cue < cues && speech[cue].reel == index && speech[cue].frame == frame)
            voicePlay(speech[cue++].key);

        // Frame delays are in sixtieths of a second, including uploads.
        time += reel->delay * hz;
        if (frame < reel->frames)
        {
            u16 queued = 0;
            while (*data)
            {
                u16 remaining = *data++;
                u16 slot = *data++;
                while (remaining)
                {
                    u16 count = min(96 - queued, remaining);
                    VDP_loadTileData((const u32 *)data, TILE_USER_INDEX + slot, count, DMA_QUEUE);
                    queued += count;
                    if (queued == 96)
                    {
                        if (!tick(music)) return FALSE;
                        time -= 60;
                        queued = 0;
                    }
                    data += count * 16;
                    slot += count;
                    remaining -= count;
                }
            }
            ++data;
        }
        while (time >= 120)
        {
            if (!tick(music)) return FALSE;
            time -= 60;
        }
        if (frame < reel->frames)
        {
            bool changed = *data != 0;
            data = patchMap(data);
            if (changed) VDP_setTileMapDataRect(BG_B, map, 0, 1, 40, 25, 40, DMA_QUEUE);
        }
        if (!tick(music)) return FALSE;
        time -= 60;
    }
    return TRUE;
}

void playIntro(void)
{
    requirePad(FALSE);
    held = JOY_readJoypad(JOY_1);
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    panelStill(INTRO_HINT, TILE_USER_INDEX + INTRO_SLOTS);
    PSG_reset();
    YM2612_reset();
    bool complete = playReel(0) && playReel(1);
    // The bells use the DAC until the title score takes over channel six.
    Z80_unloadDriver();
    audioInit();
    if (complete)
        for (u16 i = 2; i < sizeof(reels) / sizeof(reels[0]); ++i)
            if (!playReel(i)) break;
    voiceStop();
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
}
