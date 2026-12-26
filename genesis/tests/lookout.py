#!/usr/bin/env python3
"""Trigger a false warning, guard alarm and forced flight on a six-button GX pad."""

import argparse
import ctypes as C
from pathlib import Path
import struct

import cartridge as gx
from cartridge import check
from crown import JOB_LOOKOUT, JOB_RNG, addresses, ram
from longplay import Finale, console, taps, world_offset


# V2 Southampton, before watching the Tower. The saved sequence gives Matt
# two false warnings before the guard spots the crew.
LOOKOUT = ('FSMCAB5GSAAAJ2JAAAAAUP4SLSUT4W4XC3L3U4L5L6JJCSPSGTFL6Z2QW3BEDCN659999UEQ'
           'JTEJAGLCJBZCGEYT4A9JUAFEYAWSH9AXAH92ZKG26RUVK5FKCC2TJ7GRHX7B7AUL')


def check_rng(plan, live, *, settled=False):
    job, = struct.unpack('>I', ram(plan.game, plan.world + JOB_RNG, 4))
    saved, = struct.unpack_from('>I', gx.campaign(plan.game), 886)
    expected = live if settled else 0x000008c2
    if settled:
        # tcDoneMafia passes 420 individual minutes plus one scene charge.
        for _ in range(2 * (420 + 1)):
            expected ^= (expected << 13) & 0xffffffff
            expected ^= expected >> 17
            expected ^= (expected << 5) & 0xffffffff
    check((job, saved) == (live, expected),
          f'tick {plan.ticks()}: expected job/campaign RNG {live:08x}/{expected:08x}, '
          f'got {job:08x}/{saved:08x}')


def hud(frame, font, column, row, text):
    # panel.c uses eight-pixel cells and doubles the leading MENU.FNT stroke.
    pixels = memoryview(frame).cast('H' if len(frame) == 320 * 224 * 2 else 'I')
    for y in range(7):
        x = (160 + row * 8 + y) * 320 + column * 8
        masks = [font[(ord(ch) - 32) * 7 + y] for ch in text]
        expected = [bool(m & bit) for m in masks for bit in (0, 16, 16, 8, 4, 2, 1, 0)]
        check([p != pixels[x] for p in pixels[x:x+len(expected)]] == expected,
              f'expected {text!r} in HUD row {row}')


def encouragement(game, title, world, glyphs):
    gx.enter(game, LOOKOUT)
    plan = Finale(game, world, False)
    plan.wait(90)
    check_rng(plan, 0)
    # Campaign.contacts.people[4] is Herbert Briggs (9805); Known is
    # the byte after his two-byte capability.
    check(gx.campaign(game)[296] == 120, 'unexpected initial Briggs sympathy')
    taps(game, 'S2AU')
    paused = plan.ticks()
    sequence = ram(game, world + JOB_RNG, 4)
    game.frames(game.hz)
    check(plan.ticks() == paused, 'clock advanced in radio menu')
    check(ram(game, world + JOB_RNG, 4) == sequence, 'radio menu consumed gameplay draws')
    hud(game.screen(), glyphs, 1, 1, 'Funken an alle')
    taps(game, 'B', wait=25)
    check(ram(game, plan.clock + 10, 2) == bytes(2), 'cancel sent a radio call')
    game.tap('up', 'down', 'a', 'up', 'right', wait=20)
    frame = game.screen()
    hud(frame, glyphs, 1, 1, 'Funken an Herbert Briggs')
    hud(frame, glyphs, 3, 4, 'Du arbeitest ja schon wie Gludo!')
    game.tap('down', 'down', 'a', wait=20)
    check(plan.ticks() < 15 and ram(game, plan.clock + 8, 4) == bytes([0, 0, 0, 2]),
          'expected two early calls without an alarm')
    hud(game.screen(), glyphs, 1, 7, 'Stimmung  158')
    game.frames(5 * game.hz)
    hud(game.screen(), glyphs, 1, 7, 'Stimmung  140')
    check(gx.campaign(game)[296] == 120, 'committed radio effects before settlement')
    game.frames(300, 'c')
    check(plan.ticks() == 91 and gx.campaign(game)[296] == 96, 'missing Gludo penalty')
    check_rng(plan, 0xec0bbbde, settled=True)
    taps(game, 'A15')
    before = gx.campaign(game)
    code = gx.password(game)
    taps(game, 'B')
    gx.enter(game, code)
    gx.same_campaign(before, gx.campaign(game), 'radio restore')
    check(gx.campaign(game)[864] == 4 and gx.campaign(game)[296] == 96, 'lost radio penalty')
    taps(game, 'B')
    check(game.screen() == title, 'radio route did not return to title')
    print(f'{game.hz} Hz: manual radio pause, cancel, two calls, mood 158 to 140, Briggs 120 to 96 OK')


