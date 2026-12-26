#!/usr/bin/env python3
"""Six-button GX checks of the survey HUD, network and patrol pixels, and Tower pins."""
import argparse
import struct

import cartridge as gx
import crown
from longplay import Finale, console, world_offset

ALARM, POWER, GUARD, BURGLAR = 0xea28, 0x677d, 0xcc5d, 0x677d  # GX RGB565


def atlas(game, title):
    panel, = crown.addresses(gx.SYMBOLS, 'panel')
    font, = crown.addresses(gx.SYMBOLS, 'font')

    def row(y):
        base = struct.unpack_from('=H', game.ram, font & 0xffff)[0]
        start = (panel & 0xffff) + 80 * y
        tiles = struct.unpack_from('=40H', game.ram, start)
        return ''.join(chr(32 + i) if 0 <= i < 95 else '?' for i in
                       ((tile & 2047) - base for tile in tiles)).strip()

    def press(*keys):
        game.tap(*keys, wait=35)
        return game.screen()

    def layer(key, text, color, minimum, guards=None):
        frame = press(key)
        gx.check(row(1).startswith(text), f'{key}: expected {text}, got {row(1)}')
        ink = gx.colors(frame, 0, 0, 320, 160)
        gx.check(ink[color] >= minimum, f'{text}: only {ink[color]} overlay pixels')
        if guards is not None:
            gx.check(ink[GUARD] == 24 * guards, f'{text}: wrong guard pins')
        return frame

    unlocked = gx.unlock(game, title)
    before = gx.campaign(game)
    safe = press('left', 'a')
    first = press('z')
    gx.check(row(2) == 'Teil 1/2' and row(3) == 'Eine Zigarrenkiste' and row(4) == 'Wert $100'
             and row(5).split() == ['Gewicht', '2000', 'Volumen', '4000'], 'missing cigars')
    press('right')
    gx.check(row(2) == 'Teil 2/2' and row(3) == 'Geld' and row(4) == 'Wert $90'
             and row(5).split() == ['Gewicht', '500', 'Volumen', '1000'], 'missing cash')
    gx.check(press('a') == first and press('b') == safe, 'detail wrap or return failed')
    press(*['start'] * 7)  # Villa
    layer('x', 'Alarmnetz   Verbindungen 1', ALARM, 250, 2)
    lower = layer('y', 'Wachwege', GUARD, 1400)
    press('c')
    gx.check('2/2' in row(0) and 'Wachwege' not in row(1), 'floor retained the previous layer')
    layer('x', 'Alarmnetz   Verbindungen 5', ALARM, 800, 1)
    upper = layer('y', 'Wachwege', GUARD, 1000)
    gx.check(lower != upper and press('y', 'y') == upper, 'route toggle left stale pixels')
    press('start')  # Kenwood
    power = layer('x', 'Stromnetz   Verbindungen 3', POWER, 1000, 1)
    layer('x', 'Alarmnetz   Verbindungen 15', ALARM, 2000, 1)
    layer('x', 'Alarmnetz   Verbindungen 2', ALARM, 600, 1)
    press('x')
    gx.check(row(1).startswith('Wert') and press('x') == power, 'network cycle or clear failed')
    gx.check(press('b') == unlocked and gx.campaign(game) == before, 'atlas exit changed campaign')
    print(f'{game.hz} Hz: safe contents, Villa floors and guard pins, Kenwood power/alarm pixels passed')


def tower(game):
    # Forced planning remains available without a survey or a Tower watch.
    gx.enter(game, crown.SOUTHAMPTON)
    gx.check(gx.campaign(game)[800:804] == bytes([0, 0, 1, 0]), 'expected unknown Tower')
    world = world_offset(gx.SYMBOLS)
    plan = Finale(game, world, False)

    def pins(upper):
        # Camera origins at the car and the top of the first staircase.
        left, top = (32, 32) if upper else (0, 96)
        frame = game.screen()
        pixels = memoryview(frame).cast('H')
        for i in range(6):
            area, x, y = struct.unpack_from('>I12x2H', crown.ram(game, world + 16 + 42*i, 20))
            gx.check(area == (508042 if upper and i == 0 else 508041), f'unexpected floor {area}')
            if upper and i:
                continue
            start = (y - top + 4) * 320 + x - left + 5
            gx.check(list(pixels[start:start+4]) == [BURGLAR if i < 4 else GUARD] * 4,
                     f'pin {i} missing at {x},{y}, tick {plan.ticks()}')
        if upper:
            gx.check(not gx.colors(frame, 0, 0, 320, 160)[GUARD], 'downstairs guards still visible')

    pins(False)
    plan.wait(495)
    plan.route('L11U4R116U32R15U8R16U35A', 756)
    pins(True)
    plan.wait(180)
    game.tap('start', wait=45)
    gx.check(plan.ticks() == 0, 'review did not rewind to the car')
    pins(False)
    game.tap('start', wait=30)
    gx.check(plan.ticks() == 0, 'confirmation advanced the plan')
    game.tap('a', wait=30)
    gx.check(0 < plan.ticks() < 5, 'Tower did not start replay')
    pins(False)
    for _ in range(1400):
        if plan.ticks() >= 780:
            break
        game.frames(2, 'c')
    game.frames(10)
    gx.check(780 <= plan.ticks() < 936, 'expected replay upstairs')
    pins(True)
    print(f'{game.hz} Hz: Tower editor and playback pins on both floors, '
          f'review at the car, live tick {plan.ticks()}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), required=True)
    parser.add_argument('--tower', action='store_true', help='also play the Tower up the first stairs')
    args = parser.parse_args()
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, args.hz) as (game, title):
        atlas(game, title)
    if args.tower:
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, args.hz) as (game, _):
            tower(game)
