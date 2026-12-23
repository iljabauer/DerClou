#!/usr/bin/env python3
"""Compare SDL's intro sound requests with the cartridge at 50 and 60 Hz."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

import compare as pc


PROBE = r'''
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include <ctype.h>
#include <stdbool.h>
#undef NDEBUG
#include <assert.h>

static uint32_t compareIntro(void);
#define Menu(...) 0
#define PlayStory() compareIntro()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

enum { BELLS = 6, WAVS = 22, EVENTS = BELLS + WAVS };
static struct { int reel, frame; char key[9]; } expected[EVENTS];
static int recorded;

static void record(int reel, int frame, const char *wav)
{
    assert(recorded < EVENTS);
    expected[recorded].reel = reel;
    expected[recorded].frame = frame;
    if (wav)
    {
        assert(!strcmp(wav + 8, ".wav"));
        for (int i = 0; i < 8; ++i) expected[recorded].key[i] = toupper(wav[i]);
    }
    ++recorded;
}

// Decode the real ANIM files, replacing timed waits and audio output.
#define inpWaitFor(...) INP_TIME
#define sndPlayFX(name) record(nfile, nframe, NULL)
#define MXR_SetInput(...) record(nfile, nframe, wavName)
#include "intro/intro.c"
#undef MXR_SetInput
#undef sndPlayFX
#undef inpWaitFor

typedef uint16_t u16;
enum { TILE_USER_INDEX = 16, FONT_LEN = 96, BUTTON_A = 64, BUTTON_B = 16, BUTTON_START = 128 };
static int refresh, currentReel, blanks, played, stopAt, stopped;

static int cueTime(int i)
{
    assert(expected[i].reel == currentReel);
    return (expected[i].frame - 1) * anim_delays[currentReel] * refresh / 60;
}

static void check(const char *key)
{
    assert(!stopped && played < recorded && blanks == cueTime(played));
    assert(!strcmp(expected[played].key, key));
    ++played;
}

#define VOICE_TEST
void voicePlay(const char *key) { check(key); }
void voiceStop(void) { ++stopped; }
void audioInit(void) {}
void audioTick(void) {}
void requirePad(int music) {}
void panelStill(u16 index, u16 tile) {}
#define IS_PAL_SYSTEM (refresh == 50)
#define PAL_setColors(...) (++currentReel, blanks = 0)
#define SYS_doVBlankProcess() (++blanks)
#define JOY_readJoypad(...) (played == stopAt ? BUTTON_B : 0)
#define SND_PCM_startPlay(...) check("")
#define VDP_setEnable(...) ((void)0)
#define VDP_clearPlane(...) ((void)0)
#define VDP_loadTileData(...) ((void)0)
#define VDP_setTileMapDataRect(...) ((void)0)
#define PSG_reset() ((void)0)
#define YM2612_reset() ((void)0)
#define Z80_unloadDriver() ((void)0)
#include "intro.c"

static uint32_t compareIntro(void)
{
    tcIntro();
    assert(recorded == EVENTS);
    int bells = 0, whole = 0;
    for (int i = 0; i < recorded; ++i)
    {
        bells += !expected[i].key[0];
        whole += !strcmp(expected[i].key, "INTRO_11");
    }
    assert(bells == BELLS && whole == 1);
    for (refresh = 50; refresh <= 60; refresh += 10)
    {
        // Skip on the first VBlank after each cue, then replay to completion.
        for (stopAt = 1; stopAt <= EVENTS + 1; ++stopAt)
        {
            currentReel = -1;
            played = stopped = 0;
            playIntro();
            assert(stopped == 1 && played == min(stopAt, EVENTS));
            if (stopAt <= EVENTS)
                assert(blanks == cueTime(played - 1) + 1);
            else
                assert(currentReel == 4 && blanks == reels[4].frames * anim_delays[4] * refresh / 60);
        }
        printf("Intro: %d Hz, %d WAVs, %d bells, %d skips and full exit\n", refresh, WAVS, bells, EVENTS);
    }
    return SCENE_THE_END;
}
'''


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='intro-') as tmp:
        pc.BUILD = Path(tmp)
        subprocess.run([sys.executable, '-B', pc.ROOT / 'tools/genesis/convert_intro.py',
                        pc.BUILD], check=True)
        (pc.BUILD / 'genesis.h').write_text('/* SGDK stubs in probe.c */\n')
        source = pc.BUILD / 'probe.c'
        source.write_text(PROBE)
        pc.build(source, ('-I', pc.ROOT / 'genesis/src', '-I', pc.BUILD))
        env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=tmp,
                   XDG_DATA_HOME=tmp, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                   SDL_RENDER_DRIVER='software')
        result = subprocess.run([pc.BUILD / 'play'], cwd=tmp, env=env, stdout=subprocess.PIPE,
                                check=True, timeout=60)
        rows = [line for line in result.stdout.splitlines() if line.startswith(b'Intro: ')]
        if len(rows) != 2:
            raise RuntimeError('incomplete desktop intro comparison')
        print(b'\n'.join(rows).decode())
