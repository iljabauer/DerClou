#include <genesis.h>
#include "audio.h"
#include "intro.h"
#include "panel.h"

typedef struct
{
    const u16 *palette, *data;
    u16 colors, frames, delay;
} Reel;

#include "intro_data.h"

_Static_assert((TILE_USER_INDEX + INTRO_SLOTS + 40 * 2 + FONT_LEN) * 32 <= 0xC000, "VRAM full");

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
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
}
