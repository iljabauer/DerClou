#!/usr/bin/env python3
"""Pack the German CD speech as mono 4 kHz, 2-bit adaptive DPCM."""

import argparse
import array
import math
import operator
from pathlib import Path
import sys
import wave

AUDIO = Path(__file__).resolve().parents[2] / 'gamedata' / 'AUDIO'
EXCLUDE = {'MATT_STAYS_HOLY', 'POLI_MATT_3', 'POLI_MATT_4'}
SOURCE = 22050
DAC = 6000
HANDLE = SOURCE * 80 // 1000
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
    first = next((i for i, x in enumerate(pcm) if abs(x) >= 350), None)
    if first is None:
        raise ValueError(f'{path}: silent clip')
    last = next(i for i, x in enumerate(reversed(pcm)) if abs(x) >= 350)
    return pcm[max(0, first - HANDLE):len(pcm) - max(0, last - HANDLE)]


def kernel(phase):
    # 22050:4000 = 441:80. Fractional-delay low-pass, Hann window, Q16
    # coefficients so that resampling and subsequent decisions use integers.
    weights = []
    cutoff = 2 * math.pi * 1750 / SOURCE
    for tap in range(-27, 29):
        x = tap - phase / 80
        sinc = math.sin(cutoff * x) / x if x else cutoff
        weights.append(sinc * (1 + math.cos(math.pi * x / 28)))
    scale = 65536 / sum(weights)
    return [round(x * scale) for x in weights]


FILTERS = [kernel(phase) for phase in range(80)]


def resample(pcm, length):
    # The initial sample is implicit silence. Each packed byte interpolates
    # four more samples into six DAC values, including the final partial byte.
    src = [0] * 27 + pcm.tolist() + [0] * 56
    samples = [0]
    for n in range(1, (length + 5) // 6 * 4 + 1):
        start, phase = divmod(n * 441, 80)
        total = sum(map(operator.mul, src[start:start + 56], FILTERS[phase]))
        samples.append((total + 32768) >> 16)
    return samples


def normalize(samples):
    # Aim for 27 DAC counts RMS before peak limiting. Use a soft knee at
    # 80 counts so occasional plosives don't set the level of a whole scene.
    # One DAC count corresponds to 64/3 predictor units (see voice.c).
    rms = math.isqrt(sum(x*x for x in samples) // len(samples))
    gain = (27 * 64 * 256) // (3 * max(1, rms))
    knee, headroom = 1707, 725
    for i, x in enumerate(samples):
        v = (abs(x) * gain + 128) >> 8
        if v > knee:
            v = knee + headroom * (v - knee) // (v - knee + headroom)
        samples[i] = -v if x < 0 else v
    # 6 ms attack, 16 ms quadratic release. BYE ends mid-sound, so leave
    # time for the adaptive step size to decay as the waveform fades.
    for i in range(min(24, len(samples))):
        samples[i] = samples[i] * i // 24
    for i in range(min(64, len(samples))):
        samples[-1-i] = samples[-1-i] * i * i // 4096


def steps():
    # Adapt quickly after silence, then in smaller relative steps. The
    # maximum small residual is less than a quarter of the predictor range
    # on either side of centre, so it is always safe without DAC saturation.
    sizes = [1]
    while sizes[-1] * 1.03 <= 660:
        sizes.append(max(sizes[-1] + 4, sizes[-1] * 1.03))
    return [(round(size), round(3.25 * size), max(i - 1, 0), min(i + 4, len(sizes) - 1))
            for i, size in enumerate(sizes)]


STEPS = steps()


def encode(samples):
    data = bytearray()
    value = state = packed = 0
    for i in range(1, len(samples)):
        small, large, down, up = STEPS[state]
        prediction = value - (value >> 2)
        diff = samples[i] - prediction
        code = 0
        if diff < 0:
            code = 2
            small, large = -small, -large
        # Bit 1 is the sign. Bit 0 selects the larger residual and
        # increases the next step size. Restrict reconstructed PCM to 0..255.
        if abs(diff) * 2 > abs(small + large) and -2740 <= prediction + large <= 2721:
            code |= 1
            state = up
            value = prediction + large
        else:
            state = down
            value = prediction + small
        packed = (packed << 2) | code
        if not i % 4:
            data.append(packed)
            packed = 0
    return data


def generate(out):
    # Fold the unsigned predictor's DC bias (2740 / 4) into the deltas.
    out.write('static const VoiceStep voiceSteps[] = {\n')
    for small, large, down, up in STEPS:
        for delta, state in ((small, down), (large, up), (-small, down), (-large, up)):
            out.write(f'    {{{685 + delta}, {state * 4}}},\n')
    out.write('};\n')
    clips = {}
    total = len(STEPS) * 4 * 4
    paths = {p.stem: p for p in AUDIO.glob('*.WAV') if p.stem not in EXCLUDE}
    if len(paths) != 145 or any(f'INTRO_{i:02}' not in paths for i in range(2, 24)):
        raise ValueError('Expected 145 CD cues including INTRO_02..23')
    for key in sorted(paths):
        pcm = read(paths[key])
        length = (len(pcm) * DAC + SOURCE // 2) // SOURCE
        samples = resample(pcm, length)
        normalize(samples)
        data = encode(samples)
        clips[key] = length
        # 12-byte 68000 record, NUL-terminated key and packed data, rounded
        # separately for even alignment (the linker can also merge strings).
        total += 12 + len(key) + 1 + (len(key) + 1) % 2 + len(data) + len(data) % 2
        out.write(f'static const uint8_t voice_{key}[] = {{\n')
        for i in range(0, len(data), 32):
            out.write('    ' + ','.join(map(str, data[i:i+32])) + ',\n')
        out.write('};\n')
    if total > BUDGET:
        raise ValueError(f'Voice data over budget: {total} bytes')
    out.write('static const VoiceClip voiceClips[] = {\n')
    for key, length in clips.items():
        out.write(f'    {{"{key}", voice_{key}, {length}}},\n')
    out.write('};\n')
    print(f'Voice: {len(clips)} clips, {sum(clips.values()) / DAC:.3f} s, '
          f'{total:,} ROM bytes including tables and keys')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii', newline='\n') as header:
        generate(header)
