#!/usr/bin/env python3
"""Arrange the .BK HSC scores for six YM2612 voices and PSG percussion."""

import argparse
from pathlib import Path

SOUNDS = Path(__file__).resolve().parents[2] / 'gamedata' / 'SOUNDS'
OPL_NOTES = (363, 385, 408, 432, 458, 485, 514, 544, 577, 611, 647, 686)

# Source channels for three keyboard patches, lead, echo and bass. Most
# scores double the bass on 6. BRUCH* instead put the entire opening riff
# there; HOTEL starts with chords on 3-5. Drop doublings/echoes first.
DEMO = {'TITLE': 'TITLE', 'STREET3': 'STATION', 'BAR2': 'PUB'}
STANDARD = (0, 1, 2, 3, 4, 5)
CHANNELS = {
    'TITLE': STANDARD, 'STREET3': STANDARD, 'BAR2': STANDARD,
    'HOTEL': (3, 4, 5, 0, 6, 2), 'INVEST': (1, 2, 3, 5, 6, 0),
    'BRUCH1': (0, 1, 2, 3, 4, 6), 'BRUCH2': (0, 1, 2, 3, 5, 6),
    'FINAL': (0, 1, 2, 6, 3, 5), 'FAHNDUNG': (0, 1, 2, 3, 4, 6),
    'OK': STANDARD, 'FAILED': STANDARD, 'END': (0, 1, 2, 5, 6, 3),
    'SHOP': STANDARD, 'CARS': STANDARD, 'DEALER': (2, 3, 5, 6, 1, 0),
    'PARKER': (0, 1, 2, 3, 4, 8), 'MALOYA': (2, 3, 4, 6, None, 5),
    'BAR1': STANDARD, 'GLUDO': (2, 3, 4, 5, 1, 0),
    'SABIEN': (3, 4, 5, 0, 6, 2), 'SOUTH': (0, 1, 2, 5, 6, 3),
    'STREET1': (2, 3, None, 4, 1, 0), 'STREET2': (2, 3, None, 4, 1, 0),
    'SND21': (0, 1, 2, 4, 5, 6), 'SND22': (2, 3, 5, 6, 1, 0),
    'SND23': (3, 4, 5, 2, 1, 6), 'SND24': (0, 1, 2, None, 4, 3),
    'SND25': STANDARD, 'SND26': (0, 1, 2, 4, 5, 6),
    'SND27': (1, 5, 6, 2, 3, 0), 'SND28': (0, 1, 2, 4, 5, 6),
}

# PSG noise and kick sources. PARKER and SND27 have nine pitched voices.
DRUMS = {
    'PARKER': ((), ()), 'SND27': ((), ()),
    'MALOYA': ((7,), (0, 1, 8)), 'GLUDO': ((6, 7), (8,)),
    'DEALER': ((7,), (4, 8)), 'SND22': ((7,), (4, 8)),
    'SND24': ((5, 7), (6, 8)),
}


def rows(name):
    # HSC layout and effect timing: src/sound/mxr_hsc.c. Keep the original
    # pattern order, including the three opening bass patterns of BAR2.
    data = (SOUNDS / (name + '.BK')).read_bytes()
    order = data[1536:1587].split(b'\xff', 1)[0]
    instruments = list(range(9))
    hat, kick = DRUMS.get(name, ((7,), (8,)))
    speed, fade = 2, 0
    for index, pattern in enumerate(order):
        start = 1587 + pattern * 1152
        for line in range(64):
            pos = start + line * 18
            row = data[pos:pos + 18]
            if len(row) != 18:
                raise ValueError(f'{name}: missing pattern {pattern}')
            notes, effects = row[::2], row[1::2]
            stop = False
            for source, (note, effect) in enumerate(zip(notes, effects)):
                if note == 128:
                    if name not in DEMO:
                        instruments[source] = effect
                else:
                    if effect >= 0xf0:
                        speed = effect - 0xef
                    if effect == 1:
                        stop = True
                    if effect == 3:  # END and SOUTH fade in over 32 rows
                        fade = 32

            # hsc_process_row keys off and resets speed immediately on wrap.
            # Keep the three original cartridge arrangements unchanged.
            if name not in DEMO and index == len(order) - 1 and (stop or line == 63):
                yield (2, 0, *((127, 255) * 6))
                return

            # In the title intro 7 is an arpeggio, not drums.
            intro = name == 'TITLE' and pattern == 0 and line < 42
            if intro and line < 8:
                continue  # instrument setup, replaced by Genesis patches
            events = []
            for source in CHANNELS[name]:
                if source is None:
                    events.extend((0, 255))
                    continue
                if intro and source == 4:
                    source = 7
                note, effect = notes[source], effects[source]
                if note == 128:
                    note, effect = 127, 0  # release before a patch change
                if 0 < note < 127:
                    # Preserve the AdLib octave when changing operator ratios.
                    multiplier = data[instruments[source] * 12] & 15
                    if intro and source in (0, 1, 2, 5, 7):
                        multiplier = 2
                    note += {1: 0, 2: 12, 4: 24, 8: 36}[multiplier]
                    if note > 97:
                        raise ValueError(f'{name}: FM note out of range')
                volume = min(63, fade * 2) if fade else 255
                if effect >> 4 == 12:
                    volume = (effect & 15) * 2
                events.extend((note, volume))
            fade = max(0, fade - 1)
            drums = 0
            if not intro:
                if any(0 < notes[c] < 127 for c in hat):
                    drums |= 1
                if any(0 < notes[c] < 127 for c in kick):
                    drums |= 2
            yield (speed, drums, *events)
            if stop:
                break


def pack(name):
    # ticks, drum bits + FM change mask, then one byte per changed voice.
    # 0 holds; 127 releases; bit 7 adds a following attenuation byte.
    stream = bytearray()
    previous = 0
    for ticks, drums, *voices in rows(name):
        flags = drums << 6
        payload = bytearray()
        for i, (note, level) in enumerate(zip(voices[::2], voices[1::2])):
            if note or level != 255:
                flags |= 1 << i
                if level == 255:
                    payload.append(note)
                else:
                    payload.extend((note | 128, level))
        # Merge empty rows without overflowing audio.c's 16-bit timer at 60 Hz.
        if not flags and stream and stream[previous] + ticks <= 100:
            stream[previous] += ticks
        else:
            previous = len(stream)
            stream.extend((ticks, flags))
            stream.extend(payload)
    if not stream:
        raise ValueError(f'{name}: empty score')
    stream.append(0)
    return stream


def generate(out):
    # OPL and YM2612 F-numbers have different clock rates and binary scales.
    for region, clock in [('ntsc', 7670454), ('pal', 7600489)]:
        values = [round(n * 2 * 49716 * 144 / clock) for n in OPL_NOTES]
        out.write(f'static const u16 {region}Notes[] = {{{", ".join(map(str, values))}}};\n')
    for name in CHANNELS:
        stream = pack(name)
        out.write(f'static const u8 score_{name}[] = {{\n')
        for pos in range(0, len(stream), 24):
            out.write('    ' + ', '.join(map(str, stream[pos:pos + 24])) + ',\n')
        out.write('};\n')
    out.write('static const u8 *const tracks[] = {\n')
    for name in CHANNELS:
        out.write(f'    [MUSIC_{DEMO.get(name, name)}] = score_{name},\n')
    out.write('};\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii') as header:
        generate(header)
