#!/usr/bin/env python3
"""Check both pad types, then run the six-button pub, campaign and password routes in BlastEm.

After building the ROM, from the repository root (tested on Linux arm64):

    git clone -b libretro https://github.com/libretro/blastem.git build/genesis/blastem/src
    git -C build/genesis/blastem/src checkout b910633a2564a167939891c1c66b8b8de0c6f22f
    TMPDIR="$PWD/build/genesis/blastem" make -C build/genesis/blastem/src -f Makefile.libretro -j4
    python3 -B genesis/tests/blastem.py

The test uses a local core, reads the unmodified ROM and matching SGDK symbols,
and passes only hotel passwords between emulator processes. Check both jobs,
including the Fiat search at the kiosk and its seizure after Tante Emma.
On this arm64 core a long PAL session produced 3,997 video callbacks in one
retro_run after 4,003 frames. Each route therefore runs in a separate process,
checks one callback per frame and uses x32 for complete kiosk replays. Use
cartridge.py in Genesis Plus GX for frame-exact normal-speed playback.
"""

import argparse
from concurrent.futures import ProcessPoolExecutor
import ctypes as C
from hashlib import sha256
import multiprocessing
import os
from pathlib import Path
from tempfile import TemporaryDirectory

import cartridge as cart
import kiosk_ui
import longplay
import observation_ui
import information_ui
import password_ui
from cartridge import check


WORK = cart.BUILD / 'blastem'
CORE = WORK / 'src' / f'blastem_libretro.{cart.SUFFIX}'
# Historical street fixture. The live route uses cart.PENDING
# and cart.REGISTER, with a cold boot between the inquiry and the sale.
KIOSK_PASSWORD = ('GJAHCH5HBRFAKAANSDNBECE2E2W43HBJFJKLPQEAKZBJ5WV6NK8AEBKF2ALUAFRC'
                  'BPY5VUSX3GKSE4EKBPNQL6TV4XGHRPVLTM2GSDKQGUK2RAYJ')
# libblastem.c poll_input: RetroPad B/A/R and Y/X/L drive A/B/C and X/Y/Z.
BUTTONS = dict(cart.BUTTONS, a=0, b=8, c=11, x=1, y=9, z=10)


class SystemInfo(C.Structure):
    _fields_ = [('name', C.c_char_p), ('version', C.c_char_p), ('extensions', C.c_char_p),
                ('need_fullpath', C.c_bool), ('block_extract', C.c_bool)]


