#!/usr/bin/env python3
"""Check both pad types, then run the six-button pub, campaign and password routes in BlastEm.

After building the ROM, from the repository root (tested on Linux arm64):

    git clone -b libretro https://github.com/libretro/blastem.git build/genesis/blastem/src
    git -C build/genesis/blastem/src checkout b910633a2564a167939891c1c66b8b8de0c6f22f
    TMPDIR="$PWD/build/genesis/blastem" make -C build/genesis/blastem/src -f Makefile.libretro -j4
    python3 -B genesis/tests/blastem.py

The test uses a local core, reads the unmodified ROM and matching SGDK symbols,
and passes only the hotel password to a new emulator process for Tante Emma.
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
import struct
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
# Keep the older B6 street fixture separate from the live Victoria run.
KIOSK_PASSWORD = ('GJAHCH5HBRFAKAANSDNBECE2E2W43HBJFJKLPQEAKZBJ5WV6NK8AEBKF2ALUAFRC'
                  'BPY5VUSX3GKSE4EKBPNQL6TV4XGHRPVLTM2GSDKQGUK2RAYJ')
VICTORIA_PASSWORD = ('GJAGKXCU5YFAKAANSDNBKATGBGFGKGY32LBLCLVMTACP2EHVFSDPRSBALKQACWSB'
                     'M2SMQ4N6X63LBY47EPLNP2WQR4EMLB544N9CPLCYVGHWUQD2WT')
SAFE_PASSWORD = ('GJAEUW83RJFAKAANSDNBKATGBGFGKGY32LBLCLVMTACPZ4MKJBCAXB8AEBKF2BFBUCWS'
                 'BM2SMP2385AVJC86QVFUFPMETEQPX3CLW244K7WFKGNDWUQD26H')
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
            # Shorten just the runs of walking commands in Tante Emma's
            # editor. Keep two frames down on the longer V3 password grid:
            # one can be missed on PAL. Tool actions and undo need full pauses.
            wait = 3
        if wait == 150:  # Skip a day of observation, including resident moves.
            return super().tap(*buttons, wait=wait)
        if self.fast_steps and wait == 100:
            # Undo recomputes 171 ticks. A shorter gap drops the replacement
            # step and silently changes the police draws even with full loot.
            return super().tap(*buttons, wait=wait)
        if self.compact:
            # Keep the full kiosk route below the PAL core's frame limit.
            # No change to button holds, replay timing or HUD checks.
            wait = 4 if wait == 12 else min(wait, 25)
        # Shorten long menu pauses to keep Tante Emma under 4,000 frames.
        super().tap(*buttons, wait=min(wait, 45))


def fast_result(game, expected):
    # BlastEm can present a frame during the game's transition into PLAY.
    # Allow one frame either side of the nominal x32 duration.
    cart.start_playback(game, fast=True)
    start = game.presented
    nominal = (expected.ticks * game.hz + 95) // 96
    game.frames(nominal - 2, 'c')
    check(game.mode() == cart.PLAY, 'x32 finished early')
    for _ in range(3):
        game.frames(1, 'c')
        if game.mode() == cart.RESULT:
            break
    game.expect(cart.RESULT, expected, 'x32 result')
    print(f'{game.hz} Hz: x32 tick {expected.ticks} in {game.presented - start} frames', flush=True)
    game.frames(6, 'c')


def campaign(game, title):
    cart.open_kiosk(game)
    route = cart.read_route()
    previous = cart.START
    for button, end in route:
        game.tap(*([button] * (end.count - previous.count)), wait=3)
        game.expect(cart.EDIT, end, f'record {button}')
        if end.ticks == 28:
            game.tap('up')
            game.expect(cart.EDIT, end, 'blocked by door')
        if end.ticks == 73:
            game.tap('b')
            game.expect(cart.EDIT, previous, 'undo door')
            game.tap('a')
            game.expect(cart.EDIT, end, 'reopen door')
        if end.ticks == 149:
            fast_result(game, end._replace(ticks=150))
            game.tap('b')
            game.expect(cart.EDIT, end, 'resume incomplete escape')
        previous = end
    cart.release_and_cancel(game, route)
    fast_result(game, end._replace(ticks=215))
    game.tap('a', wait=40)
    check(game.screen() != title, 'skipped police')
    if game.hz == 60:
        game.tap(*(['a'] * 9), 'down', *(['a'] * 4), wait=40)
    else:
        game.tap('start', 'down', *(['a'] * 4), wait=40)
    game.tap('start', wait=45)
    data = cart.campaign(game)
    check(struct.unpack_from('>III', data, 512) == (121, 176, 109) and data[861] == 62, 'post-learning payout')
    check(struct.unpack_from('>IH', data, 720) == (712897, 898), 'Maloya visit at 14:58')
    check(not any(data[524:720]), 'sold cash remained in inventory')
    cart.kiosk_history(data)
    code = cart.password(game)
    game.tap('b', wait=45)
    check(game.screen() == title, 'adventure did not return after settlement')
    print(f'{game.hz} Hz: undo, retry at tick 150, x32 £190 escape at tick 215, '
          'Justin, Maloya £121 at 14:58 and title OK', flush=True)
    return code


def exercise(game, phase, saved, safe):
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
    if phase == 'reenter':
        return cart.enter(game, saved, typo=True)
    if phase == 'safe':
        game.compact = True
        code, _ = kiosk_ui.both_job(game, title, *safe)
        check(code == SAFE_PASSWORD, 'safe password differs from Genesis Plus GX')
        return code
    if phase == 'recruit':
        from phone_ui import rehire
        cart.enter(game, saved, typo=True)
        rehire(game)
        code = cart.password(game)
        game.tap('b', wait=45)
        check(game.screen() == title, 'phone did not return to title')
        return code
    if phase == 'survey':
        cart.enter(game, saved)
        cart.survey_emma(game)
        return cart.password(game)
    if phase == 'restore':
        game.fast_steps = True
        return cart.second_job(game, saved, title, prepared=True)
    if phase == 'watling':
        return longplay.streets(game, saved, title, trip='shop')
    if phase == 'streets':
        return longplay.streets(game, saved, title, trip='survey')
    if phase == 'observe':
        return observation_ui.london(game, saved, title, cold_restore=True)
    if phase == 'day':
        return observation_ui.full_day(game, saved, title, cold_restore=True)
    if phase == 'inside':
        return observation_ui.interior(game, saved, title)
    if phase in ('info', 'shop'):
        game.compact = True  # allow for taxi rides and walking back to the hotel
    if phase == 'info':
        return information_ui.london(game, saved, title)
    if phase == 'shop':
        return information_ui.shop(game, saved, title)
    if phase == 'wait':
        return information_ui.waiting(game, saved, title, cold_restore=True)
    if phase == 'baker':
        return information_ui.baker_street(game, saved, title)
    if phase == 'record':
        return campaign(game, title)
    if phase == 'taxi':
        return cart.taxi(game, title)
    if phase == 'train':
        return cart.train(game, title)
    if phase == 'cancel':
        cart.open_kiosk(game, backtrack=True)
        game.tap('b', wait=40)
        check(game.screen() == title, 'leaving empty kiosk plan did not return to title')
        return
    game.tap('c', 'a', 'start', 'b', 'c', wait=30)
    check(game.screen() == title, 'invalid password / cancel')
    cart.pub(game, title, style)
    print(f'{game.hz} Hz: title notices, invalid password, cancel, monastery and ring branches, '
          'backtracking and title OK', flush=True)


def boot(path, rom, symbols, hz, phase, saved, safe=None):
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
            code = exercise(game, phase, saved, safe)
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
        safe = None
        if phase == 'safe':
            safe = longplay.world_offset(args.symbols), kiosk_ui.hud_font(args.rom, args.symbols)
        results = []
        for hz in (60, 50):
            with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
                job = pool.submit(boot, args.core.resolve(), args.rom.resolve(), symbols, hz, phase, saved, safe)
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
        print(f'BlastEm: {phase}, {len(code)} characters, exact cold restore OK', flush=True)
        return code

    for phase in ('pad3', 'pad6', 'taxi', 'train', 'pub', 'cancel', 'legacy-safe', 'legacy-streets', 'legacy-kiosk'):
        play(phase)
    for phase in ('fresh', 'late', 'safe'):
        cold_restore(phase)
    kiosk = cold_restore('record')
    check(kiosk == VICTORIA_PASSWORD, f'kiosk password differs from Genesis Plus GX: {kiosk}')
    hired = cold_restore('recruit', kiosk)
    surveyed = cold_restore('survey', hired)
    play('restore', surveyed)
    for phase in ('wait', 'streets', 'observe', 'day'):
        cold_restore(phase, KIOSK_PASSWORD)
    for phase in ('watling', 'inside', 'info', 'shop', 'baker'):
        play(phase, KIOSK_PASSWORD)
    print('BlastEm: kiosk, second job and street checkpoints matched across PAL and NTSC')


if __name__ == '__main__':
    main()
