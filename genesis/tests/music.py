#!/usr/bin/env python3
"""Compare packed Genesis scores to one loop of the desktop HSC/OPL player.

Run python3 -B genesis/tests/music.py [SABIEN SOUTH ...]. No ROM build needed.
Ticks are relative to the first processed row; the desktop mixer primes one
buffer before that row. Compare the host-compiled audio.c driver's PAL and
NTSC pitch/key writes, releases, patch levels, PSG tones and drum accents.
See MUSIC.md for per-score results and music_gx.py for linked playback.
"""

import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis/music_compare'
sys.path.insert(0, str(ROOT / 'tools/genesis'))
import convert_music as music
import convert_effects

# Expected parts: three chord voices, lead, secondary,
# bass, FM3 second pair. Never derive the expected coverage from the packer.
VOICES = {
    'TITLE': '0123456', 'BAR1': '0123456', 'BAR2': '0123456',
    'BRUCH1': '0123465', 'BRUCH2': '0123564', 'CARS': '0123456',
    'DEALER': '235610-', 'END': '0125634', 'FAHNDUNG': '0123465',
    'FAILED': '0123456', 'FINAL': '0126354', 'GLUDO': '234510-',
    'HOTEL': '3450621', 'INVEST': '1235604', 'MALOYA': '2346-5-',
    'OK': '0123456', 'PARKER': '0123485', 'SABIEN': '3450621',
    'SHOP': '0123456', 'SOUTH': '0125634', 'STREET1': '23-410-',
    'STREET2': '23-410-', 'STREET3': '0123456',
    'SND21': '0124563', 'SND22': '235610-', 'SND23': '3452160',
    'SND24': '012-43-', 'SND25': '0123456', 'SND26': '0124563',
    'SND27': '1542308', 'SND28': '0124563',
}
PERCUSSION = {'DEALER': ('7', '48'), 'GLUDO': ('67', '8'), 'MALOYA': ('7', '018'),
              'SND22': ('7', '48'), 'SND24': ('57', '68')}
KEYS = (0, 1, 2, 4, 6, 5, 2)
LEVELS = (18, 18, 18, 13, 19, 12, 19)


def build_desktop(directory):
    src = ROOT / 'src'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I', src,
                    Path(__file__).resolve().with_suffix('.c'), src / 'sound/fmopl.c',
                    '-lm', '-o', 'desktop'], cwd=directory, check=True)


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    build_desktop(BUILD)
    (BUILD / 'genesis.h').write_text('/* SGDK stubs in music_driver.c */\n')
    with (BUILD / 'effects_data.h').open('w', encoding='ascii') as out:
        convert_effects.generate(out)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I', BUILD,
                    Path(__file__).resolve().with_name('pcm_driver.c'), '-o', 'pcm'],
                   cwd=BUILD, check=True)
    subprocess.run([BUILD / 'pcm'], cwd=BUILD, check=True)
    with (BUILD / 'music.h').open('w', encoding='ascii') as out:
        music.generate(out)
        out.write('static const struct { Music track; unsigned size; } testTracks[] = {\n')
        for name in music.CHANNELS:
            out.write(f'    {{MUSIC_{music.DEMO.get(name, name)}, sizeof(score_{name})}},\n')
        out.write('};\n')
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I', BUILD,
                    Path(__file__).resolve().with_name('music_driver.c'), '-o', 'driver'],
                   cwd=BUILD, check=True)


