#!/usr/bin/env python3
"""Arrange the .BK HSC scores for seven YM2612 parts and PSG."""

import argparse
from pathlib import Path

SOUNDS = Path(__file__).resolve().parents[2] / 'gamedata' / 'SOUNDS'
OPL_NOTES = (363, 385, 408, 432, 458, 485, 514, 544, 577, 611, 647, 686)

# Source channels for three chord voices, lead, echo (masked by the DAC),
# bass and a second independent pair of operators on FM3. Keep the low
# lines on FM even in the two nine-part scores without drums.
DEMO = {'TITLE': 'TITLE', 'STREET3': 'STATION', 'BAR2': 'PUB'}
STANDARD = (0, 1, 2, 3, 4, 5, 6)
CHANNELS = {
    'TITLE': STANDARD, 'STREET3': STANDARD, 'BAR2': STANDARD,
    'HOTEL': (3, 4, 5, 0, 6, 2, 1), 'INVEST': (1, 2, 3, 5, 6, 0, 4),
    'BRUCH1': (0, 1, 2, 3, 4, 6, 5), 'BRUCH2': (0, 1, 2, 3, 5, 6, 4),
    'FINAL': (0, 1, 2, 6, 3, 5, 4), 'FAHNDUNG': (0, 1, 2, 3, 4, 6, 5),
    'OK': STANDARD, 'FAILED': STANDARD, 'END': (0, 1, 2, 5, 6, 3, 4),
    'SHOP': STANDARD, 'CARS': STANDARD, 'DEALER': (2, 3, 5, 6, 1, 0, None),
    'PARKER': (0, 1, 2, 3, 4, 8, 5), 'MALOYA': (2, 3, 4, 6, None, 5, None),
    'BAR1': STANDARD, 'GLUDO': (2, 3, 4, 5, 1, 0, None),
    'SABIEN': (3, 4, 5, 0, 6, 2, 1), 'SOUTH': (0, 1, 2, 5, 6, 3, 4),
    'STREET1': (2, 3, None, 4, 1, 0, None), 'STREET2': (2, 3, None, 4, 1, 0, None),
    'SND21': (0, 1, 2, 4, 5, 6, 3), 'SND22': (2, 3, 5, 6, 1, 0, None),
    'SND23': (3, 4, 5, 2, 1, 6, 0), 'SND24': (0, 1, 2, None, 4, 3, None),
    'SND25': STANDARD, 'SND26': (0, 1, 2, 4, 5, 6, 3),
    'SND27': (1, 5, 4, 2, 3, 0, 8), 'SND28': (0, 1, 2, 4, 5, 6, 3),
}

# PSG noise and kick sources. PARKER and SND27 have nine pitched voices.
DRUMS = {
    'PARKER': ((), ()), 'SND27': ((), ()),
    'MALOYA': ((7,), (0, 1, 8)), 'GLUDO': ((6, 7), (8,)),
    'DEALER': ((7,), (4, 8)), 'SND22': ((7,), (4, 8)),
    'SND24': ((5, 7), (6, 8)),
}
HARMONY = {'PARKER': (6, 7), 'SND27': (6, 7)}


def patch(data, instrument, patches):
    # OPL and OPN use 0.75 dB TL steps, 3 dB sustain levels and four-bit
    # release. Expand attack and decay to five bits. Approximate additive
    # instruments with gentler modulation; algorithm 4 is shared by FM3.
    car, mod, ctl, mtl, cad, mad, csr, msr, fb, _, _, _ = data[12*instrument:12*instrument+12]
    def rates(ad, sr, mode):
        return (ad >> 4) * 2, (ad & 15) * 2, 0 if mode & 32 else (sr & 15) * 2, sr
    params = (mod & 15, car & 15, (mtl & 63) + (26 if fb & 1 else 8), ctl & 63,
              *rates(mad, msr, mod), *rates(cad, csr, car), ((fb & 14) << 2) | 4)
    index = patches.setdefault(params, len(patches))
    if index >= 128:
        raise ValueError('too many distinct FM patches')
    return index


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
    # The patch now supplies both multipliers, including the carrier's.
    number = OPL_NOTES[key] + (data[base + 11] >> 4) * 131 // 100
    # The desktop's second slide check sees the decremented note.
    return octave, number + delta * (2 if note == 1 else 1)


