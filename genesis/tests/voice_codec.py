#!/usr/bin/env python3
"""Convert the CD speech privately and compare the C stream to the WAVs."""

import array
import math
import operator
import os
from pathlib import Path
import statistics
import subprocess
import sys
import wave

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis/voice-codec'


def source(path):
    with wave.open(str(path), 'rb') as wav:
        assert wav.getparams()[:3] == (1, 2, 22050)
        pcm = array.array('h', wav.readframes(wav.getnframes()))
        if sys.byteorder == 'big':
            pcm.byteswap()
    if not path.stem.startswith('INTRO_'):
        start = next(i for i, x in enumerate(pcm) if abs(x) >= 350)
        tail = next(i for i, x in enumerate(reversed(pcm)) if abs(x) >= 350)
        pcm = pcm[max(0, start - 1764):len(pcm) - max(0, tail - 1764)]
    return pcm


def quality(path, pcm, output):
    # Independent reference: five-sample moving average at the nearest
    # source frame to each DAC time (22050:6000 = 147:40). Compare shape
    # separately from loudness because gain and peak limiting vary by clip.
    positions = ((i * 147 + 20) // 40 for i in range(len(output)))
    ref = [sum(pcm[max(0, j - 2):j + 3]) for j in positions]
    signal = [x - 128 for x in output]
    energy = sum(map(operator.mul, signal, signal))
    rms = math.sqrt(energy / len(signal))
    assert 16 < rms < 30, (path, rms)
    assert output[0] == 128 and abs(signal[-1]) <= 8, path
    correlation = sum(map(operator.mul, ref, signal)) / math.sqrt(
        energy * sum(map(operator.mul, ref, ref)))
    assert correlation > 0.70, (path, correlation)
    return rms, correlation


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, '-B', ROOT / 'tools/genesis/convert_voice.py',
                    'voice_data.h'], cwd=BUILD, check=True)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-I', BUILD, Path(__file__).resolve().with_suffix('.c'),
                    '-o', 'codec'], cwd=BUILD, check=True)
    stream = subprocess.check_output([BUILD / 'codec'], cwd=BUILD)
    paths = {p.stem: p for p in (ROOT / 'gamedata/AUDIO').glob('*.WAV')
             if p.stem not in {'MATT_STAYS_HOLY', 'POLI_MATT_3', 'POLI_MATT_4'}}
    assert len(paths) == 145
    levels, scores = [], []
    pos = 0
    for key in sorted(paths):
        pcm = source(paths[key])
        length = round(len(pcm) * 6000 / 22050)
        rms, corr = quality(paths[key], pcm, stream[pos:pos + length])
        pos += length
        levels.append(rms)
        scores.append(corr)
    assert pos == len(stream)
    assert statistics.mean(scores) > 0.92
    print(f'{len(paths)} clips, {pos:,} DAC samples, RMS {min(levels):.1f}–{max(levels):.1f}, '
          f'source correlation {statistics.mean(scores):.3f} (min {min(scores):.3f})')
    print('Capacities 0–176, interpolation, EOF, stop and replacement OK')


if __name__ == '__main__':
    main()
