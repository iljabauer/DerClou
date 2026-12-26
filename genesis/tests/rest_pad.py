#!/usr/bin/env python3
"""Trigger a natural forced rest via a six-button pad from New Game in GX."""
import argparse
import struct

import cartridge as gx
from cartridge import check
from kiosk_ui import Kiosk, hud_font
from longplay import console, taps, world_offset
from lookout import held_frame, hud, locked


def run(hz):
    glyphs = hud_font(gx.ROM, gx.SYMBOLS)
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        # alternate.badge: take the badge and Danner's loan, accept Briggs,
        # hire Frank Maloya and buy the crowbar. No restore or RAM writes.
        taps(game, 'A9DA4DA4DAD3AUA3DAUA6DAU2A10AU2A7')
        gx.arrival(game, 807, 0x5cddbd88, money=13)
        taps(game, 'A7AYA6BDAD3AD2ADAD3A2BUADAD2A9B')
        gx.arrival(game, 989, 0x2e9c74c0, money=22)
        taps(game, 'A2DAAS')
        plan = Kiosk(game, world_offset(gx.SYMBOLS), glyphs)
        plan.route('CA', 0)
        plan.text(11, 0, 'Frank Maloya')
        # Hold each direction to compress ten steps into one record. Watch
        # preview ticks to tolerate uploads spanning several VBlanks.
        for leg in range(460):
            end = 10 * (leg + 1)
            for _ in range(hz * 3):
                game.frames(1, 'left' if leg % 2 else 'right')
                if plan.ticks() == end:
                    break
            check(plan.ticks() == end, f'blocked at {plan.ticks()} on leg {leg}')
            game.frames(3)
        plan.totals(1, 4600, 0, 0)
        print(f'{hz} Hz: recorded 4600 steps by Frank Maloya', flush=True)
        game.tap('start', 'start', 'a', wait=25)
        exhausted = False
        for _ in range(12000):
            game.frames(1, 'c')
            actor = plan.actor(1)
            walk, rest = struct.unpack_from('>II', actor, 16)
            if walk == 3478 and not rest:
                exhausted = actor[41] == 241
            if rest:
                break
        tick = plan.ticks()
        check(exhausted and (walk, rest, tick) == (3478, 1, 3479),
              f'expected rest: {walk}, {rest}, {tick}, exhaustion {actor[41]}')
        frame = locked(plan, glyphs, tick)
        hud(frame, glyphs, 3, 2, 'Uff, ich muss eine Pause machen. Bin')
        hud(frame, glyphs, 1, 4, 'Frank Maloya')
        game.frames(hz, 'c')
        check(2 <= plan.ticks() - tick <= 3, f'expected normal speed: {plan.ticks()}')
        game.frames(5, 'x+c')
        game.frames(6, 'c')
        log = held_frame(game)
        hud(log, glyphs, 1, 1, str(tick))
        hud(log, glyphs, 12, 1, 'Matt Stuvysunt')
        hud(log, glyphs, 30, 1, 'Planfehler')
        hud(log, glyphs, 1, 2, str(tick))
        hud(log, glyphs, 12, 2, 'Frank Maloya')
        hud(log, glyphs, 30, 2, 'Pause')
        game.frames(6, 'x+c')
        game.frames(6)
        before = plan.ticks()
        game.frames(24, 'c')
        check(plan.ticks() - before > 5, 'release and re-press failed')
        print(f'{hz} Hz: natural rest at tick {tick}, {walk} steps, history, 1x and re-press OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