class BlastEm(cart.Console):
    compact = False
    fast_steps = False

    def __init__(self, path, hz, symbols, directory, *, three_button=False):
        self.core = core = C.CDLL(str(path))
        self.hz, self.symbols = hz, symbols
        self.mask = self.presented = 0
        self.capture = False
        self.pixel_size = 0
        core.retro_get_memory_data.restype = C.c_void_p
        core.retro_get_memory_size.restype = C.c_size_t
        core.retro_load_game.restype = C.c_bool
        core.retro_run.restype = None
        info = SystemInfo()
        core.retro_get_system_info(C.byref(info))
        check(info.name == b'BlastEm', 'expected a BlastEm libretro core')
        print(f'BlastEm {info.version.decode()}, {hz} Hz', flush=True)

        # retro_set_controller_port_device is a no-op in BlastEm. Select the
        # device through the core options and require the core to query them.
        options = {b'blastem_region': b'E' if hz == 50 else b'U',
                   b'blastem_force_region': b'on',
                   b'blastem_io_1': b'gamepad3.1' if three_button else b'gamepad6.1',
                   b'blastem_io_2': b'none'}
        self.pending = set(options)
        directory = os.fsencode(directory)
        U, P, S, H = C.c_uint, C.c_void_p, C.c_size_t, C.c_int16

        @C.CFUNCTYPE(C.c_bool, U, P)
        def environment(cmd, data):
            if cmd in (9, 31):  # system/save directory
                C.cast(data, C.POINTER(C.c_char_p))[0] = directory
            elif cmd == 10:  # SET_PIXEL_FORMAT: XRGB8888
                self.pixel_size = 4 if U.from_address(data).value == 1 else 0
                return bool(self.pixel_size)
            elif cmd == 15:  # GET_VARIABLE; leave other settings at core defaults
                var = C.cast(data, C.POINTER(C.c_char_p))
                self.pending.discard(var[0])
                var[1] = options.get(var[0])
                return var[1] is not None
            else:
                return False
            return True

        @C.CFUNCTYPE(None, P, U, U, S)
        def video(data, width, height, pitch):
            self.presented += 1
            if self.capture and data and width == 320 and height == (240 if hz == 50 else 224):
                # Auto overscan leaves eight lines of border on each side in PAL V28.
                top = (height - 224) // 2
                self.image = b''.join(C.string_at(data + row * pitch, width * self.pixel_size)
                                      for row in range(top, top + 224))

        @C.CFUNCTYPE(H, U, U, U, U)
        def state(port, device, index, button):
            if port or device != 1 or index or button >= 16:
                return 0
            return (self.mask >> button) & 1

        self.callbacks = dict(environment=environment, video_refresh=video, input_state=state,
                              input_poll=C.CFUNCTYPE(None)(lambda: None),
                              audio_sample_batch=C.CFUNCTYPE(S, P, S)(lambda data, n: n))
        for name, callback in self.callbacks.items():
            getattr(core, 'retro_set_' + name)(callback)

    def frames(self, count, button=None):
        check(self.presented + count < 4000, f'BlastEm route exceeds 3999 frames at {self.presented}')
        self.mask = sum(1 << BUTTONS[key] for key in button.split('+')) if button else 0
        for _ in range(count):
            previous = self.presented
            self.core.retro_run()
            check(self.presented == previous + 1,
                  f'got {self.presented - previous} video callbacks at frame {previous}')

    def tap(self, *buttons, wait=12):
        if self.fast_steps and wait == 12 and all(key in ('up', 'down', 'left', 'right') for key in buttons):
            # Make room for escape picture 211 by shortening the gap
            # between walking commands. Keep two frames down per press.
            wait = 2
        if wait == 150:  # Skip a day of observation, including resident moves.
            return super().tap(*buttons, wait=wait)
        if self.fast_steps and wait == 100:
            # Undo recomputes 171 ticks. A shorter gap drops the replacement
            # step and silently changes the police draws even with full loot.
            return super().tap(*buttons, wait=wait)
        if self.fast_steps:
            # Keep the 30-frame mission entry wait for Tante Emma at 60 Hz.
            wait = min(wait, 30)
        if self.compact:
            # Keep the full kiosk route below the PAL core's frame limit.
            # No change to button holds, replay timing or HUD checks.
            wait = 4 if wait == 12 else min(wait, 25)
        # Shorten long menu pauses to keep Tante Emma under 4,000 frames.
        super().tap(*buttons, wait=min(wait, 45))


def campaign(game, title, saved):
    cart.enter(game, saved)
    cart.select_kiosk(game)
    route = cart.read_route()
    cart.record(game, route)
    cart.cancel_review(game, route)
    cart.fast_playback(game, route, release=True, pause=True)
    # Fast playback ends with C held. Release before opening the details.
    game.frames(8)
    kiosk_ui.police_pages(game, password_ui.Panel(title), (9801, 9840), (26, 0),
                          car=15, strike=255, share=62, loot=190, hours=3, effective=61, minutes=187,
                          trails=((41, 0, 39, 0, 0, 0, 0), (0,) * 7))
    code = cart.register_pending(game)
    game.tap('b', wait=45)
    check(game.screen() == title, 'adventure did not return after settlement')
    print(f'{game.hz} Hz: undo, cancel review, x32 £190 escape at tick 215, '
          'Fiat missed after 3 hours, Justin released, sailor pending at 17:47 and title OK', flush=True)
    return code


