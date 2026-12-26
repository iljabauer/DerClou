#!/usr/bin/env python3
"""Play each linked score through the first wrap in Genesis Plus GX.

On the idle title, redirect the score pointers in work RAM to a song and
its final zero byte. The normal wrap code initializes and plays that song.
This tests synth output and timing independently of scene selection.
"""

import argparse
import ctypes as C
from math import sqrt
import os
from pathlib import Path
from statistics import mean
import struct
import subprocess
from tempfile import TemporaryDirectory

import cartridge as gx
from music import build_desktop, music


def energy_trace(directory, name):
    log = directory / 'energy'
    result = subprocess.run([directory / 'desktop', music.SOUNDS / (name + '.BK'), log],
                            stdout=subprocess.PIPE, text=True, check=True)
    header, first, *_, repeat = result.stdout.splitlines()
    samples, hz = map(int, header.split()[:2])
    start, end = int(first.split()[0]), int(repeat.split()[1])
    return samples / hz, [float(p) for p in log.read_text().splitlines()[start:end]]


def envelope(reference, power, step):
    # Compare RMS over four HSC ticks, aligning to frame boundaries. Drop
    # the first second (release from previous cue) and partial end window.
    a, b = [], []
    for t in range(20, len(reference) - 4, 4):
        a.append(sqrt(mean(reference[t:t+4])))
        b.append(sqrt(mean(power[round(t*step):round((t+4)*step)])))
    ma, mb = mean(a), mean(b)
    covariance = sum((x-ma)*(y-mb) for x, y in zip(a, b))
    return covariance / sqrt(sum((x-ma)**2 for x in a) * sum((y-mb)**2 for y in b))


def run(core, rom, symbols, hz, selected):
    addresses = {}
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3:
            addresses[fields[2].split('.')[0]] = int(fields[0], 16)
    binary = rom.read_bytes()
    clock, lines = (53203424, 313) if hz == 50 else (53693175, 262)
    fps = clock / (lines * 3420)
    table = addresses['palNotes' if hz == 50 else 'ntscNotes']
    patches, tones = {}, {}
    offset = 0
    with TemporaryDirectory() as directory:
        build_desktop(Path(directory))
        game = gx.Console(core, hz, {}, directory)
        lib = game.core
        peaks, power = [], []

        @C.CFUNCTYPE(C.c_size_t, C.c_void_p, C.c_size_t)
        def capture(data, count):
            samples = (C.c_short * (2 * count)).from_address(data)[:]
            peaks.append(max(max(samples), -min(samples)) if count else 0)
            power.append(sum(x*x for x in samples) / max(1, len(samples)))
            return count

        lib.retro_set_audio_sample_batch(capture)
        lib.retro_init()
        info = gx.GameInfo(os.fsencode(rom), None, 0, None)
        loaded = False
        try:
            loaded = lib.retro_load_game(C.byref(info))
            gx.check(loaded and lib.retro_get_region() == (hz == 50), 'wrong ROM or region')
            lib.retro_set_controller_port_device(0, gx.PAD_6_BUTTON)
            ram = game.memory(gx.SYSTEM_RAM)
            game.frames(120)
            game.tap('start', wait=45)
            title = game.screen()
            gx.PanelStyle(title).notices(title)

            def put(name, value):
                struct.pack_into('=2H', ram, addresses[name] & 65535, value >> 16, value & 65535)

            def cursor():
                hi, lo = struct.unpack_from('=2H', ram, addresses['row'] & 65535)
                return (hi << 16) | lo

            for name in music.CHANNELS:
                stream, pitches = music.pack(name, patches, tones)
                start = addresses['score_' + name]
                end = start + len(stream) - 1
                notes = table + offset
                offset += len(pitches) * 2
                if selected and name not in selected:
                    continue
                gx.check(binary[start:end + 1] == stream, f'{name}: stale ROM')
                put('song', start)
                put('notes', notes)
                put('row', end)
                struct.pack_into('=H', ram, addresses['untilRow'] & 65535, 13 if hz == 50 else 333)
                interval, reference = energy_trace(Path(directory), name)
                target = len(reference) * interval * fps
                peaks.clear()
                power.clear()
                game.frames(1)
                first = cursor()
                gx.check(start < first < end, f'{name}: no first row')
                previous = first
                for frame in range(1, int(target) + 4):
                    game.frames(1)
                    current = cursor()
                    if current < previous:
                        break
                    previous = current
                gx.check(previous == end and current == first and abs(frame - target) <= 1.1,
                         f'{name} {hz} Hz: expected wrap at {target:.2f} frames, got {frame}')
                gx.check(len(power) == frame + 1, 'expected one audio batch per GX frame')
                peak = max(peaks[hz:])
                gx.check(100 < peak < 32767, f'{name}: silent or clipped audio, peak {peak}')
                correlation = envelope(reference, power, interval * fps)
                print(f'{name:8} {hz} Hz {frame:5} frames {frame / fps:8.3f}s '
                      f'({frame - target:+.3f} frame), peak {peak}, RMS r={correlation:.3f}', flush=True)
        finally:
            if loaded:
                lib.retro_unload_game()
            lib.retro_deinit()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), required=True)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    parser.add_argument('scores', nargs='*', type=str.upper)
    args = parser.parse_args()
    if set(args.scores) - music.CHANNELS.keys():
        parser.error('unknown score')
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz, args.scores)
