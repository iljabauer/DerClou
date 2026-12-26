#!/usr/bin/env python3
"""Play the generated cartridge headlessly with a local Genesis Plus GX libretro core.

Run after build-genesis.sh: python3 genesis/tests/cartridge.py [--core PATH]
Requires Python 3.9+ and the matching SGDK symbol.txt. No downloads or save files.
"""

import argparse
import csv
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
import ctypes as C
import multiprocessing
import os
from pathlib import Path
import re
import struct
import sys
from tempfile import TemporaryDirectory
from typing import NamedTuple


TESTS = Path(__file__).resolve().parent
BUILD = TESTS.parents[1] / 'build/genesis'
SUFFIX = {'darwin': 'dylib', 'win32': 'dll'}.get(sys.platform, 'so')
CORE = BUILD / f'test/genesis_plus_gx_libretro.{SUFFIX}'
ROM = BUILD / 'DerClou.bin'
SYMBOLS = BUILD / 'project/out/symbol.txt'

# Genesis Plus GX maps A/B/C to RetroPad Y/B/A and X/Y/Z to L/X/R.
BUTTONS = dict(a=1, b=0, c=8, x=10, y=9, z=11, start=3, up=4, down=5, left=6, right=7)
PAD_3_BUTTON = 257
PAD_6_BUTTON = 513
SYSTEM_RAM = 2
ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'
PASSWORD_MAX = 2240
INITIAL_RNG = 0x9e3779b9
RESULT_FRAMES = 45  # let the police calculation and result panel finish

# Six-button Victoria route. Keep historical migration and street passwords separate.
PREPARED = ('QAGTGDHESFABAAESDNBKATA4KUUPRAADKYUP4QCW46JAAPRSGGJAPASLKQABLJSX6J'
            'MCEGRQBKBHJKPXFPFNUFEX3JKBRDCKT332W36AAAA3QWVYAUYUZ')
PENDING = ('QJAFFUUJ4LFABAAESDEBKATA4KUUPRAADKYUP4QCSUW46JAVSXSGJAAAD6APASLKQA'
           'JJZ2KYDD2W4RBL2AX6JMBD2MRD4VGWTKXC5KVSVWCZY7RLWLBEFPBDDFK3GUSL4WUQ'
           'D2CADQHTJHUQ8JEAGSMZ9DF4UQ2CL2WV')
REGISTER = ('QJAGELT5BWFAKAANSD2AAYAWSJSPE2W3MGZSACE5KG7HBJFJKLPQEAK29BAK8AGSJF'
            'EZAAX6JFZJMDFXZEQY5U28W3XELPJY4N6E7RZXLFAXWEPFA4KHB6BABZD2WD3HRECA'
            'DJF59UBXLZLK5AKMWY')
HIRED = ('QJAE83AE4EFAKAANSD2AAYAWSJSPE2W3MGZSACE5KG7HBJFJKLPQEAK3ABAK8ALWAF'
         'EZAAX6JN86C5WFTU45UHMP3NRLN4UFGWMPGQCQZ54XCSL4CGUSPEVS8ASA5T6LB6VZ'
         'UBABWC793A4XMXE7SEXS95')
OBSERVED = ('QJAFQ6BZPGFAKAAPQ2VSJAAAAAAAZD2ABMFABJAABAAAAAASAAAAWXTCAV6AXJALKQ'
            'AEH99BFRCDHZAY76YUS48MNTXPEJJVLWVKYEMVLBL6KZE28GLBNYVKE6HSEAG6RCSR'
            'E76SJAPAZR8JGXL7KHNBFNRH')
EMMA = ('QSAJEFLJ2XDFAKAAPRAAD6K2EAAAAAAAMT6AAXUSAWAAASAAAAAJAAAAWASBALCALW'
        'AFEAEEJASZ96ESD96QQX6JN7DUEGFY2UVPFZEL6X6YUS48MNTXPEJJVN43XAXQE8GL'
        'BN4KHB6BACGFA3EPHSWEAC8QBSMZ9EDLXQWVYAUYQK')

# Campaign.met: newest introductions first, indexed from Matt (9801).
KIOSK_ORDER = (23, 20, 39, 24, 4, 43)
MALOYA_ORDER = (13, 21, *KIOSK_ORDER)

# Both old versions in a row migrate to the same host V3 password.
with (TESTS / 'reference/passwords.tsv').open(encoding='ascii') as fixtures:
    UPGRADES = {source: row['V3'] for row in csv.DictReader(fixtures, delimiter='\t')
                for source in (row['V1'], row['V2']) if source}


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


class State(NamedTuple):
    x: int
    y: int
    ticks: int
    count: int


START = State(44, 174, 0, 0)


def read_route():
    # Share the host test's SDL action-end fixtures, including cumulative ticks.
    source = (TESTS / 'kiosk.c').read_text(encoding='utf-8')
    rows = re.findall(r'\{(GO_\w+|OPEN_\w+|TAKE_CASH),([^{}]+)\}', source)
    check(len(rows) == 10, 'expected ten route entries in kiosk.c')
    route = []
    count = 0
    for action, fields in rows:
        n, ticks, x, y, _, _ = fields.split(',')
        count += int(n)
        button = action[3:].lower() if action.startswith('GO_') else 'a'
        route.append((button, State(int(x), int(y), int(ticks), count)))
    return route


def read_symbols(path):
    names = {'world', 'mission', 'campaign', 'passwordText', 'joyState', 'joyType', 'row'}
    offsets = {}
    for line in path.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2].partition('.lto_priv.')[0] in names:
            address = int(fields[0], 16)
            check(address & 0xff0000 == 0xff0000, f'not in work RAM: {line}')
            name = fields[2].partition('.lto_priv.')[0]
            check(name not in offsets, f'ambiguous RAM symbol: {name}')
            offsets[name] = address & 0xffff
    check(names == offsets.keys(), f'missing symbols {names - offsets.keys()} in {path}')
    return offsets


class GameInfo(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p),
                ('size', C.c_size_t), ('meta', C.c_char_p)]