def run(core, rom, symbols, hz):
    font, = addresses(symbols, 'speech_font')
    glyphs = rom.read_bytes()[font:font + 98 * 7]
    alarm, = addresses(symbols, 'pcm_ALARM')
    pending, = addresses(symbols, 'pending')
    with console(core, rom, symbols, hz) as (game, title):
        encouragement(game, title, world_offset(symbols), glyphs)
        gx.enter(game, LOOKOUT)
        world = world_offset(symbols)
        plan = Finale(game, world, False)
        plan.wait(180)
        taps(game, 'CAB')  # leave on an empty partner track
        plan = Finale(game, world, False)
        taps(game, 'SA3Z')  # resume on Briggs, cycle through the crew to Matt
        plan.expect(180)
        taps(game, 'B')
        plan.expect(0)
        taps(game, 'CYA')  # explicitly discard before recording the next plan
        plan = Finale(game, world, False)
        # Briggs waits too, changing the order of the lookout draws on this seed.
        plan.wait(2250)
        taps(game, 'CA')
        plan.wait(1620)
        check_rng(plan, 0)
        game.tap('start', 'start', 'a', wait=20)

        def advance(tick):
            for _ in range(1500):
                if plan.ticks() >= tick:
                    break
                game.frames(4, 'c')
            check(tick <= plan.ticks() < tick + 9, f'wanted {tick}, got {plan.ticks()}')
            game.frames(8)  # let the queued HUD reach the screen
            return game.screen()

        # Matt now rolls recovery and lookout before Briggs rolls recovery.
        # Approach at 32x, then sample the exact warning tick at normal speed.
        for count, tick, rng, deviation, mood in ((1, 620, 0x3ab07048, 25, 158),
                                                 (2, 2060, 0xe4b01bf1, 101, 132)):
            before = advance(tick - 12)
            hud(before, glyphs, 11, 0, 'Herbert Briggs')
            hud(before, glyphs, 1, 7, f'Stimmung  {mood}')
            for _ in range(6 * hz):
                if plan.ticks() >= tick:
                    break
                game.frames(1)
            check(plan.ticks() == tick, f'missed lookout warning: tick {plan.ticks()}')
            check_rng(plan, rng)
            check(struct.unpack('>IH', ram(game, world + JOB_LOOKOUT, 6)) == (deviation, count),
                  f'expected {count} false warnings by tick {tick}')
            warning = advance(tick + 30)
            hud(warning, glyphs, 3, 2, 'Achtung, Leute! Ich glaube,')
            hud(warning, glyphs, 3, 3, 'hier stimmt etwas nicht!')
            hud(warning, glyphs, 1, 4, 'Matt Stuvysunt')
            check(ram(game, plan.clock + 4, 6) == bytes(6), 'false warning dispatched police')
        hud(warning, glyphs, 1, 7, 'Stimmung  93')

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
        check_rng(plan, 0xab98cc84)
        check(gx.campaign(game)[864] == 3, 'settled before confirmation')
        game.tap('a', wait=90)
        check_rng(plan, 0xab98cc84, settled=True)
        check(gx.campaign(game)[864] == 4, 'missing Starford handoff')
        print(f'{hz} Hz: resumed review, discard, Matt warnings at 620/2060, mood 158 to 93, '
              'siren, emergency flight at 2175 and Starford OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
