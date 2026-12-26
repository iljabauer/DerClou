#!/usr/bin/env python3
"""Verify linked spotlight paths and play two police inquiries twice in GX."""
import argparse
from pathlib import Path
import struct
import subprocess

import beams_ui as beam
from longplay import console, gx, taps


def fixtures():
    rom = gx.ROM.read_bytes()
    addresses = {}
    reports = []
    for line in gx.SYMBOLS.read_text().splitlines():
        fields = line.split()
        if len(fields) != 3:
            continue
        name = fields[2].split('.')[0]
        if name in ('spots', 'points', 'defs', 'floors'):
            addresses[name] = int(fields[0], 16)
        if name == 'report' and fields[1].lower() == 'b':
            reports.append(int(fields[0], 16) & 65535)
    # SGDK aligns structs to two bytes. Decode the actual big-endian
    # descriptors and follow the offsets into the two ROM tables.
    actual = []
    for i in range(28):
        building, floor, start, count = struct.unpack_from('>I12xB9xBB', rom, addresses['defs'] + 28*i)
        for j in range(start, start + count):
            control, first, level, contact, size, seconds, n = struct.unpack_from(
                '>IH5B', rom, addresses['spots'] + 12*j)
            area = struct.unpack_from('>I', rom, addresses['floors'] + 52*(floor + level))[0] if contact else 0
            coords = struct.unpack_from(f'>{2*n}H', rom, addresses['points'] + 4*first)
            actual.append((building, control, area, size, seconds, n, *coords))
    expected, cases = [], {}
    for line in subprocess.check_output([gx.BUILD / 'check-spots', '--trace'], text=True).splitlines():
        key, *fields = line.split()
        if key == 'spot':
            expected.append(tuple(map(int, fields)))
        if key == 'case':
            case = dict(code=fields[2], frames=[], evidence=[])
            cases[int(fields[0]), int(fields[1])] = case
        elif key == 'frame':
            tick, rng, uses, *spots = map(int, fields)
            gx.check(tick == len(case['frames']), 'bad portable tick')
            case['frames'].append((rng, uses, bytes(spots)))
        elif key == 'settled':
            case['rng'] = int(fields[0])
        elif key == 'evidence':
            case['evidence'].append(tuple(map(int, fields[2:])))
    gx.check(len(expected) == 115 and actual == expected, 'linked spot data differs from portable tables')
    gx.check(len(cases) == 4, 'expected both sites with and without masks')
    return cases, reports


def replay(game, building, mask, case, reports):
    tate = building == 509106
    end = 77 if tate else 327
    gx.check(len(case['frames']) == end + 1, 'missing portable tick')
    world = game.symbols['world']
    # SGDK Job.plan (building and live RNG), Matt's electronics practice,
    # then Job.spotTouches[4] and spotPhase[]. Use only the active slots.
    game.symbols.update(building=world+792, rng=world+832, uses=world+1949+4, spots=world+1978)

    def word(name):
        return int.from_bytes(gx.ram_bytes(game, name, 4), 'big')

    def check_frame(tick, preview=False):
        rng, uses, expected = case['frames'][tick]
        data = gx.ram_bytes(game, 'spots', len(expected)+2)
        actual = (word('rng'), gx.ram_bytes(game, 'uses', 1)[0], data[:2]+data[4:])
        want = (0, 0, expected) if preview else (rng, uses, expected)
        gx.check(game.ticks() == tick and actual == want,
                 f'{building} tick {tick}, preview {preview}: got {game.ticks()} {actual}, expected {want}')

    # Synthetic post-kiosk checkpoint: Justin, Fiat, full building knowledge,
    # battery, electronics kit and optional mask. Pad input from here on.
    gx.enter(game, case['code'])
    taps(game, 'ALSA4S' if tate else 'AL2SA4S')
    gx.check(word('building') == building, 'wrong target')
    before = gx.campaign(game)
    (beam.tate if tate else beam.tussaud)(game)
    check_frame(end-1, True)
    game.tap('start', wait=45)
    check_frame(0, True)
    seeks = (('z', 76), ('x', 70), ('left', 69), ('left', 68), ('right', 69)) if tate else (
        ('z', 326), ('x', 311), ('x', 197), ('left', 196), ('right', 197),
        ('y', 311), ('left', 310), ('right', 311), ('right', 312))
    for key, tick in seeks:
        game.tap(key, wait=170 if key in ('z', 'x', 'left', 'y') else 20)
        check_frame(tick, True)
        if tick == 197:
            beam.snapshot(game, 'Tussaud review off', tick, [])
        elif tick == 311:
            beam.snapshot(game, 'Tussaud review on', tick, beam.TUSSAUD_ON)
    game.tap('start', wait=30)
    gx.check(gx.campaign(game) == before, 'editing, review or confirmation consumed RNG')
    game.tap('a', wait=8)
    check_frame(0)
    # Let the unfinished plans run to their natural terminal tick. Sample
    # after each handler has returned, before the next simulated tick.
    for tick in range(1, end + 1):
        for _ in range(60):
            if game.ticks() >= tick:
                break
            game.frames(1)
        if tick == end:
            # There is only one VBlank between completion and the first
            # police draws. Wait for Crew.result, not a fixed frame offset.
            for _ in range(10):
                if struct.unpack_from('=H', game.ram, game.clock()+16)[0] & 255:
                    break
                game.frames(1)
        else:
            game.frames(6)
        check_frame(tick)
        if tate and tick == 72:
            beam.snapshot(game, 'Tate replay', tick, beam.TATE_HIT)
        elif not tate and tick == 197:
            beam.snapshot(game, 'Tussaud replay off', tick, [])
        elif not tate and tick == 311:
            beam.snapshot(game, 'Tussaud replay on', tick, beam.TUSSAUD_ON)
    game.frames(85)
    gx.check(struct.unpack_from('>I', gx.campaign(game), 886)[0] == case['rng'], 'settlement RNG')
    matches = []
    for addr in reports:
        game.symbols['report'] = addr
        data = gx.ram_bytes(game, 'report', 342)
        if struct.unpack_from('>I8xH8xB', data) == (end // 3, 32, 2):
            matches.append([struct.unpack_from('>7I', data, 198+36*i) for i in range(2)])
            saved = gx.campaign(game)
            gx.check((saved[1195],saved[1234],saved[1267]) == (data[226],data[262],data[25]),
                     'inquiry differs from campaign recognition or raw strike')
            actor = 226 if tate else 262
            gx.check(data[actor:actor+3] == bytes([255,2,int(not tate)]),
                     'photographed actor: recognition, arrest or confession')
    gx.check(matches == [case['evidence']], f'{building} evidence: {matches}')
    print(f"{game.hz} Hz, {building}, mask {mask}, {end} ticks, RNG {case['rng']:08x}, trails {matches[0]}")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--hz', type=int, choices=(50, 60))
    args = parser.parse_args()
    cases, reports = fixtures()
    for hz in [args.hz] if args.hz else (60, 50):
        for (building, mask), case in cases.items():
            with console(args.core, gx.ROM, gx.SYMBOLS, hz) as (game, _):
                replay(game, building, mask, case, reports)
        with console(args.core, gx.ROM, gx.SYMBOLS, hz) as (game, _):
            beam.tower(game)