def desktop(name):
    log = BUILD / f'{name}.txt'
    with log.open('wb') as out:
        subprocess.run([BUILD / 'desktop', music.SOUNDS / f'{name}.BK'], cwd=BUILD,
                       stdout=out, check=True)
    header, *rows, reset, repeat = log.read_text().splitlines()
    samples, hz, clock, *frequencies = map(int, header.split())
    if tuple(frequencies) != music.OPL_NOTES:
        raise AssertionError('OPL pitch table differs from desktop')
    origin = int(rows[0].split()[0])
    loop = int(repeat.split()[1]) - origin
    events = {}
    for row in rows:
        tick, pattern, line, *data = map(int, row.split())
        parts = {str(c): data[c*8:c*8+8] for c in range(9)}
        harmony, drums = '', PERCUSSION.get(name, ('7', '8'))
        if name in ('PARKER', 'SND27'):
            harmony, drums = '67', ('', '')
        if name == 'TITLE' and pattern == 0 and line < 42:
            harmony, drums = '7', ('', '8')
        mapped = VOICES[name] + harmony + ''.join(drums)
        for c, (note, *_) in parts.items():
            if (note == -1 or 0 < note < 127) and mapped.count(c) != 1:
                raise AssertionError(f'{name}: missing or repeated OPL channel {c} at {tick}')
        events[tick - origin] = parts, harmony, drums
    events[int(reset.split()[1]) - origin] = {}, '', ('', '')
    return loop, events, samples / hz, clock


def cartridge(name, hz, frames_per_tick):
    index = tuple(music.CHANNELS).index(name)
    result = subprocess.run([BUILD / 'driver', str(index), str(hz)], cwd=BUILD,
                            stdout=subprocess.PIPE, text=True, check=True)
    header, *rows, repeat = [list(map(int, row.split())) for row in result.stdout.splitlines()]
    if repeat[2:] != header[2:] + rows[0][2:]:
        raise AssertionError(f'{name}: repeat does not restore patches and first row')
    events = {}
    for tick, frame, *data, hits in rows + [repeat]:
        if abs(frame - tick * frames_per_tick) > 0.55:
            raise AssertionError(f'{name} {hz} Hz: tick {tick} played at frame {frame}')
        if tick in events or len(data) % 3:
            raise AssertionError(f'{name}: malformed register trace at {tick}')
        events[tick] = hits, list(zip(data[::3], data[1::3], data[2::3]))
    del events[repeat[0]]
    return repeat[:2], events, list(zip(header[2::3], header[3::3], header[4::3]))


def ym_writes(name, parts, opl, master, regs, gates):
    writes = []
    for i, (key, c) in enumerate(zip(KEYS, VOICES[name])):
        if parts and c == '-':
            continue
        port, channel = divmod(key, 4)
        if parts:
            note, block, number, car, mod, ctl, mtl, fb = parts[c]
            slot = channel + (4 if i == 6 else 0)
            attenuation = 2 if name == 'STREET3' and c in '012' else LEVELS[i]
            for reg, value in ((0x30, mod), (0x38, car), (0x48, ctl + attenuation)):
                if regs[port, reg + slot] != value:
                    raise AssertionError(f'OPL {c}: multiplier/level {reg:x} expected {value}, '
                                         f'got {regs[port, reg + slot]}')
            if not fb & 1 and regs[port, 0x40 + slot] != mtl + 8:
                raise AssertionError(f'OPL {c}: modulator level mismatch')
            if regs[port, 0xb0 + channel] & 7 != 4:
                raise AssertionError('expected two independent pairs')
        else:
            note = 127
        mask = 0xc0 if i == 6 else 0x30
        if note > 0:
            gates[key] &= ~mask
            writes.append((0, 0x28, key | gates[key]))
        if note == -1 or 0 < note < 127:
            pitch = opl / 72 * number * 2 ** (block - 20)
            step = master / 7 / 144 * 2 ** (block - 21)
            word = (block << 11) | round(pitch / step)
            for reg in {2: (0xa9, 0xaa), 6: (0xa8, 0xa2)}.get(i, (0xa0 + channel,)):
                writes.append((port, reg + 4, word >> 8))
                writes.append((port, reg, word & 255))
            if note != -1:  # no key change during a slide
                gates[key] |= mask
                writes.append((0, 0x28, key | gates[key]))
    return writes