def exercise(game, phase, saved, resources):
    game.ram = game.memory(cart.SYSTEM_RAM)
    check(len(game.ram) == 65536, 'expected 64 KiB of work RAM')
    game.frames(120)
    intro = game.screen()
    game.tap('start', wait=45)
    title = game.screen()
    style = cart.PanelStyle(title)
    style.footer(intro, 'intro')
    style.notices(title)
    if phase in password_ui.FIXTURES:
        return password_ui.fixture(game, title, phase)
    if phase == 'hotel':
        from story_ui import hotel
        return hotel(game, title, *resources)
    if phase == 'reenter':
        return cart.enter(game, saved, typo=True)
    if phase == 'sale':
        cart.enter(game, saved)
        return cart.sell_register(game, title)
    if phase == 'safe':
        game.compact = game.fast_steps = True
        cart.enter(game, saved)
        cart.select_kiosk(game)
        code, _ = kiosk_ui.both_job(game, title, *resources, prepared=True)
        check(code == kiosk_ui.SAFE_PASSWORD, 'safe password differs from Genesis Plus GX')
        return code
    if phase == 'recruit':
        cart.enter(game, saved, typo=True)
        cart.register_result(cart.campaign(game))
        code = cart.hire_driver(game)
        game.tap('b', wait=45)
        check(game.screen() == title, 'phone did not return to title')
        return code
    if phase == 'watch':
        cart.enter(game, saved)
        return cart.observe_emma(game)
    if phase == 'restore':
        game.fast_steps = True
        return cart.second_job(game, saved, title, prepared=True)
    if phase == 'watling':
        return longplay.streets(game, saved, title, trip='shop')
    if phase == 'streets':
        return longplay.streets(game, saved, title, trip='emma')
    if phase == 'observe':
        return observation_ui.london(game, saved, title, cold_restore=True)
    if phase == 'day':
        return observation_ui.full_day(game, saved, title, cold_restore=True)
    if phase in ('inside', 'info', 'shop'):
        game.compact = True  # allow for taxi rides and walking back to the hotel
    if phase == 'inside':
        return observation_ui.interior(game, saved, title)
    if phase == 'info':
        return information_ui.london(game, saved, title)
    if phase == 'shop':
        return information_ui.shop(game, saved, title)
    if phase == 'wait':
        return information_ui.waiting(game, saved, title, cold_restore=True)
    if phase == 'baker':
        return information_ui.baker_street(game, saved, title)
    if phase == 'record':
        game.compact = True
        return campaign(game, title, saved)
    if phase == 'taxi':
        return cart.taxi(game, title)
    if phase == 'train':
        return cart.train(game, title)
    if phase == 'cancel':
        game.compact = True
        cart.open_kiosk(game, backtrack=True)
        game.tap('b', wait=40)
        cart.arrival(game, 1306, 0x10a75839, money=12)
        code = cart.checkpoint(game, 'QAEJLQYB3FABAAESDNBKATA4KUUPRAADKYUP4QCW46JAAWPAGGJAPASLK'
                              'QABLJSX6JMCEGR8BKBHJKPXFPFNUFEX3JKBRDCKT332W36AAAA3QWVYAUYMG', 'cancel')
        game.tap('b', wait=40)
        check(game.screen() == title, 'leaving empty kiosk plan did not return through hotel')
        return code
    if phase == 'prepare':
        game.compact = True
        cart.prepare_kiosk(game)
        return cart.checkpoint(game, cart.PREPARED, 'prepared')
    game.tap('c', 'a', 'start', 'b', 'c', wait=30)
    check(game.screen() == title, 'invalid password / cancel')
    cart.pub(game, title, style)
    print(f'{game.hz} Hz: title notices, invalid password, cancel, monastery and ring branches, '
          'backtracking and title OK', flush=True)


