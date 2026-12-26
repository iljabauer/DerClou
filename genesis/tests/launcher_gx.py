#!/usr/bin/env python3
"""Check the launcher's C callbacks with Linux GX. Native macOS checks remain separate.

Run python3 -B genesis/tests/launcher_gx.py from the repository root.
Uses a C11 compiler and the same trusted local inputs as cartridge.py.
"""

import argparse
from contextlib import contextmanager
import ctypes as C
from hashlib import sha256
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import cartridge as gx
from cartridge import check
from password_ui import Panel, V1_KIOSK


KEY = dict(a=0, b=11, c=8, x=7, y=16, z=6, start=36, up=126, down=125, left=123, right=124)


class Keyboard(gx.Console):
    """Translate the existing cartridge tests into key events before retro_run."""

    def frames(self, count, button=None):
        keys = set(button.split('+')) if button else set()
        for name in self.down ^ keys:
            self.pad.key(KEY[name], 0, name in keys)
        self.down = keys
        for _ in range(count):
            self.step()

    def step(self):
        size = self.pad.step()
        check(size != -2, 'PCM sample count disagrees with GX frame rate')
        check(size > 0, 'empty, misaligned or full PCM buffer')
        self.sizes.add(size)

    def screen(self):
        self.pad.requestPicture()
        self.frames(1)
        ptr = self.pad.picture()
        check(ptr, 'expected a 320x224 GX frame')
        # The panel checks accept four-byte pixels; expand the player's RGB24.
        rgb = C.string_at(ptr, 320 * 224 * 3)
        result = bytearray(320 * 224 * 4)
        for i in range(3):
            result[i::4] = rgb[i::3]
        return bytes(result)

    def tap(self, *buttons, wait=12):
        # A quick tap can be released before any frame has polled it.
        check(not self.down, 'release held keys before tapping')
        for name in buttons:
            # German Y/Z labels, with the key-up identified by position alone.
            code = {'y': 6, 'z': 16}.get(name, KEY[name])
            self.pad.key(code, ord(name) if len(name) == 1 else 0, True)
            self.pad.key(code, 0, False)
            self.step()
            self.frames(max(5, wait))  # allow the password cursor to repaint


@contextmanager
def boot(pad, directory, args, hz):
    game = Keyboard(args.core, hz, gx.read_symbols(args.symbols), directory)
    game.pad, game.down, game.sizes = pad, set(), set()
    rom = directory / 'DerClou.bin'
    options = game.callbacks['environment'] if hz else None
    check(pad.boot(os.fsencode(rom), options), f'could not load {rom}')
    try:
        actual = 50 if game.core.retro_get_region() else 60
        check(hz is None or actual == hz, f'expected {hz} Hz, got {actual}')
        game.hz = actual
        game.pixel_size = 4
        game.ram = game.memory(gx.SYSTEM_RAM)
        check(game.core.retro_get_memory_size(0) == 0, 'unexpected cartridge save RAM')
        yield game
    finally:
        game.core.retro_unload_game()
        game.core.retro_deinit()


def layouts(game):
    pad = game.pad
    pad.observe()

    def expect(*names):
        game.step()
        wanted = sum(1 << gx.BUTTONS[name] for name in names)
        check(pad.polled() == wanted, f'GX expected {names} ({wanted:#x}), got {pad.polled():#x}')

    for name, code in KEY.items():
        pad.key(code, 0, True)
        pad.key(code, 0, False)
        expect(name)
        expect()
    for name, alias in (('a', 49), ('b', 51), ('start', 76)):
        pad.key(KEY[name], 0, True)
        pad.key(alias, 0, True)
        expect(name)
        pad.key(KEY[name], 0, False)
        expect(name)
        pad.key(alias, 0, False)
        expect()
    for y, z in ((16, 6), (6, 16)):
        for labels in ('yz', 'YZ'):
            pad.key(y, ord(labels[0]), True)
            expect('y')
            pad.key(z, ord(labels[1]), True)
            expect('y', 'z')
            pad.key(y, 0, False)
            expect('z')
            pad.blur()
            expect()
    chord = ('a', 'b', 'c', 'x', 'y', 'z', 'start')
    for name in chord:
        pad.key(KEY[name], 0, True)
    expect(*chord)
    expect(*chord)
    pad.key(KEY['x'], 0, False)
    expect('a', 'b', 'c', 'y', 'z', 'start')
    pad.key(KEY['x'], 0, True)  # focus loss must also discard unpolled taps
    pad.blur()
    expect()
    pad.key(KEY['b'], 0, True)
    expect('b')
    pad.blur()
    expect()


