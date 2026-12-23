#!/usr/bin/env python3
"""Check live speech selection and duration in Genesis Plus GX, without RAM edits.

Run python3 -B genesis/tests/voice.py --hz 60 and repeat with --hz 50.
This observes the cartridge decoder. Audio output needs a separate check.
"""

import argparse
from pathlib import Path
import struct

import cartridge as gx
from cartridge import check
from crown import addresses
from longplay import console


CLIP = struct.Struct('>III')  # 68000 pointers to key and compressed data, DAC sample count


class Voice:
    def __init__(self, game, rom, symbols):
        self.game = game
        self.image = rom.read_bytes()
        clip = addresses(symbols, 'voiceClip')
        table = addresses(symbols, 'voiceClips')
        check(len(clip) == len(table) == 1, f'expected voiceClip and voiceClips in {symbols}')
        check(clip[0] & 0xff0000 == 0xff0000 and 0 < table[0] < len(self.image),
              'expected voiceClip in work RAM and voiceClips in ROM')
        game.symbols['voiceClip'] = clip[0] & 0xffff
        self.base = table[0]
        self.frame = self.pointer = 0
        self.key = None
        self.starts = []
        self.step()
        check(self.key is None, 'speech active at title after boot skip')

    def step(self, button=None):
        self.game.frames(1, button)
        self.frame += 1
        pointer = int.from_bytes(gx.ram_bytes(self.game, 'voiceClip', 4), 'big')
        if pointer == self.pointer:
            return
        self.pointer = pointer
        if not pointer:
            self.key = None
            return
        check(self.base <= pointer <= len(self.image) - CLIP.size and
              (pointer - self.base) % CLIP.size == 0, f'invalid voiceClip {pointer:#x}')
        name, data, length = CLIP.unpack_from(self.image, pointer)
        end = self.image.find(b'\0', name)
        # Four 2-bit codes at 4 kHz expand to six DAC samples per packed
        # byte. The last byte can contain a partial group.
        size = (length + 5) // 6
        check(0 < name < end and 0 < data < data + size <= len(self.image),
              f'invalid VoiceClip record at {pointer:#x}')
        self.key = self.image[name:end].decode('ascii')
        self.starts.append((self.frame, self.key))
        self.duration = length * self.game.hz / 6000

    def press(self, button, expected=None):
        # Check starts during the redraw as well as the settled page. A new
        # page of the same line must keep the original playback position.
        before = len(self.starts)
        new = [expected] if expected and expected != self.key else []
        for i in range(28):
            self.step(button if i < 2 else None)
        starts = [key for _, key in self.starts[before:]]
        check(self.key == expected and starts == new,
              f'frame {self.frame} after {button}: expected {expected}, '
              f'got {self.key}, starts {self.starts[before:]}')

    def finish(self):
        start, key = self.starts[-1]
        nominal = self.duration
        # Allow DAC clock differences, buffered audio and multi-frame uploads.
        while self.key == key and self.frame - start < nominal * 1.2:
            self.step()
        elapsed = self.frame - start
        check(self.key is None and abs(elapsed - nominal) < nominal * 0.03,
              f'{key}: expected about {nominal:.1f} frames, got {elapsed}, active {self.key}')
        print(f'{self.game.hz} Hz: {key} finished after {elapsed} frames (nominal {nominal:.1f})')


def intro(v, title):
    # src/intro/intro.c Anim_Play: WAV numbers are CD track minus one.
    # INTRO_11 plays once, ignoring the two later CD sequence offsets.
    # Each pair is a one-based animation frame and a WAV number.
    reels = (
        (196, [(100, 2), (143, 3)]),
        (500, [(5, 22), (74, 7), (90, 23), (118, 8), (137, 13), (177, 18),
               (205, 9), (222, 14), (242, 19), (260, 15), (293, 20), (327, 10),
               (344, 16), (375, 4), (427, 11)]),
        (180, [(5, 17), (44, 21), (66, 5), (115, 12), (153, 6)]),
    )
    hz = v.game.hz
    v.press('up')
    start = v.frame
    v.press('a')
    for _ in range(140 * hz):  # five reels, about 130 seconds
        v.step()
    # Delays in sixtieths, allowing a second for setup and reel changes.
    offset = 9 * 60 + 67 * 17
    expected = []
    for frames, events in reels:
        expected.extend(((offset + 7 * (frame - 1)) / 60, f'INTRO_{n:02d}') for frame, n in events)
        offset += frames * 7
    check(len(v.starts) == len(expected), f'unexpected intro speech: {v.starts}')
    for (frame, key), (seconds, cue) in zip(v.starts, expected):
        elapsed = (frame - start) / hz
        check(key == cue and abs(elapsed - seconds) < 1,
              f'expected {cue} near {seconds:.2f}s, got {key} at {elapsed:.2f}s')
    check(v.key is None and v.game.screen() == title, 'full intro: expected title without speech')
    v.press('up')
    v.press('a')
    for _ in range(50 * hz):
        v.step()
        if v.key:
            break
    check(v.key == 'INTRO_02', f'expected first speech on replay, got {v.key}')
    v.press('start')
    check(v.game.screen() == title, 'skipping during speech did not restore title')