def rows(name, data, pitches, patches, tones):
    # HSC layout and effect timing: src/sound/mxr_hsc.c. Keep the original
    # pattern order, including the three opening bass patterns of BAR2.
    order = data[1536:1587].split(b'\xff', 1)[0]
    instruments = list(range(9))
    # Keep the last pitch even on key-off: TITLE slides its release tails.
    current = [None] * 9
    levels = [data[i * 12 + 2] & 63 for i in range(9)]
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
                    # Invalid instrument 207 on TITLE's last intro channel:
                    # keep default 8 as in the guarded desktop probe.
                    if name == 'TITLE' and source == 8 and effect == 207:
                        continue
                    instruments[source] = effect
                    levels[source] = data[effect * 12 + 2] & 63
                else:
                    if effect >= 0xf0:
                        speed = effect - 0xef
                    if effect == 1:
                        stop = True
                    if effect == 3:  # END and SOUTH fade in over 32 rows
                        fade = 32
                    if effect >> 4 == 12:
                        levels[source] = (effect & 15) * 4

            # hsc_process_row keys off and resets speed before rendering this row.
            if index == len(order) - 1 and (stop or line == 63):
                yield 2, 0, (127, 127), [(127, None)] * 7
                return

            events = []
            for source in CHANNELS[name]:
                if source is None:
                    events.append((0, None))
                    continue
                note, effect = notes[source], effects[source]
                command = min(63, fade * 2) if fade else None
                if note == 128:
                    command = 128 + patch(data, effect, patches)
                    note, effect = 127, 0
                elif effect >> 4 == 12:
                    command = levels[source]
                elif effect >> 4 == 11:
                    command = 64 + (effect & 15) * 4
                pitch = opl_pitch(data, instruments[source], note, effect, current[source])
                if pitch is not None:
                    current[source] = pitch
                    entry = (*pitch, note == 0)  # slide without retriggering
                    note = pitches.setdefault(entry, len(pitches) + 1)
                    if note >= 127:
                        raise ValueError(f'{name}: too many distinct FM pitches')
                events.append((note, command))
            fade = max(0, fade - 1)

            intro = name == 'TITLE' and pattern == 0 and line < 42
            harmony = (7, None) if intro else HARMONY.get(name, (None, None))
            groups = ((), (8,)) if intro else DRUMS.get(name, ((7,), (8,)))
            mapped = CHANNELS[name] + harmony + sum(groups, ())
            if any(0 < n < 127 and mapped.count(c) != 1 for c, n in enumerate(notes)):
                raise ValueError(f'{name}: missing or duplicated source part')
            psg = []
            for c in harmony:
                note = notes[c] if c is not None else 0
                if 0 < note < 127:
                    octave, number = opl_pitch(data, instruments[c], note, effects[c], None)
                    multiple = data[12 * instruments[c]] & 15
                    entry = (octave, number * multiple, min(14, 9 + levels[c] // 6))
                    note = tones.setdefault(entry, len(tones) + 1)
                    if note >= 127:
                        raise ValueError('too many PSG tones')
                psg.append(min(note, 127))

            # One nibble per percussion lane: two timbres, seven strengths.
            # Simultaneous hits sharing a lane take the stronger accent.
            drums = 0
            for lane, group in enumerate(groups):
                hits = [c for c in group if 0 < notes[c] < 127]
                if hits:
                    c = min(hits, key=levels.__getitem__)
                    strength = max(1, 7 - levels[c] // 6)
                    bright = notes[c] >= (25 if lane else 49)
                    drums |= (strength | bright << 3) << (lane * 4)
            yield speed, drums, psg, events
            if stop:
                break


def pack(name, patches, tones):
    # Seven initial patch IDs. Row: ticks (bit 7 adds drums), FM mask
    # (bit 7 adds PSG harmony), optional PSG bytes, then changed voices.
    data = (SOUNDS / (name + '.BK')).read_bytes()
    stream = bytearray(patch(data, c, patches) if c is not None else 255 for c in CHANNELS[name])
    pitches = {}
    previous = 0
    for ticks, drums, psg, voices in rows(name, data, pitches, patches, tones):
        flags = 0
        payload = bytearray()
        if drums:
            payload.append(drums)
        if any(psg):
            flags = 128
            payload.extend(psg)
        for i, (note, command) in enumerate(voices):
            if note or command is not None:
                flags |= 1 << i
                if command is None:
                    payload.append(note)
                else:
                    payload.extend((note | 128, command))
        # 29 * 2196 + 667 fits the NTSC accumulator.
        if not flags and not drums and previous and (stream[previous] & 127) + ticks <= 29:
            stream[previous] += ticks
        else:
            previous = len(stream)
            stream.extend((ticks | (128 if drums else 0), flags))
            stream.extend(payload)
    if not previous:
        raise ValueError(f'{name}: empty score')
    stream.append(0)
    return stream, list(pitches)


def ym_pitch(octave, frequency, slide, clock):
    # OPL clock / 72 vs YM clock / 144, plus one bit of F-number precision.
    block = octave
    number = round(frequency * 4 * 3579545 / clock)
    if not 0 < number < 2048:
        raise ValueError(f'YM2612 F-number out of range: {number}')
    return (slide << 15) | (block << 11) | number


def generate(out):
    offsets, table = {}, []
    patches, tones = {}, {}
    for name in CHANNELS:
        stream, pitches = pack(name, patches, tones)
        offsets[name] = len(table)
        table.extend(pitches)
        out.write(f'static const u8 score_{name}[] = {{\n')
        for pos in range(0, len(stream), 24):
            out.write('    ' + ', '.join(map(str, stream[pos:pos + 24])) + ',\n')
        out.write('};\n')
    out.write('static const u8 patches[][13] = {\n')
    for params in patches:
        out.write('    {' + ', '.join(map(str, params)) + '},\n')
    out.write('};\n')
    for region, master in [('ntsc', 53693175), ('pal', 53203424)]:
        out.write(f'static const u16 {region}Tones[] = {{\n')
        for octave, number, level in tones:
            pitch = 3579545 / 72 * number * 2 ** (octave - 20)
            divisor = round(master / (15 * 32 * pitch))
            if not 1 <= divisor <= 1023:
                raise ValueError('PSG tone outside hardware range')
            out.write(f'    {level << 10 | divisor},\n')
        out.write('};\n')
        out.write(f'static const u16 {region}Notes[] = {{\n')
        for pos in range(0, len(table), 12):
            values = [ym_pitch(*pitch, master / 7) for pitch in table[pos:pos + 12]]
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
