#!/usr/bin/env python3
"""Convert the German intro and Victoria Station to unsigned 14.7 kHz DAC PCM."""

import argparse
import array
import math
import operator
from pathlib import Path
import sys
import wave

AUDIO = Path(__file__).resolve().parents[2] / 'gamedata' / 'AUDIO'
KEYS = [f'INTRO_{i:02}' for i in range(2, 24)] + ['ST_30_OLD']
SOURCE = 22050
DAC = 14700
BUDGET = 1_555_000


def read(path):
    with wave.open(str(path), 'rb') as wav:
        if wav.getparams()[:3] != (1, 2, SOURCE):
            raise ValueError(f'{path}: expected mono 16-bit {SOURCE} Hz PCM')
        pcm = array.array('h', wav.readframes(wav.getnframes()))
        if sys.byteorder == 'big':
            pcm.byteswap()
        if len(pcm) != wav.getnframes() or not pcm:
            raise ValueError(f'{path}: missing samples')
    if path.stem.startswith('INTRO_'):
        return pcm  # keep the original timing against the animation
    handle = SOURCE * 80 // 1000
    first = next(i for i, x in enumerate(pcm) if abs(x) >= 350)
    last = next(i for i, x in enumerate(reversed(pcm)) if abs(x) >= 350)
    return pcm[max(0, first - handle):len(pcm) - max(0, last - handle)]


def kernel(phase):
    # Two phases for 3:2 resampling. Leave a transition band below Nyquist.
    weights = []
    cutoff = 2 * math.pi * 6600 / SOURCE
    for tap in range(-27, 29):
        x = tap - phase / 2
        sinc = math.sin(cutoff * x) / x if x else cutoff
        weights.append(sinc * (1 + math.cos(math.pi * x / 28)))
    scale = 65536 / sum(weights)
    return [round(x * scale) for x in weights]


FILTERS = [kernel(0), kernel(1)]


def convert(pcm):
    dc = sum(pcm) // len(pcm)
    src = [0] * 27 + [x - dc for x in pcm] + [0] * 28
    samples = []
    for i in range((len(pcm) * 2 + 1) // 3):
        start, phase = divmod(i * 3, 2)
        total = sum(map(operator.mul, src[start:start + 56], FILTERS[phase]))
        samples.append((total + 32768) >> 16)

    # Match the scene levels, with soft limiting for occasional loud peaks.
    rms = math.isqrt(sum(x*x for x in samples) // len(samples))
    if not rms:
        raise ValueError('Silent recording')
    data = bytearray()
    fade = DAC // 100  # 10 ms at each cut
    for i, x in enumerate(samples):
        level = abs(x) * 24 / rms
        if level > 88:
            level = 88 + 39 * (level - 88) / (level - 88 + 39)
        value = round(level * min(fade, i, len(samples) - 1 - i) / fade)
        data.append(128 - value if x < 0 else 128 + value)
    return data


def generate(out):
    lengths = {}
    total = 0
    for key in KEYS:
        data = convert(read(AUDIO / f'{key}.WAV'))
        lengths[key] = len(data)
        # Z80 plays whole 256-byte pages. Only the last page needs silence.
        data.extend([128] * (-len(data) % 256))
        total += len(data) + 255 + 12 + len(key) + 2
        out.write(f'static const uint8_t voice_{key}[] __attribute__((aligned(256))) = {{\n')
        for i in range(0, len(data), 32):
            out.write('    ' + ','.join(map(str, data[i:i+32])) + ',\n')
        out.write('};\n')
    if total > BUDGET:
        raise ValueError(f'Voice data over budget: {total} bytes')
    out.write('static const VoiceClip voiceClips[] = {\n')
    for key, length in lengths.items():
        out.write(f'    {{"{key}", voice_{key}, {length}}},\n')
    out.write('};\n')
    print(f'Voice: {len(lengths)} clips, {sum(lengths.values()) / DAC:.3f} s, '
          f'{total:,} ROM bytes including worst-case alignment')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii', newline='\n') as header:
        generate(header)