class Console:
    def __init__(self, path, hz, symbols, directory):
        self.core = core = C.CDLL(str(path))
        self.hz = hz
        self.symbols = symbols
        self.mask = 0
        self.capture = False
        self.pixel_size = 2
        core.retro_get_memory_data.restype = C.c_void_p
        core.retro_get_memory_size.restype = C.c_size_t
        core.retro_load_game.restype = C.c_bool
        core.retro_run.restype = None
        options = {}
        directory = os.fsencode(directory)
        U, P, S, H = C.c_uint, C.c_void_p, C.c_size_t, C.c_int16

        @C.CFUNCTYPE(C.c_bool, U, P)
        def environment(cmd, data):
            if cmd in (9, 31):  # system/save directory
                C.cast(data, C.POINTER(C.c_char_p))[0] = directory
            elif cmd == 10:  # SET_PIXEL_FORMAT
                fmt = U.from_address(data).value
                self.pixel_size = 4 if fmt == 1 else 2
                return fmt in (0, 1, 2)
            elif cmd == 16:  # SET_VARIABLES: first option is the default
                values = C.cast(data, C.POINTER(C.c_char_p))
                i = 0
                while values[i]:
                    options[values[i]] = values[i + 1].partition(b'; ')[2].split(b'|')[0]
                    i += 2
                options[b'genesis_plus_gx_region_detect'] = b'pal' if hz == 50 else b'ntsc-u'
            elif cmd == 15:  # GET_VARIABLE
                variable = C.cast(data, C.POINTER(C.c_char_p))
                variable[1] = options.get(variable[0])
                return variable[1] is not None
            elif cmd == 17:  # GET_VARIABLE_UPDATE
                C.c_bool.from_address(data).value = False
            else:
                return False
            return True

        @C.CFUNCTYPE(None, P, U, U, S)
        def video(data, width, height, pitch):
            if self.capture and data:
                # Compare visible pixels only, ignoring any padding between scanlines.
                self.image = b''.join(C.string_at(data + row * pitch, width * self.pixel_size)
                                      for row in range(height))

        @C.CFUNCTYPE(H, U, U, U, U)
        def state(port, device, index, button):
            if port or device != 1 or index or button >= 16:
                return 0
            return (self.mask >> button) & 1

        # ctypes callbacks must remain alive through retro_deinit.
        self.callbacks = dict(environment=environment, video_refresh=video, input_state=state,
                              input_poll=C.CFUNCTYPE(None)(lambda: None),
                              audio_sample=C.CFUNCTYPE(None, H, H)(lambda l, r: None),
                              audio_sample_batch=C.CFUNCTYPE(S, P, S)(lambda data, n: n))
        for name, callback in self.callbacks.items():
            getattr(core, 'retro_set_' + name)(callback)

    def memory(self, kind):
        address = self.core.retro_get_memory_data(kind)
        size = self.core.retro_get_memory_size(kind)
        check(address and size, f'libretro memory {kind} unavailable')
        return (C.c_ubyte * size).from_address(address)

    def frames(self, count, button=None):
        self.mask = sum(1 << BUTTONS[key] for key in button.split('+')) if button else 0
        for _ in range(count):
            self.core.retro_run()

    def tap(self, *buttons, wait=12):
        for button in buttons:
            self.frames(2, button)
            self.frames(wait)

    def screen(self):
        self.capture = True
        self.image = None
        self.frames(1)
        self.capture = False
        check(self.image, 'no video frame from core')
        return self.image

    def clock(self):
        # Job starts with Crew. GX and BlastEm expose native-endian words.
        return self.symbols['world'] + 4 + 8 * 42

    def ticks(self):
        high, low = struct.unpack_from('=2H', self.ram, self.clock())
        return high * 65536 + low

    def expect(self, expected, label, *, finished=False):
        xy = struct.unpack_from('=2H', self.ram, self.symbols['world'] + 32)
        status = struct.unpack_from('=H', self.ram, self.clock() + 16)[0] & 255
        actual = (*xy, self.ticks(), status)
        check(actual == (expected.x, expected.y, expected.ticks, int(finished)),
              f'{label}: expected {expected}, finished={finished}; got {actual}')


HOTEL = ['a'] * 4 + ['down'] + ['a'] * 10 + ['up', 'up', 'a']
BRIGGS_CHOICE = ['a'] * 7 + HOTEL + ['a'] * 6
# Accept, read both sheets, leave the pub and walk through reception.
TO_ROOM = BRIGGS_CHOICE + ['a'] * 16
UNLOCK = ('c', 'right', 'a', 'left', 'a', 'up') * 3


def colors(frame, left, top, right, bottom):
    # Compare palette usage and coverage, not exact glyphs or core-specific RGB.
    pixels = memoryview(frame).cast('H' if len(frame) == 320 * 224 * 2 else 'I')
    return Counter(c for y in range(top, bottom) for c in pixels[320*y+left:320*y+right])


class PanelStyle:
    def __init__(self, title):
        # Sample the pre-rendered title's key strip, notices and selected ribbon.
        self.ink = colors(title, 0, 184, 320, 198).most_common(1)[0][0]
        self.paper = colors(title, 0, 199, 320, 220).most_common(2)[1][0]
        self.gold = colors(title, 82, 149, 87, 154).most_common(1)[0][0]
        self.wine = colors(title, 90, 148, 230, 155).most_common(1)[0][0]
        check(len({self.ink, self.paper, self.gold, self.wine}) == 4, 'missing title colors')

    def notices(self, frame, end_card=False):
        # Compare visible pixels with the two lines required by section III
        # of PublicLicenceContract.txt, independently of the tile converter.
        sys.path.insert(0, str(TESTS.parents[1] / 'tools/genesis'))
        try:
            from convert_art import read_ilbm
        finally:
            sys.path.pop(0)
        font = read_ilbm('MENU.FNT', indexed=True)
        pixels = memoryview(frame).cast('H' if len(frame) == 320 * 224 * 2 else 'I')
        lines = ('basierend auf der Originalversion von neo Software',
                 'Details darüber finden Sie unter www.neo.at')
        for y, line in zip((172, 184) if end_card else (200, 210), lines):
            left = (320 - 6 * len(line)) // 2
            for i, code in enumerate(line.encode('cp437')):
                row, col = divmod(code - 32, 64)
                for dy in range(9):
                    start = (y + dy) * 320 + left + i * 6
                    glyph = font[row * 9 + dy][col * 5:col * 5 + 5]
                    expected = [bool(value) for value in glyph] + [False]
                    check([p == self.paper for p in pixels[start:start+6]] == expected,
                          f'notice at y={y}, character {i+1} differs from MENU.FNT')

    def footer(self, frame, name):
        strip = colors(frame, 0, 208, 320, 224)
        check(strip[self.ink] > 2500 and strip[self.gold] > 120 and strip[self.paper] > 90,
              f'{name}: expected illustrated buttons and labels on ink')

    def selection(self, frame, name, left):
        heading = colors(frame, left, 144, 312, 154)
        body = colors(frame, left, 154, 312, 208)
        check(heading[self.gold] > 60 and body[self.wine] > 400 and body[self.paper] > 100,
              f'{name}: missing heading, selection ribbon or list')
        self.footer(frame, name)

    def dense(self, frame, lines):
        # THE_EDGE ends with a seven-line page then an eight-line page. The
        # last line must finish above the highlighted top of A/START and B.
        end = 210 if lines == 7 else 216
        check(colors(frame, 80, end-1, 272, end)[self.paper] > 30,
              f'{lines} lines: final text scanline lost')
        check(colors(frame, 80, end, 272, end+1)[self.ink] > 180,
              f'{lines} lines: no gap above buttons')
        cap = 213 if lines == 7 else 217
        check(colors(frame, 80, cap, 208, cap+1)[self.paper] > 35 and
              colors(frame, 80, cap+1, 208, 224)[self.gold] > 180,
              f'{lines} lines: cropped button caps')


