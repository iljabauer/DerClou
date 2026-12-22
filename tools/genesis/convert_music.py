#!/usr/bin/env python3
"""Arrange the two demo HSC scores for six YM2612 voices and PSG percussion."""

import argparse
from pathlib import Path

SOUNDS = Path(__file__).resolve().parents[2] / 'gamedata' / 'SOUNDS'
OPL_NOTES = (363, 385, 408, 432, 458, 485, 514, 544, 577, 611, 647, 686)


def rows(name):
    # HSC layout and effect timing: src/sound/mxr_hsc.c. Skip the bass-only
    # opening of BAR2 so the full band comes in during the short conversation.
    data = (SOUNDS / (name + '.BK')).read_bytes()
    order = data[1536:1587].split(b'\xff', 1)[0]
    if name == 'BAR2':
        order = order[3:]
    speed = 2
    for pattern in order:
        start = 1587 + pattern * 1152
        for line in range(64):
            pos = start + line * 18
            row = data[pos:pos + 18]
            if len(row) != 18:
                raise ValueError(f'{name}: missing pattern {pattern}')
            notes, effects = row[::2], row[1::2]
            stop = False
            for note, effect in zip(notes, effects):
                if note != 128:
                    if effect >= 0xf0:
                        speed = effect - 0xef
                    if effect == 1:
                        stop = True

            # First six channels are harmony, lead, echo and bass. Channel 6
            # doubles the bass. In the title intro 7 is an arpeggio, not drums.
            intro = name == 'TITLE' and pattern == 0 and line < 42
            if intro and line < 8:
                continue  # instrument setup, replaced by Genesis patches
            events = []
            for channel in range(6):
                source = 7 if intro and channel == 4 else channel
                note, effect = notes[source], effects[source]
                if note == 128:
                    note, effect = 127, 0  # release before a patch change
                if 0 < note < 127:
                    # Preserve the AdLib octave when changing operator ratios.
                    multiplier = 2 if intro and source == 7 else (data[source * 12] & 15)
                    if intro and source in (0, 1, 2, 5):
                        multiplier = 2
                    note += {2: 12, 4: 24, 8: 36}[multiplier]
                    if note > 96:
                        raise ValueError(f'{name}: FM note out of range')
                volume = (effect & 15) if effect >> 4 == 12 else 255
                events.extend((note, volume))
            drums = 0 if intro else int(0 < notes[7] < 127) | (int(0 < notes[8] < 127) << 1)
            yield (speed, drums, *events)
            if stop:
                break


def generate(out):
    # OPL and YM2612 F-numbers have different clock rates and binary scales.
    for region, clock in [('ntsc', 7670454), ('pal', 7600489)]:
        values = [round(n * 2 * 49716 * 144 / clock) for n in OPL_NOTES]
        out.write(f'static const u16 {region}Notes[] = {{{", ".join(map(str, values))}}};\n')
    for source, target in [('TITLE', 'titleMusic'), ('BAR2', 'pubMusic')]:
        out.write(f'static const Row {target}[] = {{\n')
        for ticks, drums, *voices in rows(source):
            out.write(f'    {{{ticks}, {drums}, {{{", ".join(map(str, voices))}}}}},\n')
        out.write('    {0}\n};\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii') as header:
        generate(header)
