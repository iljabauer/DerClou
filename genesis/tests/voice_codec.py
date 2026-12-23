#!/usr/bin/env python3
"""Check the cartridge's aligned PCM pages against the original WAVs after building."""

import array
import math
import operator
import statistics
import sys
import wave

import cartridge as gx
from voice import CLIP, addresses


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
    # Independent linear reference at each 14.7 kHz sample time.
    dc = sum(pcm) // len(pcm)
    ref = [pcm[3*i//2] + pcm[(3*i+1)//2] - 2*dc for i in range(len(output))]
    signal = [x - 128 for x in output]
    energy = sum(map(operator.mul, signal, signal))
    rms = math.sqrt(energy / len(signal))
    assert 16 < rms < 30, (path, rms)
    assert output[0] == output[-1] == 128, path
    correlation = sum(map(operator.mul, ref, signal)) / math.sqrt(
        energy * sum(map(operator.mul, ref, ref)))
    assert correlation > 0.92, (path, correlation)
    return rms, correlation


def main():
    image = gx.ROM.read_bytes()
    table, = addresses(gx.SYMBOLS, 'voiceClips')
    keys = [f'INTRO_{i:02}' for i in range(2, 24)] + ['ST_30_OLD']
    names = {line.split()[2].split('.')[0] for line in gx.SYMBOLS.read_text().splitlines()
             if ' voice_' in line}
    assert names == {'voice_' + key for key in keys}
    levels, scores = [], []
    pos = 0
    for i, key in enumerate(keys):
        path = gx.TESTS.parents[1] / 'gamedata/AUDIO' / (key + '.WAV')
        pcm = source(path)
        name, start, length = CLIP.unpack_from(image, table + i * CLIP.size)
        assert image[name:image.index(b'\0', name)].decode() == key
        assert length == round(len(pcm) * 2 / 3)
        size = (length + 255) & ~255
        assert start % 256 == 0 and start + size <= len(image) <= 0x400000
        assert image[start + length:start + size] == bytes([128]) * (size - length)
        rms, corr = quality(path, pcm, image[start:start + length])
        pos += length
        levels.append(rms)
        scores.append(corr)
    assert statistics.mean(scores) > 0.98
    print(f'{len(keys)} clips, {pos:,} DAC samples, RMS {min(levels):.1f}–{max(levels):.1f}, '
          f'source correlation {statistics.mean(scores):.3f} (min {min(scores):.3f})')


if __name__ == '__main__':
    main()