def portrait(game, frame):
    # Crop just the speaker, excluding the moving scene and the text.
    size = game.pixel_size
    face = b''.join(frame[(y*320+8)*size:(y*320+72)*size] for y in range(144, 216))
    check(len(set(struct.iter_unpack(f'{size}s', face))) > 4, 'missing dialogue portrait')
    return face


def arrival(game, minute, rng, *, day=712878, money=3):
    data = campaign(game)
    result = (*struct.unpack_from('>IH', data, 720), struct.unpack_from('>I', data, 886)[0],
              struct.unpack_from('>I', data, 512)[0])
    check(result == (day, minute, rng, money), f'wrong arrival at minute {minute}: {result}')
    return data


def taxi(game, title):
    from longplay import taps
    taps(game, 'A7DA4')
    arrival(game, 580, 0x1b70d24f)
    taps(game, 'BA')
    arrival(game, 600, 0x71af46c7)
    # Second taxi, Holland, pub before Mami. No second ticket or offer.
    taps(game, 'DADA')
    arrival(game, 640, 0x05824da8)
    taps(game, 'U2A')
    data = campaign(game)
    check(not data[878] and struct.unpack_from('>H', data, 724)[0] == 648, 'early Briggs')
    taps(game, 'A2DB')
    before = campaign(game)
    check(not before[873], 'highlight committed at reception')
    taps(game, 'A3DA9B')
    check(campaign(game)[873:875] == bytes([1, 2]), 'Goldberg after cancelled reply')
    taps(game, 'B')
    check(game.screen() == title, 'taxi route did not return to title')


