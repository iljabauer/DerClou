#!/usr/bin/env python3
"""Cut the game's Creative Voice samples into unsigned YM2612 DAC cues."""

import argparse
import math
from pathlib import Path

SAMPLES = Path(__file__).resolve().parents[2] / 'gamedata' / 'SAMPLES'
RATE = 6000


def clip(name, start, duration, speed=1.0):
    """One unsigned 8-bit mono VOC block. Times in ms, before pitch change."""
    voc = (SAMPLES / (name + '.VOC')).read_bytes()
    end = 30 + int.from_bytes(voc[27:30], 'little')
    if (not voc.startswith(b'Creative Voice File\x1a\x1a\x00') or voc[26] != 1 or
            voc[31] != 0 or voc[end:] != b'\x00'):
        raise ValueError(f'{name}: expected one PCM block')
    period = 256 - voc[30]  # microseconds per sample
    pcm = voc[32 + start * 1000 // period:min(end, 32 + (start + duration) * 1000 // period)]
    if not pcm:
        raise ValueError(f'{name}: empty clip')

    # Average each output interval in source time (area resampling).
    step = 1000000 * speed / (period * RATE)
    result = []
    for i in range(math.floor(len(pcm) / step)):
        a, b = i * step, (i + 1) * step
        value = sum((pcm[j] - 128) * (min(b, j + 1) - max(a, j))
                    for j in range(int(a), math.ceil(b)))
        result.append(value / step)
    return result


def cues():
    # SDL has no specific crowbar, register or cash samples. Recut the knock,
    # match strike, spectacles and phone bell for those short action cues.
    knock = clip('KLOPFEN', 0, 69)
    yield 'KNOCK', knock
    yield 'TOOL', clip('STREICH', 0, 580) + knock
    yield 'DOOR', knock + [0] * 390 + clip('KLOPFEN', 0, 69, 0.65)
    yield 'TILL', knock + clip('BRILLE', 0, 460, 0.85)
    yield 'LOOT', clip('BRILLE', 0, 150, 1.2) + clip('RING', 860, 500, 1.4)

    # Short one-shots from the originals. Keep the loudest part of the car
    # pass and police horn rather than spending ROM on their long approach.
    yield 'ALARM', clip('SIRENE', 0, 1550)
    yield 'POLICE', clip('MARTHORN', 1800, 1500)
    yield 'CAR', clip('FLUCHT', 2970, 1900)
    yield 'TAXI', clip('TAXI', 90, 1250)
    yield 'RING', clip('RING', 0, 1200)
    yield 'BLAST', clip('EXPLOSIO', 0, 1280)


def generate(out):
    lengths = {}
    for name, samples in cues():
        # Leave headroom for the FM voices. Fade both cut points to DAC centre.
        gain = min(90 / max(map(abs, samples)), 26 / math.sqrt(sum(x*x for x in samples) / len(samples)))
        tail = min(len(samples) // 4, RATE // 12)
        pcm = [128 + round(x * gain * min(1, i / 8, (len(samples) - 1 - i) / tail))
               for i, x in enumerate(samples)]
        lengths[name] = len(pcm)
        out.write(f'static const u8 pcm_{name}[] = {{\n')
        for i in range(0, len(pcm), 24):
            out.write('    ' + ', '.join(map(str, pcm[i:i+24])) + ',\n')
        out.write('};\n')

    total = sum(lengths.values())
    if total > 65 * 1024:
        raise ValueError('PCM over budget')
    out.write('static const Sample samples[] = {\n')
    for name in lengths:
        out.write(f'    [SFX_{name}] = {{pcm_{name}, sizeof(pcm_{name})}},\n')
    out.write('};\n')
    print(f'Effects: {len(lengths)} cues, {total} PCM bytes at {RATE} Hz')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii') as header:
        generate(header)