def ending(v, title):
    # Let the 9 + 6 second panels advance without input. The first WAV
    # must play to its natural end across the automatic page turn.
    v.press('right')
    v.press('down')
    v.press('a', 'ST_28_OLD_0')
    v.finish()
    for _ in range(v.game.hz):
        v.step()
        if v.key:
            break
    check(v.key == 'ST_29_OLD_0', 'missing final picture narration')
    v.finish()
    v.press('b')
    check(v.game.screen() == title, 'timed ending did not return to title')

    for skip in ('b', 'start'):
        v.press('right')
        v.press('down')
        v.press('a', 'ST_28_OLD_0')
        if skip == 'start':
            v.press('a')  # skipping ahead ends the shared two-page recording
            v.press('a', 'ST_29_OLD_0')
            v.press('start')
            gx.PanelStyle(title).footer(v.game.screen(), 'credits')
        v.press('b')
        check(v.game.screen() == title, f'ending {skip}: failed to return to title')


def opening(v, title):
    v.press('a', 'ST_30_OLD')
    v.press('b')
    check(v.game.screen() == title, 'B at Victoria did not restore title')
    v.press('a', 'ST_30_OLD')
    # Delay the page turn enough that restarting the clip with the same
    # pointer would measurably extend its total duration.
    for _ in range(int(v.duration / 3)):
        v.step()
        check(v.key == 'ST_30_OLD', 'Victoria narration ended before the page turn')
    v.press('a', 'ST_30_OLD')
    v.press('a', 'ST_30_OLD')
    v.finish()
    for _ in range(3):  # last two pages stay quiet, station choice
        v.press('a')
    v.press('b', 'ST_30_OLD')  # re-enter the narration on its last page
    v.press('a')
    v.press('a')  # London

    # Holland Street, hotel, Goldberg, call home and walk to Fat Man's.
    # Ben has no recordings; both narrator lines span several travel pages.
    hotel = [None] * 7 + ['MILLIONAIRE', 'THANKS_FOR_KEY', 'ST_31_OLD_0',
                          'ST_31_OLD_0', 'ST_31_MATT_0'] + ['ST_31_OLD_1'] * 3 + [None] * 5
    check(len(hotel) == len(gx.HOTEL), 'hotel route changed')
    for button, key in zip(gx.HOTEL, hotel):
        v.press(button, key)

    # Briggs's three speeches lack WAVs. Back out of Matt's first reply,
    # replay it to completion, then interrupt the second with the next page.
    v.press('a')
    v.press('a')
    v.press('a', 'BRIGGS_MATT_1')
    v.press('b')
    v.press('a', 'BRIGGS_MATT_1')
    v.finish()
    v.press('a')
    v.press('a')
    v.press('a', 'BRIGGS_MATT_2')
    v.press('a')
    v.press('a')
    v.press('a')
    gx.PanelStyle(title).selection(v.game.screen(), 'Briggs choice', 80)
    v.press('a')
    v.press('a')
    last = v.game.screen()
    v.press('a', 'AFTER_MEETING_BRIGGS')
    v.press('b')
    check(v.game.screen() == last, 'B after accepting did not restore Briggs')
    v.press('a', 'AFTER_MEETING_BRIGGS')
    v.press('a')
    v.press('b')
    check(v.game.screen() == title, 'organization did not return to title')


def run(core, rom, symbols, hz):
    with console(core, rom, symbols, hz) as (game, title):
        voice = Voice(game, rom, symbols)
        intro(voice, title)
        ending(voice, title)
        opening(voice, title)
        print(f'{hz} Hz: 22 intro cues, skips, epilogue, Victoria, hotel and pub speech OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
