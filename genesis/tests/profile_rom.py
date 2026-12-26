#!/usr/bin/env python3
"""Profile a built ROM with its matching SGDK 2.11 symbols and Genesis Plus GX.

Run from the root: python3 -B genesis/tests/profile_rom.py [--core PATH]
For a snapshot supply both --rom PATH and --symbols PATH. No save files are used.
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
import residents_ui
from cartridge import check


RAM = 65536
STACK = 0xa00  # SGDK default reservation; verify against the heap end marker
HEAP_END = RAM - STACK - 2


def layout(rom, symbols):
    image = rom.read_bytes()
    check(512 <= len(image) <= 0x400000 and not len(image) % 2, 'invalid unbanked ROM size')
    check(struct.unpack_from('>II', image, 0x1a0) == (0, len(image) - 1), 'incorrect ROM bounds')
    check(image[0x1b0:0x1bc] == b'  ' + bytes(10), 'expected a ROM-only cartridge')
    checksum = sum(word for word, in struct.iter_unpack('>H', image[512:])) & 0xffff
    check(checksum == struct.unpack_from('>H', image, 0x18e)[0], 'incorrect ROM checksum')

    offsets = cart.read_symbols(symbols)
    names = {'_bend', '_edata', 'map', 'second', 'panel', 'font', 'queueTransferSize',
             'queueIndex', 'queueSize', 'maxTransferPerFrame'}
    sizes = {}
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) != 3:
            continue
        addr, kind, name = fields
        name = name.partition('.lto_priv.')[0]
        if name in ('_stext', '_sdata'):
            sizes[name] = int(addr, 16)
        # GCC numbers showPage's local static 'second'; intro's 'map' is file scope.
        if name.startswith('second.'):
            name = 'second'
        if name in names and kind in 'BbDd':
            address = int(addr, 16)
            check(address & 0xff0000 == 0xff0000 and name not in offsets, f'unexpected symbol: {line}')
            offsets[name] = address & 0xffff
    missing = (names - offsets.keys()) | ({'_stext', '_sdata'} - sizes.keys())
    check(not missing, f'missing profiling symbols {sorted(missing)} in {symbols}')
    static, data = offsets['_bend'], sizes['_sdata']
    linked = sizes['_stext'] + data
    check(data == offsets['_edata'] <= static < HEAP_END and not static % 2, 'invalid static layout')
    check(linked <= len(image) and not any(image[linked:]), 'ROM and symbols disagree on padding')
    print(f'ROM: {len(image)} B ({linked} linked, {len(image) - linked} padding), '
          f'checksum {checksum:04X}, SHA-256 {sha256(image).hexdigest()}')
    print(f'Work RAM: {static} B static ({data} data + {static - data} BSS), '
          f'{HEAP_END - static} B heap arena + 2 B sentinel, {STACK} B stack reserve', flush=True)
    return offsets


class MemoryConsole(cart.Console):
    def start_sampling(self):
        check(len(self.ram) == RAM, 'expected 64 KiB of work RAM')
        self.stack = memoryview(self.ram).cast('B')[-STACK:]
        check(not any(self.stack), 'expected zeroed GX stack region')
        self.high_water = 0
        self.heap_ready = False

    def word(self, name):
        return struct.unpack_from('=H', self.ram, self.symbols[name])[0]

    def allocated(self):
        # SGDK MEM_getAllocated: block sizes include headers, bit 0 means used.
        pos = self.symbols['_bend']
        if not self.heap_ready and not self.word('_bend'):
            return 0
        self.heap_ready = True
        used = 0
        while pos < HEAP_END:
            header = struct.unpack_from('=H', self.ram, pos)[0]
            check(header >= 2, f'invalid heap block at {pos:#x}; check symbol file')
            size = header & ~1
            if header & 1:
                used += size
            pos += size
        check(pos == HEAP_END and not struct.unpack_from('=H', self.ram, pos)[0],
              'unexpected heap end; check stack reservation or symbol file')
        return used

    def frames(self, count, button=None):
        for _ in range(count):
            super().frames(1, button)
            # GX exposes native-endian words. Round the deepest nonzero byte
            # down to its word boundary and keep the high-water mark since boot.
            depth = len(bytes(self.stack).lstrip(b'\0'))
            self.high_water = max(self.high_water, (depth + 1) & ~1)
            self.record(self.allocated(), self.high_water,
                        self.word('queueTransferSize'), self.word('queueIndex'))


class Profiler(MemoryConsole):
    def record(self, *sample):
        self.samples.append(sample)

    def until_set(self, name, limit):
        for _ in range(limit):
            if self.word(name):
                return
            self.frames(1)
        check(self.word(name), f'timeout waiting for {name}')

    def finish(self, label, keep=0):
        count = len(self.samples) - keep
        check(count > 0, f'empty phase: {label}')
        peaks = tuple(map(max, zip(*self.samples[:count])))
        self.rows.append((label, count, *peaks))
        del self.samples[:count]

    def hud_text(self, row, column, length):
        # panel.c: plain HUD labels use font + character - 32. Mask off
        # palette, flip and priority bits from the queued 40-column tilemap.
        start = self.symbols['panel'] + 2 * (40 * row + column)
        tiles = struct.unpack_from(f'={length}H', self.ram, start)
        font = self.word('font')
        return ''.join(chr(32 + i) if 0 <= i < 95 else '?' for i in
                       ((tile & 0x7ff) - font for tile in tiles))

    def starford_example(self, world, title):
        # Crew layout as in longplay.Finale. guardState is the high byte
        # of the last word of each 42-byte actor; result is the low byte.
        actors = world + 4
        clock = actors + 8 * 42

        def state():
            high, low, calls, status = struct.unpack_from('=2H6xH4xH', self.ram, clock)
            guards = tuple(struct.unpack_from('=H', self.ram, actors + i * 42 + 40)[0] >> 8
                           for i in range(4, 7))
            return high * 65536 + low, calls, status & 255, guards

        self.tap('right', 'up', 'a', wait=40)
        # The result and mission settlement can span several VBlanks.
        for _ in range(1500):
            self.frames(16, 'c')
            if self.hud_text(6, 4, 9) == 'loslassen':
                self.frames(8)
            if state()[2] and self.hud_text(6, 1, 4) == 'Ziel':
                break
        final = state()
        check(final == (6090, 17, 1, (2, 2, 2)), f'Starford ticks/calls/result/guards: {final}')
        data = cart.campaign(self)
        check(data[807] == 1 and data[865] == 6 and self.hud_text(6, 1, 14) == 'Ziel erreicht!',
              'Starford example did not show a successful solo finish')
        check(self.hud_text(3, 1, 15) == 'Wachen K.O. 3/3' and
              self.hud_text(3, 21, 14) == 'Funksignale 17', 'incorrect Starford counters')
        self.tap('a', wait=50)
        check(self.screen() == title, 'example replay did not return')

        # Restart during a second run after the first knockout. Check that
        # the simulation actually advances again before leaving with B.
        self.tap('right', 'up', 'a', wait=40)
        for _ in range(200):
            self.frames(16, 'c')
            if state()[3][0] == 2:
                break
        check(state()[3][0] == 2, 'missing first guard knockout before restart')
        # Release fast-forward and let the knockout redraw finish. A two-frame
        # press during a multi-frame upload can fall between controller reads.
        self.frames(12)
        self.tap('start')
        for _ in range(self.hz * 2):
            self.frames(1)
            ticks, calls, result, guards = state()
            if 0 < ticks < 363 and not calls and not result and guards == (0, 0, 0):
                break
        else:
            raise RuntimeError(f'Starford example did not restart: {state()}')
        self.tap('b', wait=50)
        check(self.screen() == title, 'B did not exit the restarted example')

    def atlas(self, title):
        self.tap('left', wait=40)
        first = self.screen()
        # The entrance need not be the first marked object. Traverse the
        # first floor's complete target list in both directions.
        target = self.hud_text(3, 6, 7).strip()
        current, total = map(int, target.split('/'))
        check(1 <= current <= total and total > 1, f'unexpected atlas targets: {target}')
        for button, step in (('a', 1), ('left+a', -1)):
            for _ in range(total):
                self.tap(button, wait=30)
                current = (current - 1 + step) % total + 1
                actual = self.hud_text(3, 6, 7).strip()
                check(actual == f'{current}/{total}', f'{button}: expected {current}/{total}, got {actual}')
            check(self.screen() == first, f'{button}: atlas target wrap left stale pixels')

        for building in range(1, 29):
            actual = self.hud_text(0, 1, 2).strip()
            check(actual == str(building), f'expected atlas building {building}, got {actual}')
            if building == 28:
                last = self.screen()
            self.tap('a', 'c', 'c', 'start', wait=30)
        check(self.screen() == first, 'Start did not wrap from building 28 to 1')
        self.tap('left+start', wait=30)
        check(self.screen() == last, 'Left+Start did not wrap from building 1 to 28')
        self.tap('b', wait=40)
        check(self.screen() == title, 'atlas did not return')

    def known_interior(self, code, title):
        # Restore the result of a full watch. No one-hour shortcut or RAM edits.
        cart.enter(self, code)
        longplay.taps(self, 'DAADAD4AADA', wait=25)  # Dan has already greeted Matt
        check(self.hud_text(1, 1, 30) == 'Kenntnis 255/255    Objekte 83', 'incomplete floor')
        check(self.hud_text(3, 1, 9) == 'Ziel 1/19', 'missing interior targets')
        door = self.screen()
        self.tap('left+a', 'a', wait=30)
        check(self.screen() == door, 'interior target wrap left stale pixels')
        longplay.taps(self, 'A12')
        check(self.hud_text(3, 1, 10) == 'Ziel 13/19' and self.hud_text(4, 1, 5) == 'Kasse' and
              self.hud_text(5, 1, 17) == 'Beute: Geld  $128', 'register missing after full watch')
        till = self.screen()
        self.tap('z', wait=30)
        check(self.hud_text(3, 1, 4) == 'Geld' and self.hud_text(4, 1, 9) == 'Wert $128',
              'wrong interior contents')
        self.tap('b', wait=30)
        check(self.screen() == till, 'contents did not restore the register')
        longplay.taps(self, 'BUA')
        check(observation_ui.state(self) == (712899, 1055, 255, 254, 1, 0), 'wrong state after LOOK')
        information_ui.building_record(self, title, 255, 254)
        information_ui.home_from_emma(self, 'DA')
        longplay.taps(self, 'B')
        check(observation_ui.state(self)[1] == 1092 and self.screen() == title,
              'wrong clock or exit after full watch')
        print(f'{self.hz} Hz: restored watch, 83 objects, target 13/19 £128, hotel at 18:12', flush=True)

    def pub(self, title):
        # Stop on the overnight arrival, decline Justin's first offer and
        # take the second. Exercise both profile pages on the street stack.
        residents_ui.type_code(self, residents_ui.Panel(title), residents_ui.NIGHT)
        self.tap('start', wait=85)
        longplay.taps(self, 'DAAU2A')
        self.frames(self.hz * 4, 'c')
        self.frames(30)
        longplay.taps(self, 'BYDA5DAAB')
        data = cart.campaign(self)
        check(data[436:438] == bytes([20, 7]) and data[510:512] == bytes([2, 75]),
              'Justin: expected reduced sympathy, no join, two offers')
        longplay.taps(self, 'YDA6BXDADARBBBB')
        data = cart.campaign(self)
        check(data[436:438] == bytes([20, 14]) and data[510:512] == bytes([3, 90]),
              'Justin: expected a file, join and no more job question')
        check(struct.unpack_from('>IH', data, 720) == (712898, 45), 'Talk twice and Look: 15 minutes')
        longplay.taps(self, 'A3B')
        data = cart.campaign(self)
        check(struct.unpack_from('>IH', data, 720) == (712898, 71), 'pub walk home: 26 minutes')
        # NIGHT is a V2 import. Talking twice to the already known Justin
        # must not manufacture a new introduction.
        cart.contact_order(data, ())
        code = cart.password(self)
        self.tap('b', wait=55)
        check(self.screen() == title, 'pub did not return to title')
        cart.enter(self, code)
        cart.same_campaign(data, cart.campaign(self), 'Justin after offers')
        self.tap('b', wait=55)
        check(self.screen() == title, 'pub restore did not return to title')
        return code

    def run(self, world, glyphs):
        self.ram = self.memory(cart.SYSTEM_RAM)
        self.start_sampling()
        self.samples, self.rows = [], []
        route = cart.read_route()

        self.until_set('map', self.hz * 5)  # first intro tile map
        self.finish('boot')
        self.until_set('second', self.hz * 180)  # first title panel bank swap
        self.finish('intro')
        title = self.screen()
        cart.PanelStyle(title).notices(title)
        cart.open_kiosk(self)
        plan = kiosk_ui.Kiosk(self, world, glyphs)
        self.finish('Victoria -> edit')

        cart.record(self, route)
        plan.expect(214)
        plan.text(8, 1, '190')
        plan.text(30, 1, 'Am Auto')
        self.finish('record')

        # Check all ten action ends. Measure after the A confirmation edge;
        # exclude both Start presses and the wait for Fahndung.
        elapsed = cart.playback(self, route)
        tail = 2 * self.hz + cart.RESULT_FRAMES  # escape picture 211 and Fahndung
        self.finish('review + commit', keep=elapsed + tail)
        self.finish('replay', keep=tail)
        plan.totals(0, 130, 0, 84)
        plan.totals(1, 0, 0, 0)
        self.finish('settlement')
        # Read the rendered inquiry, then check the unsold loot and history
        # at the hotel after Briggs's call, before answering the sailor.
        pending, room = kiosk_ui.london(self, title, 'register')
        cart.contact_order(room, cart.KIOSK_ORDER)
        cart.learned(room, (55, 30, 40, 60), 121)
        cart.police_memory(room, 26, 0)
        check(pending == cart.PENDING, 'normal playback changed the pre-sailor password')
        self.finish('report -> hotel')
        # Include both tracks, the safe and police settlement in the samples.
        kiosk_code, safe = kiosk_ui.both_job(self, title, world, glyphs)
        cart.contact_order(safe, cart.KIOSK_ORDER)
        cart.learned(safe, (59, 30, 40, 60), 121)
        kiosk_ui.police_memory(safe, (9801, 9840), (27, 10), 15, 90)
        self.finish('Kiosk safe')
        title = cart.unlock(self, title)
        self.finish('unlock extras')
        # Profile a four-burglar, three-guard track, then every floor atlas.
        self.tap('right', 'a', wait=25)
        self.frames(self.hz * 4, 'c')
        self.tap('b', wait=40)
        check(self.screen() == title, 'radio practice did not return')
        self.finish('Starford radio')
        self.starford_example(world, title)
        self.finish('Starford example')
        self.atlas(title)
        self.finish('survey')
        print(f'{self.hz} Hz: kiosk £190 at tick 215, £380 at 271; Starford 3 KOs, 17 calls, win at 6090, '
              'restart and exit; atlas target and building wrap both ways OK', flush=True)
        codes = [cart.adventure(self, route, title)]
        self.finish('adventure')
        from blastem import KIOSK_PASSWORD
        longplay.streets(self, KIOSK_PASSWORD, title)
        information_ui.baker_street(self, KIOSK_PASSWORD, title)
        information_ui.waiting(self, KIOSK_PASSWORD, title)
        self.finish('London streets')
        pub_code = self.pub(title)
        self.finish('Look and Talk')
        visits = [observation_ui.london(self, KIOSK_PASSWORD, title),
                  observation_ui.full_day(self, KIOSK_PASSWORD, title)]
        observation_ui.interior(self, KIOSK_PASSWORD, title)
        self.known_interior(visits[1], title)
        self.finish('Observation')
        information_ui.london(self, KIOSK_PASSWORD, title)
        information_ui.shop(self, KIOSK_PASSWORD, title)
        self.finish('Information')
        import garage_ui
        repaired, garage, _ = garage_ui.repair(self, title, KIOSK_PASSWORD)
        cart.contact_order(garage, (20,))  # Dan's first ride on the legacy route
        self.finish('Garage')
        codes.append(cart.second_job(self, codes[-1], title))
        self.finish('Tante Emma')
        longplay.continuing_jobs(self, codes, title)
        self.finish('jobs 3-9')
        visits.append(observation_ui.tower(self, codes[-1], title))
        self.finish('Tower visit')
        longplay.final_jobs(self, codes, title, world)
        self.finish('final missions')
        check(self.heap_ready, 'heap not initialized')
        check(self.high_water < STACK, 'stack reserve exhausted')
        saved = codes + visits + [pending, kiosk_code, pub_code, repaired]
        return self.rows, self.word('maxTransferPerFrame'), self.word('queueSize'), saved


def profile(path, rom, symbols, hz, world, glyphs):
    with TemporaryDirectory() as directory:
        game = Profiler(path, hz, symbols, directory)
        core = game.core
        core.retro_init()
        loaded = False
        try:
            info = cart.GameInfo(os.fsencode(rom), None, 0, None)
            loaded = core.retro_load_game(C.byref(info))
            check(loaded, f'could not load {rom}')
            core.retro_set_controller_port_device(0, cart.PAD_6_BUTTON)
            check(core.retro_get_region() == (hz == 50), f'core did not select {hz} Hz')
            return game.run(world, glyphs)
        finally:
            if loaded:
                core.retro_unload_game()
            core.retro_deinit()


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--core', type=Path, default=cart.CORE)
    cli.add_argument('--rom', type=Path, default=cart.ROM)
    cli.add_argument('--symbols', type=Path, default=cart.SYMBOLS)
    args = cli.parse_args()
    try:
        symbols = layout(args.rom, args.symbols)
        glyphs = kiosk_ui.hud_font(args.rom, args.symbols)
        print(f'GX core SHA-256 {sha256(args.core.read_bytes()).hexdigest()}', flush=True)
        previous = None
        for hz in (60, 50):
            # A fresh core per region, as in cartridge.py.
            with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
                job = pool.submit(profile, args.core.resolve(), args.rom.resolve(), symbols, hz,
                                  longplay.world_offset(args.symbols), glyphs)
                rows, capacity, slots, saved = job.result()
            print(f'\n{hz} Hz, SGDK DMA limits: {capacity} units, {slots} entries')
            print('phase            frames  nominal s   heap B  stack* B   DMA  entries')
            for name, count, heap, stack, dma, entries in rows:
                print(f'{name:16} {count:6} {count/hz:10.3f} {heap:8} {stack:9} {dma:5} {entries:8}')
            peak = max(row[2] for row in rows)
            print(f'Heap minimum free: {HEAP_END - symbols["_bend"] - peak} B; '
                  '10 action ends OK, £190, escape at tick 215', flush=True)
            check(previous is None or saved == previous, 'region-dependent passwords')
            previous = saved
        print('Campaign passwords identical. Menu/record times include scripted waits.')
        print('Frame-end peaks only. Stack* = deepest visible nonzero word since boot (estimate).')
        print('DMA = queued VRAM bytes + CRAM/VSRAM words; excludes immediate transfers.')
    except (OSError, RuntimeError, ValueError) as exc:
        cli.error(str(exc))


if __name__ == '__main__':
    main()
