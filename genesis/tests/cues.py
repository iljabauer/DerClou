#!/usr/bin/env python3
"""Verify score changes and PCM effects during the Sabien route in GX."""

import argparse
from pathlib import Path
import struct
from unittest.mock import patch

import cartridge as gx
import longplay
import sabien
from alternate import WALK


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
        gx.check(not name.startswith(('voice_', 'voiceClip')), 'linked speech data: ' + name)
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
    changes = []
    effects = []
    exits = []
    blasts = []

    class Listener(gx.Console):
        sample_end = None
        last_button = None
        since_button = 0
        exit_frames = 0

        def read_long(self, offset):
            high, low = struct.unpack_from('=2H', self.ram, offset)
            return high * 65536 + low

        def frames(self, count, button=None):
            if count and button:
                self.last_button = button
                self.since_button = 0
            for _ in range(count):
                super().frames(1, button)
                self.since_button += 1
                track = scores.get(self.read_long(song))
                # The crew clock is frozen through ACTION. Keep measuring
                # VBlanks until the replay score gives way to settlement.
                if track in ('BRUCH2', 'FINAL'):
                    status = struct.unpack_from('=H', self.ram, self.clock() + 16)[0] & 255
                    if status == 1:
                        self.exit_frames += 1
                elif self.exit_frames:
                    exits.append((self.ticks(), self.exit_frames))
                    self.exit_frames = 0
                if track and (not changes or changes[-1][0] != track):
                    if track == 'BRUCH1':
                        gx.check(self.last_button == 'a', 'burglary music before A confirmation')
                    changes.append((track, self.ticks()))
                # pending.data advances as the 68000 fills the Z80 ring.
                length, = struct.unpack_from('=H', self.ram, pending + 4)
                end = self.read_long(pending) + length
                if length and end != self.sample_end:
                    start = max(address for address in pcm if address < end)
                    effects.append((pcm[start], self.ticks()))
                    if pcm[start] == 'BLAST':
                        blasts.append((self.last_button, self.since_button))
                self.sample_end = end if length else None

    with patch.object(gx, 'Console', Listener):
        sabien.run(core, rom, symbols, hz)
    names = [name for name, _ in changes]
    # The full planner uses the crew clock from the kiosk through the Tower.
    replays = [i for i, name in enumerate(names) if name == 'BRUCH2']
    gx.check(len(replays) == 10, 'expected ten crew replays before Starford')
    kiosk, *pairs = replays
    # The first chapter and Briggs's call lead home with the cash unsold.
    # Only the later walk past the sailor takes Matt to Maloya.
    gx.check(names[kiosk+1:kiosk+6] == ['OK', 'FAHNDUNG', 'HOTEL', 'STREET1', 'MALOYA']
             and kiosk < names.index('MALOYA') < pairs[0], 'wrong kiosk report or dealer sequence')
    print(f'{hz} Hz: BRUCH2 at', [changes[i][1] for i in replays])
    durations = (214, 172, 243, 383, 153, 80, 156, 175, 358, 2119)
    for i, duration in zip(replays, durations):
        gx.check(names[i-2] == 'HOTEL' and changes[i-1] == ('BRUCH1', 0),
                 f'expected hotel music through review, then BRUCH1 at commitment: {changes[i-2:i]}')
        # A VBlank can fall during a tick or after two ticks at x32.
        tick = changes[i][1]
        gx.check(abs(tick - (duration // 5 + 1)) <= 1, f'BRUCH2 at {tick} for {duration}')
        # Tower skips the ordinary investigation and returns to Southampton.
        following = 'SOUTH' if i == replays[-1] else 'FAHNDUNG'
        result = [('OK', duration + 1), (following, duration + 1)]
        gx.check(changes[i+1:i+3] == result, f'expected {result}, got {changes[i+1:i+3]}')
    gx.check('SABIEN' in names[pairs[3]:pairs[4]] and 'SOUTH' in names[pairs[7]:pairs[8]],
             'missing Sabien or Southampton score')
    # Cycling targets in the hotel no longer plays the facade music. Only
    # Baker Street, Madame Tussaud and Downing Street are on this route.
    for i, score in enumerate(('SND25', 'SND23', 'SND28'), 3):
        gx.check(score in names[pairs[i-1]:pairs[i]], f'missing {score} before job {i+2}')
    gx.check(names[-4:] == ['HOTEL', 'FINAL', 'END', 'TITLE'],
             f'wrong Starford or ending score: {changes[-5:]}')
    print(f'{hz} Hz: PCM', ' '.join(cue for cue, _ in effects))
    work = [cue for cue, _ in effects if cue in ('TOOL', 'DOOR', 'TILL', 'LOOT', 'CAR')]
    gx.check(work[:6] == ['TOOL', 'DOOR', 'TOOL', 'TILL', 'LOOT', 'CAR'],
             f'wrong kiosk work and chase effects: {work[:6]}')
    chases = [tick for cue, tick in effects if cue == 'CAR']
    gx.check(chases == [duration + 1 for duration in durations[:-1]], f'wrong chase ticks: {chases}')
    gx.check([tick for cue, tick in effects if cue == 'BLAST'] == [359], 'wrong Jaguar explosion')
    print(f'{hz} Hz: terminal tick and frames to score change {exits}; Jaguar blast {blasts}')
    gx.check([tick for tick, _ in exits] == [d+1 for d in durations] + [6090],
             f'wrong terminal ticks during escape: {exits}')
    gx.check(all(frames >= 2 * hz for _, frames in exits[:-1]) and
             exits[-1][1] >= (280 * hz + 59) // 60, 'replay music stopped before escape pictures')
    # C skips the preceding narration. The explosion must sound at the
    # first flash, before the fire at 350/60 s and before the next page.
    button, delay = blasts[0]
    gx.check(button == 'c' and 150 * hz // 60 <= delay < 350 * hz // 60,
             f'Jaguar blast outside the flash: {blasts}')

    # Visit the other five Profi facades by taxi from the V1 walk checkpoint.
    with patch.object(gx, 'Console', Listener), longplay.console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, WALK)
        longplay.taps(game, 'DAADA')  # hotel room → Holland Street → taxi
        for route, score in (('DA', 'SND21'),     # Bulstrode
                             ('DAD3A', 'SND24'),  # Buckingham Palace
                             ('DAD3A', 'SND22'),  # Tate Gallery
                             ('DARDA', 'SND27'),  # Westminster Abbey
                             ('DAD2A', 'SND26')):  # Postzug
            longplay.taps(game, route)
            gx.check(scores.get(game.read_long(song)) == score, f'missing facade score {score}')
        longplay.taps(game, 'AAAABB')  # Victoria Station → Holland → hotel → title
        gx.check(game.screen() == title, 'Profi music trip did not return to title')
    print(f'{hz} Hz: all eight Profi facade scores OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
