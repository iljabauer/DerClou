#!/usr/bin/env python3
"""Verify score changes, speech and PCM effects during the Sabien route in GX."""

import argparse
from pathlib import Path
import struct
from unittest.mock import patch

import cartridge as gx
import longplay
import sabien
from crown import addresses


def run(core, rom, symbols, hz):
    scores = {}
    pcm = {}
    song = pending = None
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) != 3:
            continue
        address, kind, name = fields
        name = name.split('.')[0]
        if name.startswith('score_'):
            scores[int(address, 16)] = name[6:]
        if name.startswith('pcm_'):
            pcm[int(address, 16)] = name[4:]
        if name == 'pending' and kind.lower() == 'b':
            pending = int(address, 16) & 65535
        if name == 'song' and kind.lower() == 'b':
            song = int(address, 16) & 65535
    gx.check(song is not None and len(scores) == 31, 'missing music symbols')
    gx.check(pending is not None and len(pcm) == 11, 'missing sample symbols')
    clock = longplay.world_offset(symbols) + 4 + 8 * 42
    pointer, = addresses(symbols, 'voiceClip')
    image = rom.read_bytes()
    changes = []
    effects = []
    voices = []

    class Listener(gx.Console):
        sample_end = None
        clip = 0
        overlap = False

        def read_long(self, offset):
            high, low = struct.unpack_from('=2H', self.ram, offset)
            return high * 65536 + low

        def frames(self, count, button=None):
            for _ in range(count):
                super().frames(1, button)
                track = scores.get(self.read_long(song))
                if track and (not changes or changes[-1][0] != track):
                    changes.append((track, self.read_long(clock)))
                record = self.read_long(pointer & 65535)
                if record != self.clip:
                    self.clip = record
                    if record:
                        key, = struct.unpack_from('>I', image, record)
                        voices.append(image[key:image.index(b'\0', key)].decode('ascii'))
                # pending.data advances as the 68000 fills the Z80 ring.
                length, = struct.unpack_from('=H', self.ram, pending + 4)
                end = self.read_long(pending) + length
                if length and end != self.sample_end:
                    start = max(address for address in pcm if address < end)
                    effects.append(pcm[start])
                self.sample_end = end if length else None
                if record and length and effects[-1] == 'BLAST' and voices[-1] == 'ST_17_OLD_1':
                    Listener.overlap = True

    with patch.object(gx, 'Console', Listener):
        sabien.run(core, rom, symbols, hz)
    names = [name for name, _ in changes]
    # Ignore the kiosk's separate planner and its retries. From Tante Emma
    # through the Tower, the longest nominal track in each fixture is Matt's.
    pairs = [i for i, name in enumerate(names) if name == 'BRUCH2' and i > names.index('MALOYA')]
    gx.check(len(pairs) == 9, 'expected nine crew replays before Starford')
    print(f'{hz} Hz: BRUCH2 at', [changes[i][1] for i in pairs])
    for i, duration in zip(pairs, (172, 243, 383, 153, 80, 156, 175, 358, 2119)):
        gx.check(names[i-2:i] == ['HOTEL', 'BRUCH1'], f'wrong opening at {i}')
        # A VBlank can fall during a tick or after two ticks at x32.
        tick = changes[i][1]
        gx.check(abs(tick - (duration // 5 + 1)) <= 1, f'BRUCH2 at {tick} for {duration}')
    gx.check('SABIEN' in names[pairs[3]:pairs[4]] and 'SOUTH' in names[pairs[7]:pairs[8]],
             'missing Sabien or Southampton score')
    gx.check({'SND21', 'SND22', 'SND23', 'SND25', 'SND26', 'SND27', 'SND28'} <= set(names),
             'missing Profi street score')
    gx.check(names[-4:] == ['HOTEL', 'FINAL', 'END', 'TITLE'], 'wrong Starford or ending score')
    print(f'{hz} Hz: PCM', ' '.join(effects))
    gx.check(effects.count('CAR') >= 9 and effects.count('BLAST') == 1,
             'missing chase or Jaguar explosion')
    print(f'{hz} Hz: voice', ' '.join(voices))
    expected = ['ST_30_OLD', 'ST_31_OLD_0', 'ST_31_MATT_0', 'ST_31_OLD_1',
                'BRIGGS_MATT_1', 'BRIGGS_MATT_2', 'AFTER_MEETING_BRIGGS']
    if hz == 60:  # PAL uses the police report shortcut to the dealer.
        expected += ['LOBHUDEL', 'CALL_MATT_0', 'SAILOR_MATT_0', 'SAILOR_OLD_MATT_0']
    expected += ['FAHNDUNG', 'READ_TIMES_0', 'GROVE_MATT_0', 'ST_3_OLD_0', 'ST_13_OLD_0',
                 'ST_17_OLD_1', 'ST_18_OLD_0', 'ST_24_MATT_2', 'ST_25_OLD_1', 'ST_26_OLD_1',
                 'ST_27_OLD_0']
    sequence = iter(voices)
    for key in expected:
        gx.check(voices.count(key) == 1 and key in sequence, f'missing, repeated or late voice: {key}')
    gx.check('ST_25_OLD_0' not in voices, 'Crown narration during empty escape')
    gx.check(voices[:2] == ['ST_28_OLD_0', 'ST_29_OLD_0'], 'wrong solo preview')
    gx.check(voices[-2:] == ['ST_27_OLD_0', 'ST_29_OLD_0'], 'wrong Sabien epilogue')
    gx.check(Listener.overlap, 'missing Jaguar effect under speech')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
