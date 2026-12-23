#!/usr/bin/env python3
"""Compare the spoken arrival in the GX stereo mix with the supplied recording."""

import argparse
from array import array
import ctypes as C
import math
import sys
import wave

import cartridge as gx
from longplay import console


def envelope(samples, rate):
    """RMS in 20 ms windows. Suppress DC offsets in the analog emulation."""
    width = rate // 50
    result = []
    for pos in range(0, len(samples) - width + 1, width):
        block = samples[pos:pos + width]
        mean = sum(block) / width
        result.append(math.sqrt(sum(x * x for x in block) / width - mean * mean))
    return result


def correlation(a, b):
    x, y = sum(a) / len(a), sum(b) / len(b)
    power = sum((v - x)**2 for v in a) * sum((v - y)**2 for v in b)
    return sum((u - x) * (v - y) for u, v in zip(a, b)) / math.sqrt(power) if power else 0


def run(hz):
    with wave.open(str(gx.TESTS.parents[1] / 'gamedata/AUDIO/ST_30_OLD.WAV')) as src:
        samples = array('h', src.readframes(src.getnframes()))
        if sys.byteorder == 'big':
            samples.byteswap()
        original = envelope(samples, src.getframerate())

    stereo = array('h')

    @C.CFUNCTYPE(C.c_size_t, C.c_void_p, C.c_size_t)
    def collect(data, frames):
        stereo.frombytes(C.string_at(data, 4 * frames))
        return frames

    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        game.core.retro_set_audio_sample_batch(collect)
        game.frames(2, 'a')
        game.frames(hz * 41)

    # GX's libretro port mixes at 44.1 kHz. Leave the station score and
    # animation running for the whole line, with no controller input.
    actual = envelope(stereo[::2], 44100)
    gx.check(len(actual) > 2000, 'missing GX audio')
    # Match the first, middle and last phrases separately. The Z80 clock,
    # time spent servicing the FM registers and bus contention affect speed.
    offsets = []
    for start in (50, 800, 1550):
        reference = original[start:start + 300]
        match, offset = max((correlation(reference, actual[i:i+300]), i - start)
                            for i in range(start - 50, start + 51))
        print(f'{hz} Hz, {start // 50}s: envelope r={match:.3f}, offset {20 * offset} ms')
        gx.check(match > 0.7, 'GX mix does not follow the original narration')
        offsets.append(offset)
    gx.check(abs(offsets[-1] - offsets[0]) <= 15, 'over 1% drift over 30 seconds')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
