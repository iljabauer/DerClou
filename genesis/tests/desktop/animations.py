#!/usr/bin/env python3
"""After building the cartridge, compare London with one cycle of the Profi SDL animator."""

import os
import subprocess

import compare as pc


PROBE = r'''
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include <stdbool.h>
#undef NDEBUG
#include <assert.h>

static uint32_t animations(void);
#define Menu(...) 0
#define PlayStory() animations()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// Supply the same jitter draws to the original animator only.
static uint16_t seed;
static unsigned jitter(unsigned low, unsigned high)
{
    assert(!low && high == 3);
    seed = (uint16_t)(seed * 25173u + 13849u);
    return (uint32_t)seed * high >> 16;
}
#define CalcRandomNr jitter
#include "anim/sysanim.c"
#undef CalcRandomNr

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
enum { TILE_USER_INDEX = 16, BG_A = 0, BG_B = 1, PAL0 = 0, PAL2 = 2, CPU = 0, DMA, DMA_QUEUE };
static u32 vtimer;
static int IS_PAL_SYSTEM;
static u16 tiles[720][16], cells[18][40], loaded;
static u16 overlay[18][40], cram[48], phoneStart;
static unsigned transfers, rings, panels, blanks;
static unsigned updates, maxBytes, timed, skip, blasts, blastFrame, maps[2], stages;
#define VDP_setEnable(on) do { ++blanks; if (!(on)) loaded = 0; } while (0)
#define VDP_clearPlane(...) (++blanks)
static void PAL_setPalette(int bank, const u16 *src, int mode)
{
    assert((bank == PAL0 || bank == PAL2) && mode == CPU);
    memcpy(cram + 16 * bank, src, 32);
}
static void PAL_setColors(int slot, const u16 *src, int count, int mode)
{
    assert(slot == 15 && count == 1 && mode == DMA_QUEUE);
    cram[slot] = *src;
    transfers += 2;
}
static void VDP_loadTileData(const u32 *src, u16 dest, u16 count, int mode)
{
    if (mode == DMA_QUEUE)
    {
        assert(dest >= TILE_USER_INDEX + loaded && dest + count <= TILE_USER_INDEX + 720);
        phoneStart = dest - TILE_USER_INDEX;
        memcpy(tiles[phoneStart], src, count * 32);
        transfers += count * 32;
        return;
    }
    assert(mode == DMA && dest == TILE_USER_INDEX + loaded && loaded + count <= 720);
    memcpy(tiles[loaded], src, count * 32);
    loaded += count;
}
static void VDP_setTileMapDataRectEx(int plane, const u16 *src, u16 base,
                                     int x, int y, int w, int h, int pitch, int mode)
{
    assert(x + w <= 40 && y + h <= 18 && pitch == w);
    if (mode == DMA_QUEUE && (transfers || plane == BG_A))
    {
        assert(plane == BG_A || plane == BG_B);
        transfers += 2*w*h;
        for (int j = y; j < y+h; ++j)
            for (int i = x; i < x+w; ++i)
            {
                u16 cell = base + *src++;
                unsigned index = (cell & 2047) - TILE_USER_INDEX;
                assert(!cell || (!(cell & ~0x47ff) && (index < loaded || (index >= phoneStart && index < 720))));
                (plane == BG_A ? overlay : cells)[j][i] = cell;
            }
        return;
    }
    assert(plane == BG_B);
    if (mode == DMA_QUEUE)
    {
        if (timed)
        {
            assert(x == 15 && y == 5 && w == 14 && h == 11 && stages < 2);
            maps[stages++] = vtimer + 1;
        }
        else
        {
            assert(base == TILE_USER_INDEX && 3936 + 2*w*h <= 4096);
            maxBytes = max(maxBytes, 2*w*h);
            ++updates;
        }
    }
    else assert(mode == CPU && !base);
    for (int j = y; j < y+h; ++j)
        for (int i = x; i < x+w; ++i)
        {
            u16 cell = base + *src++;
            assert(!(cell & ~0x47ff) && (unsigned)((cell & 2047)-TILE_USER_INDEX) < loaded);
            cells[j][i] = cell;
        }
}
#define VDP_setTileMapDataRect(p,s,...) VDP_setTileMapDataRectEx(p,s,0,__VA_ARGS__)
#define CUES_TEST
#include "cues.c"
#include "streets.c"
PanelBatch panelBatch;
void audioTick(void) {}
void audioPlay(Music track) {}
void effectsPlay(Effect cue)
{
    if (cue == SFX_RING) ++rings;
    if (cue == SFX_BLAST) { ++blasts; blastFrame = vtimer + 1; }
}
void panelInit(u16 tile, u16 rows) { assert(tile == TILE_USER_INDEX+720 && rows == 10); ++panels; }
u16 padRead(void) { return vtimer < 3 || vtimer == skip ? PAD_A : 0; }
u16 nextFrame(void) { assert(timed || (transfers && transfers <= 4096)); ++vtimer; return padRead(); }

static u16 sample(int x, int y)
{
    u16 cell = overlay[y/8][x/8];
    for (int layer = 0; layer < 2; ++layer, cell = cells[y/8][x/8])
    {
        if (!cell) continue;
        u16 word = tiles[(cell & 2047)-TILE_USER_INDEX][2*(y%8)+(x%8)/4];
        unsigned slot = (word >> (12-4*(x%4))) & 15;
        if (slot) return cram[(cell >> 13)*16 + slot];
    }
    return 0;
}

static void telephone(void)
{
    static u16 room[144][320], original[18][40], colors[48];
    u8 rgb[768];
    loaded = rings = panels = 0;
    travelScene(LONDON_ROOM);
    assert(loaded && !active && current == MUSIC_HOTEL);
    memcpy(original, cells, sizeof cells);
    memcpy(colors, cram, sizeof cram);
    for (int y = 0; y < 144; ++y)
        for (int x = 0; x < 320; ++x) room[y][x] = sample(x, y);
    gfxShow(173, GFX_NO_REFRESH | GFX_ONE_STEP | GFX_BLEND_UP, 0, -1, -1);
    blanks = 0;
    for (int pass = 0; pass < 4; ++pass)
    {
        int call = !(pass & 1);
        gfxShow(call ? 175 : 173, GFX_NO_REFRESH | GFX_ONE_STEP, 0, -1, -1);
        gfxGetColorTableFromReg(rgb);
        transfers = 0;
        streetIllustration(call ? 175 : 173);
        assert(transfers && transfers <= 4096);
        for (int y = 0; y < 144; ++y)
            for (int x = 0; x < 320; ++x)
            {
                u16 expected = room[y][x];
                if (call && x >= 120 && x < 200 && y >= 40 && y < 104)
                {
                    u8 index = ((u8 *)l_wrp->p_BitMap)[y*320+x];
                    expected = 0;
                    for (int i = 0; i < 3; ++i)
                        expected |= ((rgb[3*index+i]*7+127)/255) << (1+4*i);
                }
                assert(sample(x, y) == expected);
            }
        if (!call)
        {
            assert(!memcmp(original, cells, sizeof cells) && !memcmp(colors, cram, sizeof cram));
            for (int y = 0; y < 18; ++y)
                for (int x = 0; x < 40; ++x) assert(!overlay[y][x]);
            travelScene(LONDON_ROOM);
        }
        assert(!blanks && panels == 1 && !rings && current == MUSIC_HOTEL);
    }
    transfers = 0;
    streetStop();
}

// Convert the live backdrop's RGB table to the closest nontransparent
// Genesis color in each bank, following convert_art.py's distance metric.
static u8 lookup[2][256];
static void colors(void)
{
    u8 rgb[768];
    gfxGetColorTable(gfxGetPicture(active->picture)->us_CollId, rgb);
    for (int i = 0; i < 256; ++i)
        for (int bank = 0; bank < 2; ++bank)
        {
            int r = (rgb[i*3] * 7 + 127) / 255;
            int g = (rgb[i*3+1] * 7 + 127) / 255;
            int b = (rgb[i*3+2] * 7 + 127) / 255;
            int best = 1000;
            lookup[bank][i] = 0;
            // PUB, PARKING and DART do not key out color zero.
            int opaque = active->picture == 140 || active->picture == 170 ||
                         active->picture == 176 || active->picture == 221;
            if ((!i && !opaque) || !(r | g | b)) continue;
            for (int j = 1; j < 16; ++j)
            {
                u16 c = active->data[bank*16+j];
                if (!c) continue;
                int dr = r - ((c >> 1) & 7), dg = g - ((c >> 5) & 7), db = b - ((c >> 9) & 7);
                int error = 3*dr*dr + 4*dg*dg + 2*db*db;
                if (error < best) { best = error; lookup[bank][i] = j; }
            }
        }
}

static void pixels(void)
{
    // Include unchanged pixels around unaligned frames. The palette bank
    // must stay fixed on each tile even when adjacent pixels change.
    static u8 bank[18][40];
    for (int y = Handler.destY & ~7; y < min(140, (Handler.destY + Handler.height + 7) & ~7); ++y)
        for (int x = Handler.destX & ~7; x < ((Handler.destX + Handler.width + 7) & ~7); ++x)
        {
            u16 cell = cells[y/8][x/8];
            if (!updates) bank[y/8][x/8] = cell >> 14;
            assert((cell >> 14) == bank[y/8][x/8]);
            u16 word = tiles[(cell & 2047)-TILE_USER_INDEX][2*(y%8)+(x%8)/4];
            u8 index = ((u8 *)l_wrp->p_BitMap)[y*320+x];
            assert(((word >> (12-4*(x%4))) & 15) == lookup[cell >> 14][index]);
        }
}

// E2 tests

static uint32_t animations(void)
{
    assert(bProfidisk && !GamePlayMode);
    for (int hz = 50; hz <= 60; hz += 10)
    {
        IS_PAL_SYSTEM = hz == 50;
        unsigned scenes = 0, poses = 0;
        for (u16 i = 0; i < LONDON_COUNT; ++i)
        {
            const LondonLocation *loc = londonLocation(i);
            loaded = updates = 0;
            vtimer = 65530; // cross the 16-bit VBlank counter boundary
            int drawn = streetDraw(i);
            if (!loc->picture) { assert(!active); continue; }
            assert(drawn && loaded);
            for (int col = 0; col < 40; ++col)
                for (int k = 8; k < 16; ++k)
                    assert(!tiles[(cells[17][col] & 2047)-TILE_USER_INDEX][k]);
            NODE *node = GetNthNode(film->loc_names, i);
            PlayAnim(NODE_NAME(node), 30000, GFX_NO_REFRESH | GFX_ONE_STEP);
            assert(!!active == !!*Handler.RunningAnimID);
            if (!active) continue;
            ++scenes;
            assert(active->animation == Handler.AnimCollection && active->frames == Handler.frameCount);
            poses += active->frames;
            seed = Handler.AnimCollection;
            colors();
            pixels(); // unanimated gfxShow before the first tick
            unsigned ticks = 0, draws = 0;
            for (unsigned frame = 1; draws < 2*Handler.frameCount-1; ++frame, ++vtimer)
            {
                assert(frame < 1000);
                while (ticks < frame * INP_TICKS_PER_SECOND / hz)
                {
                    if (Handler.WaitCounter == 1) ++draws;
                    animator();
                    ++ticks;
                }
                if (frame == 18 || frame == 19 || frame == 20) continue; // panel uploads
                unsigned prev = updates;
                streetAnimate();
                assert(updates == draws);
                if (updates != prev) pixels();
            }
            streetStop();
            assert(!active);
        }
        assert(scenes == 38 && poses == 207);
        telephone();
        pictures(hz);
        printf("Animations: %d Hz, %u locations, %u poses, %u bytes max per update; telephone and restore OK\n",
               hz, scenes, poses, maxBytes);
    }
    return SCENE_THE_END;
}
'''


if __name__ == '__main__':
    inc = pc.ROOT / 'build/genesis/project/inc'
    pc.BUILD = pc.BUILD / 'animations'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    (pc.BUILD / 'genesis.h').write_text('/* SGDK stubs in probe.c */\n')
    source = pc.BUILD / 'probe.c'
    source.write_text(PROBE.replace('// E2 tests', (pc.HERE / 'pictures.c').read_text()))
    src = pc.ROOT / 'genesis/src'
    pc.build(source, (src / 'london.c', '-I', src, '-I', inc, '-I', pc.BUILD))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(pc.BUILD),
               XDG_DATA_HOME=str(pc.BUILD), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software')
    run = subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=subprocess.PIPE,
                         check=True, timeout=60)
    results = [line for line in run.stdout.splitlines() if line.startswith((b'Animations: ', b'E2: ', b'Jaguar: '))]
    if len(results) != 9:
        raise RuntimeError('incomplete desktop animation run')
    print(b'\n'.join(results).decode())