def check_psg(parts, harmony, drums, opl, master, writes, hits):
    expected = 0
    psg = {(port, reg): value for port, reg, value in writes if port >= 2}
    for lane, group in enumerate(drums):
        attacks = [parts[c] for c in group if 0 < parts[c][0] < 127]
        if not attacks:
            continue
        expected |= 1 << lane
        note, _, _, _, _, level, *_ = min(attacks, key=lambda a: a[5])
        accent = min(6, level // 6)
        if lane:
            tone, volume = (380 if note >= 25 else 636), 4 + accent
        else:
            tone, volume = (0 if note >= 49 else 2), 8 + accent
        if (psg.get((2, 3-lane)), psg.get((3, 3-lane))) != (tone, volume):
            raise AssertionError(f'wrong drum pitch/strength on lane {lane}')
    if hits != expected:
        raise AssertionError(f'expected percussion mask {expected}, got {hits}')
    for i, c in enumerate(harmony, 1):
        note, block, number, multiple, _, level, *_ = parts[c]
        if 0 < note < 127:
            pitch = opl / 72 * number * multiple * 2 ** (block - 20)
            if (psg.get((2, i)), psg.get((3, i))) != (round(master / 480 / pitch), min(14, 9 + level // 6)):
                raise AssertionError(f'wrong PSG harmony on OPL {c}')
        elif note in (127, 128) and psg.get((3, i)) != 15:
            raise AssertionError(f'missing PSG release on OPL {c}')


def compare(name):
    loop, source, interval, opl = desktop(name)
    frames = []
    for hz, master, lines in [(50, 53203424, 313), (60, 53693175, 262)]:
        (ticks, frame), actual, setup = cartridge(name, hz, interval * master / 3420 / lines)
        frames.append(frame)
        if ticks != loop or actual.keys() - source.keys():
            raise AssertionError(f'{name} {hz} Hz: desktop loop {loop}, packed {ticks} or stray row')
        regs = {(p, r): v for p, r, v in setup}
        gates = dict.fromkeys(KEYS, 0)
        for tick, (parts, harmony, drums) in source.items():
            hits, writes = actual.get(tick, (0, []))
            regs.update({(p, r): v for p, r, v in writes})
            ym = [(p, r, v) for p, r, v in writes if r == 0x28 or 0xa0 <= r <= 0xae]
            try:
                expected = ym_writes(name, parts, opl, master, regs, gates)
                if ym != expected:
                    raise AssertionError(f'expected {expected}, got {ym}')
                check_psg(parts, harmony, drums, opl, master, writes, hits)
            except AssertionError as error:
                raise AssertionError(f'{name} {hz} Hz tick {tick}: {error}') from error
    attacks = [(t, c, n + 12 * (mul.bit_length() - 1), number != music.OPL_NOTES[(n-1) % 12])
               for t, (parts, _, _) in source.items() for c, (n, _, number, mul, *_) in parts.items()
               if c in VOICES[name] and 0 < n < 127]
    first = attacks[0][0]
    opening = [n for t, _, n, _ in attacks if t == first]
    slides = sum(p[0] == -1 for parts, _, _ in source.values() for p in parts.values())
    rhythm = [sum(bool(hits & bit) for hits, _ in actual.values()) for bit in (1, 2)]
    extra = sum(0 < parts[c][0] < 127 for parts, harmony, _ in source.values() for c in harmony)
    lead, bass = [sum(c == VOICES[name][i] for _, c, _, _ in attacks) for i in (3, 5)]
    print(f'{name:8} {ticks:4} ticks {loop * interval:7.3f}s, frames 50/60 {frames}, '
          f'first FM {first}: {opening}, FM {len(attacks)} lead/bass {lead}/{bass}, '
          f'PSG {extra} + hat/kick {rhythm}, detuned {sum(a[3] for a in attacks)}, slides {slides}',
          flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cues', nargs='*', type=str.upper)
    args = parser.parse_args()
    scores = sorted(path.stem for path in music.SOUNDS.glob('*.BK'))
    if sorted(music.CHANNELS) != scores or sorted(VOICES) != scores or len(scores) != 31:
        raise AssertionError('arrangement list differs from gamedata/SOUNDS/*.BK')
    if set(args.cues) - set(scores):
        parser.error('unknown cue; use the .BK filename without the extension')
    build()
    for cue in args.cues or scores:
        compare(cue)