def boot(path, rom, symbols, hz, phase, saved, resources=()):
    with TemporaryDirectory(dir=WORK) as directory:
        game = BlastEm(path, hz, symbols, directory, three_button=phase == 'pad3')
        core = game.core
        core.retro_init()
        info = cart.GameInfo(os.fsencode(rom), None, 0, None)
        loaded = False
        try:
            loaded = core.retro_load_game(C.byref(info))
            check(loaded, f'could not load {rom}')
            check(not game.pending, f'unsupported BlastEm options: {game.pending}')
            check(game.pixel_size == 4, 'expected BlastEm XRGB8888 output')
            check(core.retro_get_region() == (hz == 50), f'core did not select {hz} Hz')
            check(core.retro_get_memory_size(0) == 0, 'unexpected cartridge save RAM')
            if phase in ('pad3', 'pad6'):
                return cart.controller(game, phase == 'pad6')
            code = exercise(game, phase, saved, resources)
            checkpoint = f', password {code}' if code else ''
            print(f'{hz} Hz {phase}: {game.presented} frames{checkpoint}', flush=True)
            if code:
                return code, cart.campaign(game)
        finally:
            if loaded:
                core.retro_unload_game()
            core.retro_deinit()


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument('--core', type=Path, default=CORE)
    cli.add_argument('--rom', type=Path, default=cart.ROM)
    cli.add_argument('--symbols', type=Path, default=cart.SYMBOLS)
    args = cli.parse_args()
    WORK.mkdir(parents=True, exist_ok=True)
    for path in (args.core, args.rom, args.symbols):
        if not path.is_file():
            cli.error(f'missing file: {path}')
        print(f'{path.name} SHA-256 {sha256(path.read_bytes()).hexdigest()}', flush=True)
    symbols = cart.read_symbols(args.symbols)

    def play(phase, saved=None):
        # Only the code enters the next process. Keep the RAM snapshot on
        # this side for comparison, never as an emulator input.
        resources = ()
        if phase == 'safe':
            resources = longplay.world_offset(args.symbols), kiosk_ui.hud_font(args.rom, args.symbols)
        elif phase == 'hotel':
            resources = (args.symbols.resolve(),)  # matching resident placement table
        results = []
        for hz in (60, 50):
            with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
                job = pool.submit(boot, args.core.resolve(), args.rom.resolve(), symbols, hz, phase, saved, resources)
                try:
                    results.append(job.result())
                except (RuntimeError, ValueError, OSError) as exc:
                    cli.error(f'{hz} Hz {phase}: {exc}')
        if results[0] is None:
            check(results[1] is None, f'{phase}: unexpected PAL password')
            return
        code, data = results[0]
        check(results[1] and results[1][0] == code, f'{phase}: PAL and NTSC passwords differ')
        cart.same_campaign(data, results[1][1], f'{phase} PAL vs NTSC')
        return code, data

    def cold_restore(phase, saved=None):
        code, before = play(phase, saved)
        _, after = play('reenter', code)
        cart.same_campaign(before, after, f'BlastEm {phase} cold restore')
        if phase in ('cancel', 'prepare', 'safe', 'record'):
            cart.contact_order(after, cart.KIOSK_ORDER)
        if phase in ('sale', 'recruit', 'watch', 'restore'):
            cart.contact_order(after, cart.MALOYA_ORDER)
        if phase == 'restore':
            cart.learned(after, (70, 40, 50, 70), 133)
            cart.police_memory(after, 23, 6, seized=True)
        print(f'BlastEm: {phase}, {len(code)} characters, exact cold restore OK', flush=True)
        return code

    for phase in ('pad3', 'pad6', 'taxi', 'train', 'pub', 'legacy-safe', 'legacy-streets', 'legacy-kiosk'):
        play(phase)
    for phase in ('fresh', 'late', 'cancel'):
        cold_restore(phase)
    prepared = cold_restore('prepare')
    cold_restore('safe', prepared)
    pending = cold_restore('record', prepared)
    kiosk = cold_restore('sale', pending)
    hired = cold_restore('recruit', kiosk)
    observed = cold_restore('watch', hired)
    cold_restore('restore', observed)
    for phase in ('wait', 'streets', 'observe', 'day'):
        cold_restore(phase, KIOSK_PASSWORD)
    for phase in ('watling', 'inside', 'info', 'shop', 'baker'):
        play(phase, KIOSK_PASSWORD)
    play('hotel')  # synthetic V7 checkpoint, independent of the earned route
    print('BlastEm: kiosk, second job and street checkpoints matched across PAL and NTSC')


if __name__ == '__main__':
    main()
