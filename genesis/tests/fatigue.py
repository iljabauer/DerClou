#!/usr/bin/env python3
"""GX boundary test: seed Matt's exhaustion in work RAM during a Tower replay."""

import argparse
import struct

import cartridge as gx
from cartridge import check
from crown import SOUTHAMPTON, addresses, ram
from longplay import Finale, console, world_offset
from lookout import hud


def run(hz):
    font, = addresses(gx.SYMBOLS, 'speech_font')
    glyphs = gx.ROM.read_bytes()[font:font + 98 * 7]
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        gx.enter(game, SOUTHAMPTON)
        world = world_offset(gx.SYMBOLS)
        plan = Finale(game, world, False)
        plan.route('L11', 11)
        plan.wait(540)
        game.tap('start', wait=30)
        matt = world + 4

        def state():
            return struct.unpack('>II4xHH8xBB', ram(game, matt + 16, 26))

        # Matt's normal condition prevents exhaustion on this route. GX
        # exposes native-endian words; the last is guardState:exhaustion.
        walk, wait, x, y, guard, fatigue = state()
        check(walk == plan.ticks() < 11 and not (wait or guard or fatigue), f'unexpected start: {state()}')
        struct.pack_into('=H', game.ram, matt + 40, 241)
        for _ in range(24):
            game.frames(1, 'c')
            if plan.ticks() >= walk + 3:
                break
        steps, rests, left, top, guard, fatigue = state()
        check(rests == 1 and steps == plan.ticks() - 1 and walk < steps <= 11
              and (left, top) == (x - 2 * (steps - walk), y) and not guard and 0 < fatigue <= 231,
              f'expected one rest and resumed walking: {state()} at {plan.ticks()}')
        game.frames(8, 'c')
        frame = game.screen()
        hud(frame, glyphs, 3, 2, 'Uff, ich muss eine Pause machen. Bin')
        hud(frame, glyphs, 3, 3, 'total fertig. Einen Moment, bitte...')
        hud(frame, glyphs, 1, 4, 'Matt Stuvysunt')
        # A pad update can span several VBlanks. Advance beyond the 192
        # simulation ticks covered by the message at 32x.
        for _ in range(150):
            game.frames(8, 'c')
            if plan.ticks() >= 240:
                break
        check(240 <= plan.ticks() < 260, f'unexpected wait at {plan.ticks()}')
        hud(game.screen(), glyphs, 1, 2, 'Blick:')
        check(state() == (11, plan.ticks() - 11, x - 2 * (11 - walk), y, 0, 0),
              f'expected full recovery: {state()}')
        print(f'{hz} Hz: forced exhaustion, warning, resumed walk and recovery OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