def train(game, title):
    from longplay import taps
    from password_ui import Panel
    taps(game, 'A7UADAABA')  # Postzug on foot; stop after the scheduled train
    data = arrival(game, 616, 0xaee2cc19)
    check(data[824:828] == bytes([16, 9, 1, 0]) and not data[840 + 75//8] & (1 << (75 % 8)),
          'Postzug observation or taxi membership')
    taps(game, 'UA5DA9B')  # Victoria, Holland, Goldberg, then hotel menu
    before = arrival(game, 689, 0x86b794a8)
    taps(game, 'A')
    panel = Panel(title)
    panel.capture(game, 'planning before Briggs')
    panel.text(80, 160, 'Ohne Fluchtauto wird der Einbruch', panel.paper, 6)
    taps(game, 'AB')
    same_campaign(before, campaign(game), 'planning without a car')
    check(game.screen() == title, 'Postzug route did not return to title')


def pub(game, title, style):
    game.tap(*(['a'] * 7), wait=25)
    london = game.screen()
    station = arrival(game, 550, 0x7b13a768)
    style.selection(london, 'London', 32)
    game.tap('b', wait=25)
    same_campaign(station, campaign(game), 'B at Victoria')
    # SDL Say sequence: Matt 7, Ben 70, Matt 7, Ben 70, then narrator 125
    # on either side of Matt's "Hallo Mami.". Check actual cartridge pixels.
    faces = {}
    for i, button in enumerate(HOTEL):
        game.tap(button, wait=25)
        if i in (1, 2, 4, 5, 8, 9, 10):
            frame = game.screen()
            faces[i] = portrait(game, frame)
            if i == 1:
                style.selection(frame, 'hotel dialogue', 80)
    check(faces[1] == faces[4] == faces[9] and faces[2] == faces[5] and faces[8] == faces[10]
          and len(set(faces.values())) == 3, 'wrong speaker at reception or during the call home')
    offer = arrival(game, 627, 0xeb461e0c)
    game.tap(*(['a'] * 6), wait=25)
    choice = game.screen()
    style.selection(choice, 'Briggs choice', 80)
    game.tap('down', 'b', 'a', wait=25)
    same_campaign(offer, campaign(game), 'cancelling Briggs reply')
    check(game.screen()[-320*80*game.pixel_size:] == choice[-320*80*game.pixel_size:], 'back before reply')
    game.tap('down', 'a', 'b', wait=25)
    check(campaign(game)[878] == 2, 'B undid the refusal')
    game.tap('a', 'a', wait=55)
    arrival(game, 1420, 0xa184465d)
    game.tap(*(['a'] * 4), wait=25)
    style.dense(game.screen(), 7)
    game.tap('a', wait=25)
    style.dense(game.screen(), 8)
    game.tap('a', wait=25)
    arrival(game, 13, 0x95d81019, day=712879)
    check(game.screen() == title, 'monastery ending did not return to title')
    game.tap(*BRIGGS_CHOICE, 'down', 'a', 'a', wait=25)
    game.tap('a', wait=55)
    game.tap('a', 'a', 'down', *(['a'] * 5), wait=25)
    data = arrival(game, 558, 0xb096f6e9, day=712879)
    check(struct.unpack_from('>I', data, 524+34*4)[0] == 320 and not data[730], 'ring or kiosk')
    game.tap(*(['a'] * 12), 'b', wait=25)
    data = arrival(game, 605, 0x39960d45, day=712879)
    check(data[878:881] == bytes([2, 2, 1]), 'missing refusal or Pooly reply')
    game.tap('b', wait=45)
    check(game.screen() == title, 'ring branch did not return from hotel')


def prepare_kiosk(game, *, backtrack=False):
    if backtrack:
        game.tap(*BRIGGS_CHOICE, 'a', 'b', wait=25)
        check(campaign(game)[878] == 1, 'B undid the agreement')
        game.tap(*(['a'] * 6), wait=25)
        data = arrival(game, 660, 0xe3de1667, money=18)
        check(data[728:732] == bytes([255, 5, 1, 0]), 'missing Briggs kiosk')
        game.tap(*(['a'] * 9), wait=25)
    else:
        game.tap(*TO_ROOM, wait=25)
    arrival(game, 722, 0xa2b5c4aa, money=18)
    # Walk back to Fat Man's to hire Justin, ride to Watling Street,
    # buy the crowbar from Mary and take a taxi home.
    from longplay import taps
    taps(game, 'AU2AYD2A2DA4BADA4RAD2ADAD3A2BUADAD2A3B', wait=25)
    data = arrival(game, 863, 0xa2619c90, money=12)
    contact_order(data, KIOSK_ORDER)
    check(data[437] == 14 and struct.unpack_from('>2I', data, 270) == (0x1000201, 1 << 14),
          'Justin, crowbar or Fiat missing before organization')


def select_kiosk(game):
    game.tap('a', 'a', 'down', 'a', 'a', 'start', wait=25)
    game.frames(24)
    game.expect(START, 'select Justin with the only owned Fiat')


def open_kiosk(game, *, backtrack=False):
    prepare_kiosk(game, backtrack=backtrack)
    select_kiosk(game)


def start_playback(game):
    before = campaign(game)
    game.tap('start', 'start', wait=15)  # review, then prompt
    same_campaign(before, campaign(game), 'premature commitment')
    game.expect(START, 'review at zero')
    game.frames(1, 'a')  # start measuring from the confirmation edge
    game.expect(START, 'start playback')


def work_state(game, uses, rng):
    """Matt and Justin: only Matt practices locks, and neither gets injured."""
    data = ram_bytes(game, 'world', 1963)
    practice = bytearray(2 * 7)  # ability 173..179 for the two active burglars
    practice[1] = uses
    check(data[1949:1963] == practice, f'wrong practice at tick {game.ticks()}')
    check(data[1937:1939] == bytes([220, 181]) and data[1944:1946] == bytes([210, 200]) and not data[1948],
          f'condition, health or injury at tick {game.ticks()}')
    actual, = struct.unpack_from('>I', data, 832)  # Job.plan.rng, separate until settlement
    check(actual == rng, f'work draws at tick {game.ticks()}: {actual:#x}')


def wait_for_report(game, frames=RESULT_FRAMES, *, emergency=False, button=None):
    """Wait after the terminal tick, outside the measured replay."""
    # 211 lasts two seconds. Flight adds 213 and 215 (80/60 s each);
    # floorEscape carries fractional PAL frames across the three pictures.
    pictures = (280 * game.hz + 59) // 60 if emergency else 2 * game.hz
    tick, before = game.ticks(), campaign(game)
    # Sample during 211, allowing for the last batch of accelerated play.
    game.frames(pictures - game.hz, button)
    check(game.ticks() == tick, 'simulation advanced during escape pictures')
    same_campaign(before, campaign(game), 'settled during escape pictures')
    game.frames(game.hz + frames, button)


def playback(game, route):
    work_state(game, 0, 0)  # recording or leaving review must not train
    start_playback(game)
    result = route[-1][1]._replace(ticks=215)
    frames = 0
    # Sample both sides of the first USE tick for the door and register.
    # These ticks consume three and four draws respectively, including work risk.
    work = {28: (0, 0xf1b451fb), 29: (1, 0xb8caea43),
            110: (1, 0x3439932c), 111: (2, 0xf643950e)}
    samples = []
    for _, end in route:
        samples.append(end)
        if end.ticks in (28, 110):
            samples.append(end._replace(ticks=end.ticks + 1))
    for end in samples + [result]:
        # Map redraws and music changes can cross a VBlank. Verify every
        # action boundary and bound total drift against the 3 Hz clock.
        nominal = (end.ticks * game.hz + 2) // 3
        game.frames(nominal - frames - 1)
        frames = nominal - 1
        if end == route[0][1]:
            arrival(game, 656, 0x10a75839, day=712897, money=12)
        check(game.ticks() == end.ticks - 1, f'early or late action at {frames}')
        while game.ticks() < end.ticks and frames < nominal + 8:
            game.frames(1)
            frames += 1
        game.expect(end, f'playback frame {frames}', finished=end == result)
        if end.ticks in work:
            work_state(game, *work[end.ticks])
            live = campaign(game)
            check(not any(live[1082:1195]), 'practice committed before the inquiry')
            check((live[1195], live[1234], live[1267]) == (0, 0, 50), 'premature police memory')
    wait_for_report(game)
    return frames


def fast_playback(game, route, *, release=False, pause=False):
    start_playback(game)
    result = route[-1][1]._replace(ticks=215)
    if release:
        # B cannot undo a live commitment. C accelerates even with B held.
        game.frames(25, 'b+c')
        game.frames(5)
        tick = game.ticks()
        check(route[1][1].ticks < tick < route[2][1].ticks, 'C did not advance to the door')
        game.frames(game.hz)
        game.expect(route[1][1]._replace(ticks=tick + 3), 'release C restores normal speed')
        arrival(game, 656, 0x10a75839, day=712897, money=12)
        if pause:
            game.frames(game.hz, 'b')
            game.expect(route[1][1]._replace(ticks=tick + 6), 'B cannot rewind live playback')
            game.tap('start', wait=20)
            paused = game.ticks()
            game.frames(game.hz)
            check(game.ticks() == paused, 'clock moved at the flight question')
            game.tap('b', wait=5)
    nominal = ((result.ticks - game.ticks()) * game.hz + 95) // 96
    game.frames(nominal - 1, 'c')
    check(game.ticks() < result.ticks, 'x32 finished early')
    for _ in range(40):
        game.frames(1, 'c')
        if game.ticks() == result.ticks:
            break
    game.expect(result, 'x32 result', finished=True)
    wait_for_report(game, button='c')


def cancel_review(game, route):
    before = campaign(game)
    game.tap('start', 'start', 'b', wait=20)
    game.expect(START, 'cancel commitment back to review')
    game.tap('b', wait=110)
    for _ in range(75):
        if game.ticks() == route[-1][1].ticks:
            break
        game.frames(2)
    game.frames(6)
    game.expect(route[-1][1], 'leave review without changing the plan')
    same_campaign(before, campaign(game), 'cancel review')


def record(game, route):
    previous = START
    for button, end in route:
        game.tap(*([button] * (end.count - previous.count)), wait=16 if button == 'a' else 3)
        game.expect(end, f'record {button}')
        if end.ticks == 28:
            game.tap('up')
            game.expect(end, 'blocked by door')
        if end.ticks == 73:
            game.tap('b', wait=25)
            game.expect(previous, 'undo door')
            game.tap('a', wait=16)
            game.expect(end, 'reopen door')
        previous = end


def ram_bytes(game, name, size):
    base = game.symbols[name]
    return bytes(game.ram[(base+i) ^ (sys.byteorder == 'little')] for i in range(size))


def pad_notice(game):
    """Compare every visible cell of the rejection message with the HUD font."""
    sys.path.insert(0, str(TESTS.parents[1] / 'tools/genesis'))
    try:
        from convert_panel import font_tiles
        font = font_tiles()
    finally:
        sys.path.pop(0)
    frame = game.screen()
    pixels = memoryview(frame).cast('H' if game.pixel_size == 2 else 'I')
    for row, line in enumerate(('Bitte ein 6-Tasten-Pad an', 'Anschluss 1 anschliessen.'), 2):
        for i, char in enumerate(line):
            for dy in range(8):
                offset = (ord(char) - 32) * 16 + dy * 2
                bits = (font[offset] << 16) | font[offset+1]
                start = (8 * row + dy) * 320 + (7 + i) * 8
                check([p != pixels[0] for p in pixels[start:start+8]] ==
                      [(bits >> n) & 15 == 2 for n in range(28, -1, -4)],
                      f'missing six-button prompt at row {row}, column {i+7}')
    return frame


def controller(game, six):
    """Read the actual SGDK port 1 result, independent of the core's RetroPad mapping."""
    game.ram = game.memory(SYSTEM_RAM)
    game.frames(120)
    if not six:
        blocked = pad_notice(game)
    # SGDK 2.11 joy.h bit order, low to high.
    bits = {key: 1 << i for i, key in enumerate(
        'up down left right b c a start z y x'.split())}
    pad = 6 if six else 3

    def expect(keys, frames):
        mask = sum(bits[key] for key in keys.split('+')) if keys else 0
        if not six:
            mask &= 0xff
        # A core can present before the 68000 has polled; leaving the intro
        # also initializes the sound driver before the next VBlank process.
        game.frames(8 if keys is None else 1, keys)
        for i in range(frames):
            game.frames(1, keys)
            kind = ram_bytes(game, 'joyType', 1)[0]
            state = int.from_bytes(ram_bytes(game, 'joyState', 2), 'big')
            check(kind == int(six) and state == mask,
                  f'{pad}-button {keys} frame {i+1}: expected {mask:#05x}, '
                  f'got {state:#05x} type {kind}')

    expect(None, 1)
    for key in bits:
        expect(key, 1)
        expect(None, 20)
        expect(key, 12)
        expect(None, 20)
    expect('a+b+c+start+x+y+z', 10)
    expect('b+y', 4)
    expect('right+z', 4)
    expect(None, 4)
    if not six:
        check(game.screen() == blocked, 'three-button input bypassed the controller prompt')
    print(f'{game.hz} Hz: port 1 {pad}-button taps, holds, chords and releases OK', flush=True)


def campaign(game):
    # 68000 Campaign: history, shop, contacts, wallet, loot, clock, buildings,
    # taxi/residents, flags, answers, word-aligned RNG, 57 placements and
    # 27 five-byte cars (state, motor, body, tyres, color) at offset 947.
    # V5 skills, V6 recognition and raw car strike, V7 order. Exclude final padding.
    return ram_bytes(game, 'campaign', 947 + 27 * 5 + 113 + 58 + 27 + 57)


def same_campaign(before, after, label):
    if before != after:
        changed = [i for i, (a, b) in enumerate(zip(before, after)) if a != b]
        raise RuntimeError(f'{label}: Campaign changed at byte offsets {changed[:20]}')


def contact_order(data, expected):
    actual = data[1280:1337]
    if actual != bytes(expected).ljust(57, b'\0'):
        found = list(actual.rstrip(b'\0'))
        raise RuntimeError(f'expected introductions {expected}, got {found}')


def kiosk_history(data, *, pending=False):
    counts = struct.unpack_from('>131H', data)
    expected = {1: 3, 2: 2, 4: 1, 6: 2, 50: 2, 53: 6, 54: 2, 55: 1, 56: 1, 57: 1,
                58: 1, 61: 1, 62: 1, 64: 1, 66: 1, 83: 1, 113: 1}
    if not pending:
        expected.update({1: 4, 49: 1, 50: 3, 53: 8, 65: 1})
    actual = {i: count for i, count in enumerate(counts) if count}
    check(actual == expected, f'kiosk departures: {actual.items() ^ expected.items()}')
    check(data[873:885] == bytes([1, 2, 0, 0, 0 if pending else 2, 1, 0, 0, 0, 0, 0, int(not pending)]),
          'Goldberg, sailor, Briggs or Maloya choice missing')
    check(any(data[886:890]), 'missing gameplay RNG')
    contact_order(data, KIOSK_ORDER if pending else MALOYA_ORDER)


def password_text(game):
    text = ram_bytes(game, 'passwordText', PASSWORD_MAX + 1)
    code = text.split(b'\0', 1)[0].decode('ascii')
    check(3 <= len(code) <= PASSWORD_MAX and all(ch in ALPHABET for ch in code),
          'invalid or unterminated password')
    # Four version bits at the high end of the first five-bit symbol.
    check(3 <= ALPHABET.index(code[0]) >> 1 <= 7, f'expected a V3..7 password: {code}')
    return code


def password(game):
    before = campaign(game)
    room = game.screen()
    game.tap('c', wait=40)
    check(game.screen() != room, 'hotel password did not open')
    code = password_text(game)
    check((ALPHABET.index(code[0]) >> 1 == 7) == bool(before[1280]),
          'V7 requires a recorded introduction order')
    game.tap('a', wait=40)
    same_campaign(before, campaign(game), 'showing password')
    return code


def enter(game, code, typo=False):
    version = ALPHABET.index(code[0]) >> 1
    check(1 <= version <= 7, f'unknown input version {version}')
    game.tap('c', wait=35)
    # Flip the last checksum bit. The two symbols are horizontal neighbours.
    last = ALPHABET.index(code[-1])
    typed = code[:-1] + ALPHABET[last ^ 1] if typo else code
    x = y = 0
    for ch in typed:
        row, col = divmod(ALPHABET.index(ch), 8)
        dx, dy = (col-x) % 8, (row-y) % 4
        # Two frames down and one up keep long entries within BlastEm's budget.
        game.tap(*(['right']*dx if dx <= 4 else ['left']*(8-dx)),
                 *(['down']*dy if dy <= 2 else ['up']*(4-dy)), 'a', wait=1)
        x, y = col, row
    if typo:
        before = campaign(game)
        grid = game.screen()
        game.tap('start', wait=45)
        check(ram_bytes(game, 'passwordText', len(typed)+1) == typed.encode() + b'\0',
              'wrong input in checksum rejection test')
        check(game.screen() != grid, 'invalid checksum did not show an error')
        same_campaign(before, campaign(game), 'invalid checksum')
        game.tap('b', 'right' if last & 1 else 'left', 'a', wait=3)
    check(ram_bytes(game, 'passwordText', len(code)) == code.encode(), 'password input lost a tap')
    game.tap('start', wait=85)
    written = password(game)
    if version < 7:
        contact_order(campaign(game), ())
    if version >= 3:
        check(written == code, f'V{version} password changed: {code} -> {written}')
    else:
        check(code in UPGRADES, f'missing V{version} migration fixture: {code}')
        check(written == UPGRADES[code], f'unexpected V{version} upgrade: {code} -> {written}')
        if version == 1:
            before = campaign(game)
            check(before[873:885] == bytes(12) and struct.unpack_from('>I', before, 886)[0] == INITIAL_RNG,
                  f'V1 migration invented choices or changed the initial RNG: {code}')
            game.tap('b', wait=45)
            enter(game, written)
            same_campaign(before, campaign(game), 'V1 to V3 upgrade')
    return written


def checkpoint(game, expected, label):
    code = password(game)
    check(code == expected, f'{label} password changed: {code}')
    return code


def learned(data, matt, justin):
    """Check all saved abilities and both offer totals on this two-person route."""
    skills = bytearray(113)
    skills[:4] = bytes(matt)  # locks, safes, electronics, lookout
    skills[80] = justin      # driving
    check(data[1082:1195] == skills, f'wrong learned skills: {data[1082:1086]}, {data[1162]}')
    check(struct.unpack_from('>H', data, 278)[0] == 1 + sum(matt) and
          struct.unpack_from('>H', data, 434)[0] == 1 + justin, 'wrong crew capabilities')


def police_memory(data, matt, justin, *, seized=False):
    # Recognition is indexed from Matt (9801), strike from the first car.
    actual = data[1195], data[1195 + 39], data[1253 + 14]
    check(actual == (matt, justin, 255), f'wrong Matt/Justin recognition or Fiat strike: {actual}')
    owned, = struct.unpack_from('>I', data, 274)
    check(owned == (0 if seized else 1 << 14), f'wrong car ownership: {owned:#x}')


def register_pending(game):
    from longplay import taps
    work_state(game, 2, 0xbd39eb9a)
    inquiry = arrival(game, 900, 0x29146331, day=712897, money=12)
    learned(inquiry, (55, 30, 40, 60), 121)
    police_memory(inquiry, 26, 0)
    check(inquiry[861:866] == bytes([62, 1, 0, 0, 0]), 'missing police inquiry')
    taps(game, 'ASS')  # close the report, skip first-job speech and Briggs's call
    data = arrival(game, 1067, 0x4b29234a, day=712897, money=12)
    learned(data, (55, 30, 40, 60), 121)
    check(data[861:866] == bytes([62, 1, 1, 0, 0]) and data[437] == 7, 'milestone or Justin')
    check(inquiry[512:720] == data[512:720] and
          struct.unpack_from('>5I', data, 516) == (0, 0, 0, 0, 190) and not any(data[536:720]),
          'expected £190 unsold through the call')
    kiosk_history(data, pending=True)
    return checkpoint(game, PENDING, 'before sailor')


def register_result(data):
    learned(data, (55, 30, 40, 60), 121)
    police_memory(data, 26, 0)
    check(struct.unpack_from('>III', data, 512) == (129, 190, 117) and data[861] == 62, 'post-learning payout')
    check(struct.unpack_from('>IH', data, 720) == (712897, 1148), 'hotel after Maloya at 19:08')
    check(struct.unpack_from('>I', data, 886)[0] == 0x88a8ec34, 'wrong kiosk handoff draw count')
    check(not any(data[524:720]), 'sold cash remained in inventory')
    kiosk_history(data)


def sell_register(game, title):
    from longplay import taps
    pending = campaign(game)
    taps(game, 'DAASDAA')  # leave, skip speech, deny showing the goods
    street = arrival(game, 1104, 0x506970f2, day=712897, money=12)
    check(street[877] == 2, 'sailor denial missing')
    contact_order(street, (21, *KIOSK_ORDER))
    taps(game, 'D3ADADAA')  # Maloya → Handel → offer
    offer = arrival(game, 1112, 0xe8c314ff, day=712897, money=12)
    check(offer[512:720] == pending[512:720] and not offer[884], 'premature sale')
    taps(game, 'ABUAAAB')  # accept, leave and return to the hotel
    register_result(campaign(game))
    code = checkpoint(game, REGISTER, 'Maloya')
    game.tap('b', wait=45)
    check(game.screen() == title, 'adventure did not return after settlement')
    print(f'{game.hz} Hz: sailor denial, Maloya £190 gross, £117 net, wallet £129 OK', flush=True)
    return code


def adventure(game, route, title):
    open_kiosk(game)
    record(game, route)
    fast_playback(game, route, release=True)
    register_pending(game)
    return sell_register(game, title)


def hire_driver(game):
    from phone_ui import rehire
    rehire(game)
    data = arrival(game, 1152, 0x3d901344, day=712897, money=129)
    contact_order(data, MALOYA_ORDER)  # Justin is already known.
    return checkpoint(game, HIRED, 'Justin')


def observe_emma(game):
    from information_ui import home_from_emma
    from longplay import taps
    from observation_ui import observe_target
    # Dan already greeted Matt on the way to Mary's shop.
    taps(game, 'DAADAD4A')
    arrival(game, 1190, 0x44f2f207, day=712897, money=129)
    check(observe_target(game, 509001) == 225, 'wrong Tante Emma strike')
    arrival(game, 1342, 0x8d2ed3c9, day=712898, money=129)
    home_from_emma(game, 'UA')
    taps(game, 'U')
    arrival(game, 1378, 0x5dc0dda6, day=712898, money=129)
    return checkpoint(game, OBSERVED, 'observation')


def replay_emma(game, end=173):
    """Stop at the final tick; callers wait for picture 211 and the report."""
    # Keep D6's 64 frames held / 8 released to rearm after warnings, but
    # stop within eight frames of the exit even on the shorter PAL replay.
    for batch in range(4 * 9):
        game.frames(8, None if batch % 9 == 8 else 'c')
        if game.ticks() >= end:
            break
    check(game.ticks() == end, f'Tante Emma terminal tick: expected {end}, got {game.ticks()}')


def second_job(game, code, title, expected=None, *, prepared=False):
    # Earn full knowledge, choose the Fiat and Justin, then give her 30s at the car.
    enter(game, code, typo=not prepared)
    if expected is not None:
        same_campaign(expected, campaign(game), 'kiosk cold restore')
    if not prepared:
        register_result(campaign(game))
        hire_driver(game)
        observe_emma(game)
    else:
        check(code == OBSERVED, 'unexpected observation password')
    before = campaign(game)
    learned(before, (55, 30, 40, 60), 121)
    police_memory(before, 26, 0)
    contact_order(before, MALOYA_ORDER)
    check(before[437] == 14, 'missing Justin after recruitment')
    from longplay import taps
    check(before[732:736] == bytes([255, 225, 1, 0]), 'missed Tante Emma observation')
    taps(game, 'A6S')
    # Mission.people: 30 bytes each. Carry skills forward, reset health and panic.
    mission = ram_bytes(game, 'mission', 340)
    people = mission[204:264]
    # The car follows four people. Its raw strike survives the first search.
    check(people[19::30] == bytes([26, 0]) and mission[324 + 15] == 255,
          'mission lost recognition or Fiat strike')
    check(people[8::30] == bytes([210, 200]) and people[18::30] == bytes([80, 100]),
          'second job started with altered health or panic')
    check(people[22:29] == bytes([0, 55, 0, 30, 40, 60, 0]) and
          people[52:59] == bytes([121, 0, 0, 0, 0, 0, 0]), 'mission lost learned abilities')
    game.tap('c', 'a', 'c', 'down', 'right', 'right', 'right', 'a', 'c', 'a')
    for button, count in [('right', 19), ('up', 4), ('a', 1), ('up', 2),
                          ('right', 10), ('up', 9), ('a', 2), ('down', 1),
                          ('left', 10), ('down', 14), ('left', 19)]:
        game.tap(*([button] * count))
    game.tap('b', 'left', wait=100)  # undo and re-record from RAM
    check(game.ticks() == 172, 'Tante Emma undo or replacement step')
    work_state(game, 0, 0)
    game.tap('start', 'start')
    same_campaign(before, campaign(game), 'Tante Emma planning and review')
    game.tap('a')
    arrival(game, 1171, 0x5f52e134, day=712917, money=129)
    replay_emma(game)
    wait_for_report(game, 60)
    work_state(game, 2, 0x6d8eb0d2)
    inquiry = arrival(game, 45, 0xf08d3559, day=712918, money=129)
    learned(inquiry, (70, 40, 50, 70), 133)
    police_memory(inquiry, 23, 6, seized=True)
    check(inquiry[861:866] == bytes([66, 2, 1, 0, 0]), 'second inquiry / share')
    game.tap(*(['a'] * 7), wait=55)
    data = arrival(game, 64, 0x0aa462a3, day=712918, money=129)
    learned(data, (70, 40, 50, 70), 133)
    contact_order(data, MALOYA_ORDER)
    check(struct.unpack_from('>II', data, 516) == (190, 117), 'changed Maloya totals')
    check(data[861:866] == bytes([66, 2, 2, 0, 0]), 'second milestone / share')
    check(struct.unpack_from('>I', data, 532)[0] == 128, 'Tante Emma loot')
    check(data[732:736] == bytes([255, 225, 0, 1]), 'observation or job incomplete')
    code = checkpoint(game, EMMA, 'Tante Emma')
    game.tap('b', wait=55)
    check(game.screen() == title, 'Tante Emma did not return to title')
    print(f'{game.hz} Hz: full watch, locks 55→70, driving 121→133, Tante Emma £128, Fiat seized OK',
          flush=True)
    return code


def hotel_cursor(game, title, code):
    enter(game, code)
    restored = campaign(game)
    # Let the score advance while the player idles at the hotel.
    row = ram_bytes(game, 'row', 4)
    game.frames(game.hz * 3)
    check(row != ram_bytes(game, 'row', 4), 'music stalled at the hotel')
    same_campaign(restored, campaign(game), 'music and idle time')
    room = game.screen()
    # The hotel backdrop is static. A redundant scene load blanks several
    # frames, which is invisible to a single screenshot after the menu settles.
    art = room[:320 * 140 * game.pixel_size]
    game.frames(2, 'down')
    for _ in range(12):
        moved = game.screen()
        check(moved.startswith(art), 'hotel backdrop flashed during cursor movement')
    check(moved != room, 'hotel cursor did not move')
    game.tap('b', wait=45)
    check(game.screen() == title, 'hotel cursor test did not return to title')
    return restored


def locked_paths(game, title):
    # Test both title selections, including a fresh boot after unlocking.
    for row in ('New Game', 'Intro'):
        selected = game.screen()
        check((selected == title) == (row == 'New Game'), f'missing title selection: {row}')
        for key in ('left', 'right'):
            game.tap(key, wait=40)
            check(game.screen() == selected, f'{key} bypassed lock at {row}')
        game.tap('down')
    check(game.screen() == title, 'expected only New Game and Intro')


def password_attempts(game, title):
    before = campaign(game)
    game.tap('c', wait=35)
    grid = game.screen()
    check(grid != title, 'C did not open password entry immediately')
    game.tap('a', wait=30)
    one = game.screen()
    check(one != grid, 'ordinary password character ignored')
    game.tap('start', wait=30)
    check(game.screen() != one, 'invalid password did not show an error')
    game.tap('b', wait=30)
    check(game.screen() == grid, 'B did not delete the invalid character')
    game.tap('c', wait=40)
    check(game.screen() == title, 'C did not cancel password entry')

    # Each matching A must still type a character. C at positions 7 and
    # 13 continues the attempt; one more C must cancel it immediately.
    for count, text in ((6, b'BA'), (12, b'BA32'), (17, b'BA32TS')):
        game.tap(*UNLOCK[:count], wait=25)
        partial = game.screen()
        check(partial != title and ram_bytes(game, 'passwordText', len(text)) == text,
              f'password edits lost after {count} presses')
        if count in (6, 12):
            game.tap('c', wait=30)
            check(game.screen() == partial, f'press {count + 1} cancelled the sequence')
        game.tap('c', wait=40)
        check(game.screen() == title, f'partial sequence of {count} did not cancel')

    # A wrong final key must move the cursor normally. Correcting it with
    # Up must not complete the sequence, nor may a chord substitute for Up.
    for wrong in ('down', 'up+x'):
        game.tap(*UNLOCK[:-1], wait=25)
        partial = game.screen()
        game.tap(wrong, wait=35)
        check(game.screen() != partial, f'{wrong} ignored in password entry')
        game.tap('up' if wrong == 'down' else 'down', wait=35)
        check(game.screen() == partial, f'{wrong} bypassed the sequence or lost the edits')
        game.tap('c', wait=40)
        check(game.screen() == title, f'{wrong} did not leave the title locked')
    check(campaign(game) == before, 'failed unlock or password changed campaign')
    locked_paths(game, title)


def unlock(game, title):
    """Enter the title sequence and return the new title with its unlocked key strip."""
    before = campaign(game)
    game.tap(*UNLOCK[:-1], wait=25)
    check(ram_bytes(game, 'passwordText', 6) == b'BA32TS', 'unlock lost password input')
    game.tap(UNLOCK[-1], wait=45)
    updated = game.screen()
    start, end = 184 * 320 * game.pixel_size, 199 * 320 * game.pixel_size
    check(updated[:start] == title[:start] and updated[end:] == title[end:] and
          updated[start:end] != title[start:end], 'press 18 did not restore New Game with extras')
    check(campaign(game) == before, 'unlock changed campaign')
    return updated


def extras(game, title, style):
    game.tap('left', wait=40)
    atlas = game.screen()
    check(atlas != title, 'building atlas did not open')
    style.footer(atlas, 'survey HUD')
    game.tap('a', wait=40)
    check(game.screen() != atlas, 'next survey target did not move')
    game.frames(15, 'left+a')
    game.frames(25)
    check(game.screen() == atlas, 'held Left+A did not restore the previous target')
    game.tap('start', 'c', 'b', wait=40)
    check(game.screen() == title, 'building atlas did not return to title')
    game.tap('right', wait=40)
    menu = game.screen()
    check(menu != title, 'extras did not open')
    game.tap('down', 'down', 'down', wait=25)
    check(game.screen() == menu, 'expected exactly three extras')
    game.tap('down', 'a', wait=40)
    check(game.screen() != title, 'ending did not open')
    game.tap('start', wait=45)
    style.footer(game.screen(), 'credits')
    # 37 credit lines and 14 empty lines, 16 pixels each. Hold A for
    # 100 pixels/s, long enough to reach the fully faded-in end card.
    game.frames(9 * game.hz, 'a')
    style.notices(game.screen(), end_card=True)
    game.tap('b', wait=45)
    check(game.screen() == title, 'credits did not return to title')
    game.tap('right', 'a')
    check(game.screen() != title, 'Starford radio exercise did not open')
    game.tap('down', 'a', 'c', 'start', 'b', wait=25)
    check(game.screen() == title, 'Starford did not return to title')


def exercise(game, saved, *, verify_only=False):
    game.ram = game.memory(SYSTEM_RAM)
    check(len(game.ram) == 65536, 'expected 64 KiB of work RAM')
    game.frames(120)
    intro = game.screen()
    game.tap('start', wait=45)
    title = game.screen()
    style = PanelStyle(title)
    style.footer(intro, 'intro')
    style.notices(title)
    locked_paths(game, title)
    if saved is not None:
        restored = hotel_cursor(game, title, saved)
        locked_paths(game, title)
        print(f'{game.hz} Hz: cold boot and password restore kept extras locked', flush=True)
        if verify_only:
            learned(restored, (70, 40, 50, 70), 133)
            police_memory(restored, 23, 6, seized=True)
            contact_order(restored, MALOYA_ORDER)
            return restored
        return restored, second_job(game, saved, title), campaign(game)
    password_attempts(game, title)
    game.tap('down')  # start on Intro; the last Up must select New Game
    title = unlock(game, title)
    game.tap('c', 'b', wait=40)
    check(game.screen() == title, 'password cancellation lost the unlocked title')
    # Down+A used to enter solo practice. Replay the intro instead and
    # verify the unlock survives skipping back to the title.
    game.tap('down', 'a', wait=45)
    style.footer(game.screen(), 'replayed intro')
    game.tap('start', wait=45)
    check(game.screen() == title, 'intro replay lost the unlocked title')
    extras(game, title, style)
    print(f'{game.hz} Hz: locked paths, password edits, partial and wrong sequences, '
          '18 presses, intro, atlas and extras OK', flush=True)
    taxi(game, title)
    train(game, title)
    pub(game, title, style)
    route = read_route()
    prepare_kiosk(game, backtrack=True)
    checkpoint(game, PREPARED, 'prepared kiosk')
    select_kiosk(game)
    record(game, route)
    cancel_review(game, route)
    frames = playback(game, route)
    register_pending(game)
    game.tap('b', wait=45)
    check(game.screen() == title, 'hotel did not return to the unlocked title')
    game.tap('right', wait=40)
    check(game.screen() != title, 'campaign relocked extras')
    game.tap('b', wait=45)
    check(game.screen() == title, 'extras cancel did not return to title')
    open_kiosk(game)
    record(game, route)
    fast_playback(game, route, release=True, pause=True)
    register_pending(game)
    game.tap('b', wait=45)
    check(game.screen() == title, 'flight cancellation did not lead to settlement')
    print(f'{game.hz} Hz: both pub branches, recorded plan; '
          f'10 actions, £190, escape at tick 215 in {frames} frames, x32 replay and title OK', flush=True)
    return adventure(game, route, title), campaign(game)


def boot(path, rom, symbols, hz, saved, phase):
    with TemporaryDirectory() as directory:
        game = Console(path, hz, symbols, directory)
        core = game.core
        core.retro_init()
        info = GameInfo(os.fsencode(rom), None, 0, None)
        loaded = False
        try:
            loaded = core.retro_load_game(C.byref(info))
            check(loaded, f'could not load {rom}')
            check(core.retro_get_memory_size(0) == 0, 'unexpected cartridge save RAM')
            six = phase != 'pad3'
            core.retro_set_controller_port_device(0, PAD_6_BUTTON if six else PAD_3_BUTTON)
            check(core.retro_get_region() == (hz == 50), f'core did not select {hz} Hz')
            if phase in ('pad3', 'pad6'):
                controller(game, six)
                if not six:
                    # Switch GX devices without resetting the running cartridge.
                    core.retro_set_controller_port_device(0, PAD_6_BUTTON)
                    game.frames(120)
                    game.tap('start', wait=45)
                    title = game.screen()
                    PanelStyle(title).notices(title)
                    core.retro_set_controller_port_device(0, PAD_3_BUTTON)
                    game.frames(30)
                    pad_notice(game)
                    core.retro_set_controller_port_device(0, PAD_6_BUTTON)
                    game.frames(15, 'a')
                    game.frames(15)
                    check(game.screen() == title, 'controller change lost title or accepted held A')
                return
            return exercise(game, saved, verify_only=phase == 'emma')
        finally:
            if loaded:
                core.retro_unload_game()
            core.retro_deinit()


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--core', type=Path, default=CORE, help=f'local core (default: {CORE})')
    cli.add_argument('--rom', type=Path, default=ROM)
    cli.add_argument('--symbols', type=Path, default=SYMBOLS)
    args = cli.parse_args()
    for path in (args.core, args.rom, args.symbols):
        if not path.is_file():
            cli.error(f'missing file: {path}')
    try:
        symbols = read_symbols(args.symbols)
    except (RuntimeError, ValueError, OSError) as exc:
        cli.error(str(exc))
    for hz in (60, 50):
        saved = None
        for phase in ('pad3', 'pad6', 'record', 'restore', 'emma'):
            # Only the human-readable password crosses the power cycle.
            with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
                job = pool.submit(boot, args.core.resolve(), args.rom.resolve(), symbols, hz, saved, phase)
                try:
                    result = job.result()
                    if phase == 'record':
                        saved, before = result
                    elif phase == 'restore':
                        restored, emma, after = result
                        same_campaign(before, restored, 'GX kiosk cold restore')
                        print(f'{hz} Hz: {len(saved)} characters, exact GX kiosk restore OK')
                        saved, before = emma, after
                    elif phase == 'emma':
                        same_campaign(before, result, 'GX Tante Emma cold restore')
                        print(f'{hz} Hz: {len(saved)} characters, exact GX Tante Emma restore OK')
                except (RuntimeError, ValueError, OSError) as exc:
                    cli.error(f'{hz} Hz {phase}: {exc}')


if __name__ == '__main__':
    main()
