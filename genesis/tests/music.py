#!/usr/bin/env python3
"""Compare packed Genesis scores to one loop of the desktop HSC/OPL player.

Run python3 -B genesis/tests/music.py [SABIEN SOUTH ...]. No ROM build needed.
Ticks are relative to the first processed row; the desktop mixer primes one
buffer before that row. Compare nominal attacks, releases and PSG hit timing.
The six-voice arrangement omits OPL pitch slides and uses different patches.
"""

import argparse
from math import log2
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis/music_compare'
sys.path.insert(0, str(ROOT / 'tools/genesis'))
import convert_music as music

# Preserve the distinctive parts, particularly the burglary bass on OPL 6.
# The remaining cues use the converter's existing choice of six voices.
VOICES = {
    'SABIEN': (3, 4, 5, 0, 6, 2),
    'SOUTH': (0, 1, 2, 5, 6, 3),
    'BRUCH1': (0, 1, 2, 3, 4, 6),
    'BRUCH2': (0, 1, 2, 3, 5, 6),
    'FINAL': (0, 1, 2, 6, 3, 5),
    'END': (0, 1, 2, 5, 6, 3),
}


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    src = ROOT / 'src'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I', src,
                    Path(__file__).resolve().with_suffix('.c'), src / 'sound/fmopl.c',
                    '-lm', '-o', 'desktop'], cwd=BUILD, check=True)


def desktop(name):
    log = BUILD / f'{name}.txt'
    with log.open('wb') as out:
        subprocess.run([BUILD / 'desktop', music.SOUNDS / f'{name}.BK'], cwd=BUILD,
                       stdout=out, check=True)
    header, *rows, reset, repeat = log.read_text().splitlines()
    samples, hz, *frequencies = map(int, header.split())
    if tuple(frequencies) != music.OPL_NOTES:
        raise AssertionError('OPL pitch table differs from desktop')
    origin = int(rows[0].split()[0])
    loop = int(repeat.split()[1]) - origin
    events = {}
    detuning = []
    dropped = 0
    for row in rows:
        tick, pattern, line, *data = map(int, row.split())
        notes, multiples, offsets = data[::3], data[1::3], data[2::3]
        voices = VOICES.get(name, music.CHANNELS[name])
        drums = music.DRUMS.get(name, ((7,), (8,)))
        if name == 'TITLE' and pattern == 0 and line < 42:
            voices, drums = (0, 1, 2, 3, 7, 5), ((), ())
        attacks = {c for c, note in enumerate(notes) if 0 < note < 127}
        hits = sum(1 << i for i, group in enumerate(drums) if attacks.intersection(group))
        dropped += len(attacks.difference(voices, *drums))
        chord = []
        for c in voices:
            if c in attacks:
                # HSC carrier frequency doubles for each octave.
                chord.append(notes[c] + {1: 0, 2: 12, 4: 24, 8: 36}[multiples[c]])
                if offsets[c]:
                    base = frequencies[(notes[c] - 1) % 12]
                    detuning.append(abs(1200 * log2(1 + offsets[c] / base)))
            else:
                # A patch change on the cartridge also releases its old voice.
                chord.append(127 if c is not None and notes[c] in (127, 128) else 0)
        if hits or any(chord):
            events[tick - origin] = (hits, tuple(chord))
    events[int(reset.split()[1]) - origin] = (0, (127,) * 6)
    return loop, events, samples / hz, detuning, dropped


def cartridge(name):
    # Decode the actual byte stream consumed by audio.c, including merged rests.
    stream = iter(music.pack(name))
    tick, events, levels = 0, {}, {}
    while (duration := next(stream)):
        flags = next(stream)
        chord = []
        for i in range(6):
            note = next(stream) if flags & (1 << i) else 0
            if note & 128:
                levels[tick, i] = next(stream)
            chord.append(note & 127)
        if flags >> 6 or any(chord):
            events[tick] = (flags >> 6, tuple(chord))
        tick += duration
    if next(stream, None) is not None:
        raise AssertionError(f'{name}: data following loop marker')
    if name in ('SOUTH', 'END'):
        # Effect 03 fades in over the first 32 rows at speed three.
        for row in range(32):
            if levels.get((row * 3, 3)) != min(63, 64 - 2 * row):
                raise AssertionError(f'{name}: incorrect opening fade at row {row}')
    return tick, events


def compare(name):
    loop, expected, interval, detuning, dropped = desktop(name)
    ticks, actual = cartridge(name)
    if loop != ticks:
        raise AssertionError(f'{name}: desktop loop {loop} ticks, packed {ticks}')
    for tick in sorted(expected.keys() | actual.keys()):
        if expected.get(tick) != actual.get(tick):
            raise AssertionError(f'{name} tick {tick}: desktop {expected.get(tick)}, '
                                 f'packed {actual.get(tick)} (drums, FM notes)')
    attacks = [(t, n) for t, (_, chord) in actual.items() for n in chord if 0 < n < 127]
    first = attacks[0][0]
    opening = [n for t, n in attacks if t == first]
    print(f'{name:8} {ticks:4} ticks ({loop * interval:.3f}s PC, {ticks / 18.2:.3f}s MD), '
          f'opening {first}: {opening}, {len(attacks)} FM attacks, {dropped} unmapped, '
          f'{len(detuning)} detunings omitted (max {max(detuning, default=0):.2f} cents)',
          flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cues', nargs='*', type=str.upper)
    args = parser.parse_args()
    scores = sorted(path.stem for path in music.SOUNDS.glob('*.BK'))
    if sorted(music.CHANNELS) != scores:
        raise AssertionError('arrangement list differs from gamedata/SOUNDS/*.BK')
    if set(args.cues) - set(scores):
        parser.error('unknown cue; use the .BK filename without the extension')
    build()
    for cue in args.cues or scores:
        compare(cue)
