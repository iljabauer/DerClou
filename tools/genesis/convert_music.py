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


def opl_pitch(data, instrument, note, effect, previous):
    # hsc_process_row truncates the effect and instrument offsets separately.
    delta = (effect & 15) * 131 // 100
    delta *= {1: 1, 2: -1}.get(effect >> 4, 0)
    if note == 127 or (not note and not delta):
        return None
    if not note:
        octave, number = previous
        return octave, number + delta

    # A new attack resets any accumulated slides and applies the patch offset.
    base = instrument * 12
    octave, key = divmod(note - 1, 12)
    octave += {1: 0, 2: 1, 4: 2, 8: 3}[data[base] & 15]
    number = OPL_NOTES[key] + (data[base + 11] >> 4) * 131 // 100
    # The desktop's second slide check sees the decremented note.
    return octave, number + delta * (2 if note == 1 else 1)


def rows(name, pitches):
    # HSC layout and effect timing: src/sound/mxr_hsc.c. Keep the original
    # pattern order, including the three opening bass patterns of BAR2.
    data = (SOUNDS / (name + '.BK')).read_bytes()
    order = data[1536:1587].split(b'\xff', 1)[0]
    instruments = list(range(9))
    # Keep the last pitch even on key-off: TITLE slides its release tails.
    current = [None] * 9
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
                    instruments[source] = effect
                else:
                    if effect >= 0xf0:
                        speed = effect - 0xef
                    if effect == 1:
                        stop = True
                    if effect == 3:  # END and SOUTH fade in over 32 rows
                        fade = 32

            # hsc_process_row keys off and resets speed before rendering this row.
            if index == len(order) - 1 and (stop or line == 63):
                yield (2, 0, *((127, 255) * 6))
                return

            # Keep TITLE's eight setup ticks and fade. Its intro uses 7 for arpeggios.
            intro = name == 'TITLE' and pattern == 0 and line < 42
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
                pitch = opl_pitch(data, instruments[source], note, effect, current[source])
                if pitch is not None:
                    current[source] = pitch
                    entry = (*pitch, note == 0)  # slide without retriggering
                    note = pitches.setdefault(entry, len(pitches) + 1)
                    if note >= 127:
                        raise ValueError(f'{name}: too many distinct FM pitches')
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
    # 1..126 index this cue's pitch table; 0 holds; 127 releases;
    # bit 7 adds a following attenuation byte.
    stream = bytearray()
    pitches = {}
    previous = 0
    for ticks, drums, *voices in rows(name, pitches):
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
    return stream, list(pitches)


def ym_pitch(octave, frequency, slide, clock):
    # OPL clock / 72 vs YM clock / 144, plus one bit of F-number precision.
    # DEALER and SND21 reach block 8: double the F-number in block 7.
    block = min(octave, 7)
    number = round((frequency << (octave - block)) * 4 * 3579545 / clock)
    if not 0 < number < 2048:
        raise ValueError(f'YM2612 F-number out of range: {number}')
    return (slide << 15) | (block << 11) | number


def generate(out):
    offsets, table = {}, []
    for name in CHANNELS:
        stream, pitches = pack(name)
        offsets[name] = len(table)
        table.extend(pitches)
        out.write(f'static const u8 score_{name}[] = {{\n')
        for pos in range(0, len(stream), 24):
            out.write('    ' + ', '.join(map(str, stream[pos:pos + 24])) + ',\n')
        out.write('};\n')
    for region, clock in [('ntsc', 7670454), ('pal', 7600489)]:
        out.write(f'static const u16 {region}Notes[] = {{\n')
        for pos in range(0, len(table), 12):
            values = [ym_pitch(*pitch, clock) for pitch in table[pos:pos + 12]]
            out.write('    ' + ', '.join(map(str, values)) + ',\n')
        out.write('};\n')
    out.write('static const u16 noteOffsets[] = {\n')
    for name in CHANNELS:
        out.write(f'    [MUSIC_{DEMO.get(name, name)}] = {offsets[name]},\n')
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
