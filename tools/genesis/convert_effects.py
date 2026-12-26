#!/usr/bin/env python3
"""Resample the original Creative Voice effects for the YM2612 DAC."""

import argparse
import math
from pathlib import Path

SAMPLES = Path(__file__).resolve().parents[2] / 'gamedata' / 'SAMPLES'
RATE = 6000


def clip(name):
    """One complete unsigned 8-bit mono VOC block at its original speed."""
    voc = (SAMPLES / (name + '.VOC')).read_bytes()
    end = 30 + int.from_bytes(voc[27:30], 'little')
    if (not voc.startswith(b'Creative Voice File\x1a\x1a\x00') or voc[26] != 1 or
            voc[31] != 0 or voc[end:] != b'\x00'):
        raise ValueError(f'{name}: expected one PCM block')
    period = 256 - voc[30]  # microseconds per sample
    pcm = voc[32:end]
    if not pcm:
        raise ValueError(f'{name}: empty clip')

    # Average each output interval in source time (area resampling).
    step = 1000000 / (period * RATE)
    result = []
    for i in range(math.floor(len(pcm) / step)):
        a, b = i * step, (i + 1) * step
        value = sum((pcm[j] - 128) * (min(b, j + 1) - max(a, j))
                    for j in range(int(a), math.ceil(b)))
        result.append(value / step)
    return result


def cues():
    # CHURCH is streamed separately during the intro.
    for cue, name in (('KNOCK', 'KLOPFEN'), ('ALARM', 'SIRENE'), ('POLICE', 'MARTHORN'),
                      ('CAR', 'FLUCHT'), ('BLAST', 'EXPLOSIO')):
        yield cue, clip(name)
    for name in ('TAXI', 'RING', 'BRILLE', 'STREICH', 'DARTH', 'BIRTHD1', 'BIRTHD2', 'WC'):
        yield name, clip(name)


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
    if total > 200 * 1024 or max(lengths.values()) > 65535:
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