def review(game):
    gx.enter(game, gx.PREPARED)
    gx.select_kiosk(game)
    route = gx.read_route()[:3]  # Right, Up, open the door
    gx.record(game, route)
    for key, target in (('start', gx.START), ('y', route[0][1]),
                        ('z', route[2][1]), ('x', route[1][1])):
        game.tap(key, wait=45)
        game.expect(target, f'kiosk review via {key}')
    print(f'{game.hz} Hz: QWERTZ Y/Z/X in kiosk review OK')


def run(pad, directory, args):
    image = args.rom.read_bytes()
    check(image[0x190:0x1a0] == b'6'.ljust(16), 'expected six-button cartridge header')
    check(pad.colors(), 'RGB565/0RGB1555 conversion or pitch mismatch')
    rom = directory / 'DerClou.bin'
    legacy = directory / 'DerClou.srm'
    rom.write_bytes(image)
    legacy.write_bytes(b'unused legacy save')
    register = None
    for hz in (None, 60, 50):
        with boot(pad, directory, args, hz) as game:
            game.frames(120)
            check(gx.ram_bytes(game, 'joyType', 1) == b'\x01', 'launcher did not select a six-button pad')
            game.tap('start', wait=45)
            title = game.screen()
            panel = Panel(title)
            panel.notices(title)
            # The native smoke test still uses the original V1 hotel code.
            # Exercise that migration and the current campaign separately.
            code = gx.REGISTER if hz else V1_KIOSK
            written = gx.enter(game, code, typo=True)
            if hz:
                restored = gx.campaign(game)
                gx.register_result(restored)
                if register is not None:
                    gx.same_campaign(register, restored, 'regional register restore')
                register = restored
            hotel = game.screen()
            game.tap('c', wait=45)
            panel.page(game, written, 1)
            for number in range(2, (len(written) + 139) // 140 + 1):
                game.tap('right', wait=35)
                panel.page(game, written, number)
            game.tap('a', wait=45)
            check(game.screen() == hotel, 'A did not return to hotel')
            game.tap('b', wait=45)
            check(game.screen() == title, 'B did not return to title')
            check(pad.audible() == 3, 'expected nonzero PCM in both channels')
            print(f'{game.hz} Hz ({"forced" if hz else "player default"}): 320x224 RGB title notices, '
                  f'checksum rejection, {len(code)}-character restore, {len(written)} displayed, title, '
                  f'PCM {min(game.sizes)}..{max(game.sizes)} bytes/frame OK')
            if hz:
                review(game)
        if hz:
            with boot(pad, directory, args, hz) as game:
                gx.controller(game, True)
                layouts(game)
                game.core.retro_set_controller_port_device(0, gx.PAD_3_BUTTON)
                gx.controller(game, False)
            print(f'{hz} Hz: short taps, aliases, QWERTY/QWERTZ, partial release and reset OK')
    check(set(directory.iterdir()) == {rom, legacy} and rom.read_bytes() == image
          and legacy.read_bytes() == b'unused legacy save', 'game directory changed')
    print('Private ROM and legacy save unchanged')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    args.core = args.core.resolve()
    for path in (args.rom, args.symbols, args.core):
        print(sha256(path.read_bytes()).hexdigest(), path)
    with TemporaryDirectory(prefix='launcher-', dir=args.rom.resolve().parent) as tmp:
        out = Path(tmp)
        lib = out / 'callbacks.so'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-shared', '-fPIC', Path(__file__).with_suffix('.c'), args.core, '-o', lib], check=True,
                       env=dict(os.environ, TMPDIR=tmp))
        pad = C.CDLL(str(lib))
        pad.boot.argtypes = [C.c_char_p, C.c_void_p]
        pad.requestPicture.restype = None
        pad.picture.restype = C.c_void_p
        pad.key.argtypes = [C.c_uint, C.c_uint, C.c_int]
        pad.blur.restype = pad.key.restype = pad.observe.restype = None
        game_dir = out / 'game'
        game_dir.mkdir()
        run(pad, game_dir, args)
