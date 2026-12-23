#!/usr/bin/env python3
"""Compare packed Genesis scores to one loop of the desktop HSC/OPL player.

Run python3 -B genesis/tests/music.py [SABIEN SOUTH ...]. No ROM build needed.
Ticks are relative to the first processed row; the desktop mixer primes one
buffer before that row. Compare the host-compiled audio.c driver's PAL and
NTSC pitch/key writes, releases and PSG hit timing. FM patches still differ.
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
KEYS = (0, 1, 2, 4, 6, 5)  # echo on FM6


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    src = ROOT / 'src'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I', src,
                    Path(__file__).resolve().with_suffix('.c'), src / 'sound/fmopl.c',
                    '-lm', '-o', 'desktop'], cwd=BUILD, check=True)
    (BUILD / 'genesis.h').write_text('/* SGDK stubs in music_driver.c */\n')
    (BUILD / 'voice_data.h').write_text(
        'static const VoiceClip voiceClips[] = {{"short", (void*)0x123400, 256}, '
        '{"long", (void*)0x2fed00, 0x81234}};\n')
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
    detuned = slides = dropped = 0
    for row in rows:
        tick, pattern, line, *data = map(int, row.split())
        notes, multiples, octaves, numbers = data[::4], data[1::4], data[2::4], data[3::4]
        voices = VOICES.get(name, music.CHANNELS[name])
        drums = music.DRUMS.get(name, ((7,), (8,)))
        if name == 'TITLE' and pattern == 0 and line < 42:
            voices, drums = (0, 1, 2, 3, 7, 5), ((), ())
        attacks = {c for c, note in enumerate(notes) if 0 < note < 127}
        hits = sum(1 << i for i, group in enumerate(drums) if attacks.intersection(group))
        dropped += len(attacks.difference(voices, *drums))
        chord = []
        for c in voices:
            if c is not None and (c in attacks or notes[c] == -1):
                octave = octaves[c] + {1: 0, 2: 1, 4: 2, 8: 3}[multiples[c]]
                pitch = clock / 72 * numbers[c] * 2 ** (octave - 20)
                note = notes[c]
                if note == -1:
                    slides += 1
                else:
                    detuned += numbers[c] != frequencies[(note - 1) % 12]
                    note += (octave - octaves[c]) * 12
                chord.append((note, min(7, octave), pitch))
            else:
                # A patch change on the cartridge also releases its old voice.
                chord.append((127 if c is not None and notes[c] in (127, 128) else 0, 0, 0))
        if hits or any(note for note, _, _ in chord):
            events[tick - origin] = (hits, tuple(chord))
    events[int(reset.split()[1]) - origin] = (0, ((127, 0, 0),) * 6)
    return loop, events, samples / hz, detuned, slides, dropped


def cartridge(name, hz):
    index = tuple(music.CHANNELS).index(name)
    result = subprocess.run([BUILD / 'driver', str(index), str(hz)], cwd=BUILD,
                            stdout=subprocess.PIPE, text=True, check=True)
    *rows, loop = result.stdout.splitlines()
    events, levels = {}, {}
    for row in rows:
        tick, *data, hits = map(int, row.split())
        writes = []
        for port, reg, value in zip(data[::3], data[1::3], data[2::3]):
            if 0x48 <= reg <= 0x4a:
                levels[tick, port, reg] = value
            else:
                writes.append((port, reg, value))
        if hits or writes:
            events[tick] = (hits, writes)
    if name in ('SOUTH', 'END'):
        # Effect 03 fades the lead (base attenuation 17) over 32 rows.
        for row in range(32):
            if levels.get((row * 3, 1, 0x48)) != 17 + min(63, 64 - 2 * row):
                raise AssertionError(f'{name}: incorrect opening fade at row {row}')
    return int(loop), events


def ym_writes(chord, clock):
    writes = []
    for key, (note, block, pitch) in zip(KEYS, chord):
        if note > 0:
            writes.append((0, 0x28, key))
        if pitch:
            step = clock / 144 * 2 ** (block - 21)
            word = (block << 11) | round(pitch / step)
            port, channel = divmod(key, 4)
            writes.append((port, 0xa4 + channel, word >> 8))
            writes.append((port, 0xa0 + channel, word & 255))
            if note != -1:  # no key change during a slide
                writes.append((0, 0x28, 0x30 | key))
    return writes


def compare(name):
    loop, source, interval, detuned, slides, dropped = desktop(name)
    for hz, clock in [(50, 7600489), (60, 7670454)]:
        ticks, actual = cartridge(name, hz)
        if loop != ticks:
            raise AssertionError(f'{name} {hz} Hz: desktop loop {loop} ticks, packed {ticks}')
        expected = {t: (hits, ym_writes(chord, clock)) for t, (hits, chord) in source.items()}
        for tick in sorted(expected.keys() | actual.keys()):
            if expected.get(tick) != actual.get(tick):
                raise AssertionError(f'{name} {hz} Hz tick {tick}: desktop {expected.get(tick)}, '
                                     f'driver {actual.get(tick)} (drums, YM writes)')
    attacks = [(t, n) for t, (_, chord) in source.items() for n, _, _ in chord if 0 < n < 127]
    first = attacks[0][0]
    opening = [n for t, n in attacks if t == first]
    print(f'{name:8} {ticks:4} ticks ({loop * interval:.3f}s PC, {ticks / 18.2:.3f}s MD), '
          f'opening {first}: {opening}, {len(attacks)} FM attacks, {dropped} unmapped, '
          f'{detuned} detuned attacks, {slides} slides (PAL/NTSC)',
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
