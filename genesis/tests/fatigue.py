#!/usr/bin/env python3
"""GX boundary test: seed Matt's exhaustion in work RAM during a Tower replay."""

import argparse
import struct
import sys

import cartridge as gx
from cartridge import check
from crown import JOB_HEALTH, addresses, ram
from longplay import Finale, console, world_offset
from lookout import LOOKOUT, check_rng, hud


def run(hz):
    font, = addresses(gx.SYMBOLS, 'speech_font')
    glyphs = gx.ROM.read_bytes()[font:font + 98 * 7]
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        gx.enter(game, LOOKOUT)
        world = world_offset(gx.SYMBOLS)
        plan = Finale(game, world, False)
        plan.route('L11', 11)
        plan.wait(540)
        check_rng(plan, 0)
        game.tap('start', 'start', wait=30)
        game.tap('a', wait=8)
        for _ in range(hz):
            if plan.ticks():
                break
            game.frames(1)
        matt = world + 4

        def state():
            return struct.unpack('>II4xHH8xBB', ram(game, matt + 16, 26))

        # Matt's condition (220) makes the exertion increment zero. Seed
        # only exhaustion; recovery and the lookout use the live V2 sequence.
        walk, wait, x, y, guard, fatigue = state()
        check(walk == plan.ticks() == 1 and not (wait or guard or fatigue), f'unexpected start: {state()}')
        # Job.fatigue is a seven-byte CrewFatigue immediately before health.
        condition = world + JOB_HEALTH - 7
        check(ram(game, world + JOB_HEALTH, 2)[0] == 210, 'unexpected starting health')
        check(game.ram[condition ^ (sys.byteorder == 'little')] == 220, 'unexpected starting condition')
        check_rng(plan, 0x2211418e)
        # GX exposes native-endian words; leave the guard state untouched.
        game.ram[(matt + 41) ^ (sys.byteorder == 'little')] = 241
        for _ in range(hz):
            if plan.ticks() >= 2:
                break
            game.frames(1)
        # Recovery, then both lookout rolls before another step is possible.
        check(plan.ticks() == 2 and state() == (1, 1, x, y, 0, 219), f'forced rest: {state()}')
        check_rng(plan, 0xc4bfbf74)
        for _ in range(24):
            game.frames(1, 'c')
            if plan.ticks() >= walk + 3:
                break
        steps, rests, left, top, guard, fatigue = state()
        # Draw two rolls 1 of 4: recover 220 / 10 instead of the minimum 10.
        check(rests == 1 and steps == plan.ticks() - 1 and walk < steps <= 11
              and (left, top) == (x - 2 * (steps - walk), y) and not guard and fatigue == 219,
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
        game.frames(600, 'c')
        check(plan.ticks() == 553 and state() == (11, 541, 22, 232, 0, 0),
              f'unexpected finish: {state()} at {plan.ticks()}')
        check_rng(plan, 0xa1a6db12, settled=True)
        print(f'{hz} Hz: forced exhaustion, warning, resumed walk and recovery OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
