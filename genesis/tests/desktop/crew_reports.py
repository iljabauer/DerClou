#!/usr/bin/env python3
"""Compare five simultaneous Tower reports in German Profi SDL and GX."""

import argparse
import json
import struct
import sys

import compare as pc

sys.path.insert(0, str(pc.HERE.parent))
from cartridge import check
from crown import JOB_LOOKOUT, JOB_RNG, addresses, ram, tower_plan
from longplay import console, gx, world_offset
from lookout import LOOKOUT, held_frame, hud, locked


# At the start of tick 2 both actors are too tired to walk. D3 and SDL
# interleave recovery and lookout draws by slot. Watchdog deviation
# draws use [6,10) in SDL and 6 + draw(4) on the cartridge.
SEED = 3034447033
CONTROL = r'''
#define CalcRandomNr originalDraw
#include "random/random.c"
#undef CalcRandomNr
uint32_t CalcRandomNr(uint32_t lo, uint32_t hi)
{
    static const unsigned rolls[][3] = {
        {0,4,1}, {0,255,244}, {0,2500,1}, {6,10,7},
        {0,4,3}, {0,255,254}, {0,10000,1}, {6,10,8}
    };
    static unsigned i;
    if (PD.timer != 2) return originalDraw(lo, hi);
    if (i >= 8 || rolls[i][0] != lo || rolls[i][1] != hi) exit(9);
    printf("controlled %u %u %u\n", lo, hi, rolls[i][2]);
    return rolls[i++][2];
}
'''


def desktop():
    pc.BUILD /= 'warnings'
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    harness = pc.BUILD / 'play.c'
    source = (pc.HERE / 'play.c').read_text()
    harness.write_text(source.replace('plPlayerAction();', '''
        if (PD.timer == 1) Search.Exhaust[0] = Search.Exhaust[1] = 241;
        plPlayerAction();''') + CONTROL)
    pc.build(harness)
    job = next(j for j in json.loads(pc.REFERENCE.read_text())['jobs'] if j['building'] == pc.TOWER)
    for actor in job['actors'][:2]:
        actor['actions'] = [[1, 3, 1], [1, 3, 2]]
    rows = pc.run(job, 1)
    check(rows['message'] == ['2 PLAYER_UTW_EXHAUST 0', '2 PLAYER_WATCHDOG 0',
                              '2 PLAYER_BAD_PLANING 0', '2 PLAYER_UTW_EXHAUST 1',
                              '2 PLAYER_WATCHDOG 1'], str(rows['message']))
    check(rows['ticks'] == [[8]] and rows['warnings'] == [[2, 6]] and rows['terminal'] == [[0]],
          f'unexpected SDL result {rows}')
    print('Profi SDL: two rests, two lookout calls, one bad plan at tick 2; escape at 8')
    return rows


def play(hz, rows):
    font, = addresses(gx.SYMBOLS, 'speech_font')
    glyphs = gx.ROM.read_bytes()[font:font + 98 * 7]
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        gx.enter(game, LOOKOUT)
        world = world_offset(gx.SYMBOLS)
        plan = tower_plan(game, world)
        plan.route('L3R3', 6)
        plan.route('CA', 0)
        plan.route('L3R3', 6)
        game.tap('start', 'start', 'a', wait=30)
        check(plan.ticks() == 1, 'expected first step before exhaustion')
        # Only inject the boundary conditions, never the events or results.
        for i in range(2):
            struct.pack_into('=H', game.ram, world + 4 + 42*i + 40, 241)
        struct.pack_into('=HH', game.ram, world + JOB_RNG, SEED >> 16, SEED & 65535)
        frame = locked(plan, glyphs, 2)
        hud(frame, glyphs, 3, 2, 'Achtung, Leute! Ich glaube,')
        hud(frame, glyphs, 1, 4, 'Matt Stuvysunt')
        hud(frame, glyphs, 20, 4, 'Weitere Warnungen:3')
        game.frames(6, 'x+c')
        game.frames(hz, 'c')
        history = held_frame(game)
        check(plan.ticks() == 2 and int.from_bytes(ram(game, world + JOB_RNG, 4), 'big') == 2357890935,
              'wrong draw sequence or history advanced the job')
        labels = dict(PLAYER_UTW_EXHAUST='Pause', PLAYER_WATCHDOG='Warnruf',
                      PLAYER_BAD_PLANING='Planfehler')
        for row, event in enumerate(reversed(rows['message']), 1):
            tick, message, slot = event.split()
            hud(history, glyphs, 1, row, tick)
            hud(history, glyphs, 12, row, ('Matt Stuvysunt', 'Herbert Briggs')[int(slot)])
            hud(history, glyphs, 30, row, labels[message])
        game.frames(6, 'x+c')
        game.frames(6, 'c')
        hud(held_frame(game), glyphs, 3, 5, ' loslassen: x1')
        game.frames(6)
        game.frames(60, 'c')
        check(plan.ticks() == rows['ticks'][0][0], 'wrong terminal tick')
        deviation, count = struct.unpack('>IH', ram(game, world + JOB_LOOKOUT, 6))
        check([count, deviation] == rows['warnings'][0], 'wrong deviation')
        check(ram(game, plan.clock + 4, 8) == bytes(8), 'unexpected alarm or radio call')
        for i in range(2):
            state = struct.unpack('>IIIHH', ram(game, world + 4 + i*42 + 16, 16))
            check(list(state) == rows['times'][i][1:] + rows['end'][i][-2:], str(state))
        print(f'{hz} Hz GX: five SDL messages in order, frozen history, deviation {deviation}, '
              f'escape at tick {plan.ticks()}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--desktop-only', action='store_true')
    args = parser.parse_args()
    reference = desktop()
    if not args.desktop_only:
        for rate in (50, 60):
            play(rate, reference)
