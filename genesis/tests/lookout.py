#!/usr/bin/env python3
"""Trigger a false warning, guard alarm and forced flight on a three-button GX pad."""

import argparse
import ctypes as C
from pathlib import Path
import struct

import cartridge as gx
from cartridge import check
from crown import SOUTHAMPTON, addresses, ram
from longplay import Finale, console, taps, world_offset


def hud(frame, font, column, row, text):
    # panel.c uses eight-pixel cells and doubles the leading MENU.FNT stroke.
    pixels = memoryview(frame).cast('H' if len(frame) == 320 * 224 * 2 else 'I')
    for y in range(7):
        x = (160 + row * 8 + y) * 320 + column * 8
        masks = [font[(ord(ch) - 32) * 7 + y] for ch in text]
        expected = [bool(m & bit) for m in masks for bit in (0, 16, 16, 8, 4, 2, 1, 0)]
        check([p != pixels[x] for p in pixels[x:x+len(expected)]] == expected,
              f'expected {text!r} in HUD row {row}')


def run(core, rom, symbols, hz):
    font, = addresses(symbols, 'speech_font')
    glyphs = rom.read_bytes()[font:font + 98 * 7]
    alarm, = addresses(symbols, 'pcm_ALARM')
    pending, = addresses(symbols, 'pending')
    with console(core, rom, symbols, hz) as (game, _):
        gx.enter(game, SOUTHAMPTON)
        world = world_offset(symbols)
        plan = Finale(game, world, False)
        plan.wait(180)
        taps(game, 'CAB')  # leave on an empty partner track
        plan = Finale(game, world, False)
        # A new session must discard Matt's old plan. Briggs waits too,
        # changing the order of the lookout draws on this seed.
        plan.wait(2250)
        taps(game, 'CA')
        plan.wait(1620)
        game.tap('start', wait=20)

        def advance(tick):
            for _ in range(1500):
                if plan.ticks() >= tick:
                    break
                game.frames(4, 'c')
            check(tick <= plan.ticks() < tick + 9, f'wanted {tick}, got {plan.ticks()}')
            game.frames(8)  # let the queued HUD reach the screen
            return game.screen()

        before = advance(2050)
        hud(before, glyphs, 11, 0, 'Herbert Briggs')
        hud(before, glyphs, 1, 7, 'Stimmung  158')
        warning = advance(2090)
        hud(warning, glyphs, 3, 2, 'Achtung, Leute! Ich glaube,')
        hud(warning, glyphs, 3, 3, 'hier stimmt etwas nicht!')
        hud(warning, glyphs, 1, 4, 'Matt Stuvysunt')
        hud(warning, glyphs, 1, 7, 'Stimmung  121')
        check(ram(game, plan.clock + 4, 6) == bytes(6), 'false warning dispatched police')

        # Also sample the emulator's mixed output while the siren is active.
        audio = bytearray()

        @C.CFUNCTYPE(C.c_size_t, C.c_void_p, C.c_size_t)
        def collect(data, frames):
            audio.extend(C.string_at(data, 4 * frames))
            return frames

        game.core.retro_set_audio_sample_batch(collect)
        hud(advance(2162), glyphs, 20, 1, 'Alarm!')
        start, left = struct.unpack('>IH', ram(game, pending & 65535, 6))
        check(alarm < start < alarm + 4096 and left, 'missing siren request')
        audio.clear()
        flight = advance(2175)
        game.frames(hz // 2, 'c')
        game.core.retro_set_audio_sample_batch(game.callbacks['audio_sample_batch'])
        samples = memoryview(audio).cast('h')
        check(len(samples) > 16000 and min(samples) < -100 and max(samples) > 100,
              'missing mixed audio during alarm')
        hud(flight, glyphs, 1, 2, 'Verliert jetzt nicht die Nerven.')
        hud(flight, glyphs, 1, 5, 'hauen wir ab...')
        state = struct.unpack('>IIH7xB', ram(game, plan.clock, 18))
        check(state == (2175, 720, 0x2021, 1), f'unexpected emergency flight: {state}')
        check(gx.campaign(game)[864] == 3, 'settled before confirmation')
        game.tap('a', wait=90)
        check(gx.campaign(game)[864] == 4, 'missing Starford handoff')
        print(f'{hz} Hz: empty planner on return, Matt warning, mood 158 to 121, '
              'siren, emergency flight at 2175 and Starford OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
