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
import longplay
from cartridge import check


RAM = 65536
STACK = 0xa00  # SGDK default reservation; verify against the heap end marker
HEAP_END = RAM - STACK - 2


def layout(rom, symbols):
    image = rom.read_bytes()
    check(512 <= len(image) <= 0x200000 and not len(image) % 2, 'invalid ROM size for SRAM mapper')
    check(struct.unpack_from('>II', image, 0x1a0) == (0, len(image) - 1), 'incorrect ROM bounds')
    check(struct.unpack_from('>2sHII', image, 0x1b0) == (b'RA', 0xf820, 0x200001, 0x20ffff),
          'expected 32 KiB odd-byte SRAM')
    checksum = sum(word for word, in struct.iter_unpack('>H', image[512:])) & 0xffff
    check(checksum == struct.unpack_from('>H', image, 0x18e)[0], 'incorrect ROM checksum')

    offsets = cart.read_symbols(symbols)
    names = {'_bend', '_edata', 'map', 'second', 'saved', 'queueTransferSize',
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


class Profiler(cart.Console):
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
            self.samples.append((self.allocated(), self.high_water,
                                 self.word('queueTransferSize'), self.word('queueIndex')))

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

    def run(self, world):
        self.ram = self.memory(cart.SYSTEM_RAM)
        check(len(self.ram) == RAM, 'expected 64 KiB of work RAM')
        self.stack = memoryview(self.ram).cast('B')[-STACK:]
        check(not any(self.stack), 'expected zeroed GX stack region')
        self.high_water = 0
        self.heap_ready = False
        self.samples, self.rows = [], []
        sram = self.memory(cart.SAVE_RAM)  # retain before GX hides untouched SRAM
        route = cart.read_route()

        self.until_set('map', self.hz * 5)  # first intro tile map
        self.finish('boot')
        self.until_set('second', self.hz * 180)  # first title panel bank swap
        self.finish('intro')
        title = self.screen()
        self.tap('down', 'a', *(['a'] * 12))
        self.expect(cart.EDIT, cart.START, 'Briggs shortcut')
        self.finish('Briggs -> edit')

        previous = cart.START
        for button, end in route:
            for _ in range(end.count - previous.count):
                self.tap(button, wait=3)
            self.expect(cart.EDIT, end, f'record {button}')
            previous = end
        self.finish('record')

        before = bytes(sram)
        self.tap('c')
        self.finish('save menu')
        self.frames(1, 'a')
        self.until_set('saved', self.hz)
        self.expect(cart.EDIT, previous, 'save slot 1')
        saved = bytes(sram)
        check(saved != before, 'save did not change SRAM')
        self.finish('save confirm')

        # cartridge.playback verifies both sides of each SDL action boundary.
        # Separate the Start press through entry into PLAY from the timed ticks.
        elapsed = cart.playback(self, route)
        self.finish('enter PLAY', keep=elapsed)
        self.finish('replay')
        self.tap('a', wait=45)
        check(self.screen() == title, 'result did not return to title')
        self.finish('return')
        # Profile a four-burglar, three-guard track, then every floor atlas.
        self.tap('right', 'a', wait=25)
        self.frames(self.hz * 4, 'c')
        self.tap('b', wait=40)
        check(self.screen() == title, 'radio practice did not return')
        self.finish('Starford radio')
        self.tap('right', 'up', 'a', wait=40)
        # A simulation update can span multiple VBlanks on busy floors.
        for _ in range(1500):
            self.frames(16, 'c')
            high, low = struct.unpack_from('=2H', self.ram, world + 4 + 8 * 42)
            if high or low >= 6090:
                break
        self.frames(50)
        high, low = struct.unpack_from('=2H', self.ram, world + 4 + 8 * 42)
        check(high == 0 and low == 6090, f'Starford example stopped at {high * 65536 + low}')
        self.tap('a', wait=50)
        check(self.screen() == title, 'example replay did not return')
        self.finish('Starford example')
        self.tap('left', wait=40)
        for _ in range(28):
            self.tap('a', 'c', 'c', 'start', wait=30)
        self.tap('b', wait=40)
        check(self.screen() == title, 'atlas did not return')
        self.finish('survey')
        # Adventure requires empty slot 1 for the post-replay checkpoint.
        sram[:] = before
        cart.adventure(self, route, title, sram)
        self.finish('adventure')
        cart.second_job(self, sram, title)
        self.finish('Tante Emma')
        longplay.continuing_jobs(self, sram, title)
        self.finish('jobs 3-9')
        longplay.final_jobs(self, sram, title, world)
        self.finish('final missions')
        check(self.heap_ready, 'heap not initialized')
        check(self.high_water < STACK, 'stack reserve exhausted')
        return self.rows, self.word('maxTransferPerFrame'), self.word('queueSize'), saved + bytes(sram)


def profile(path, rom, symbols, hz, world):
    with TemporaryDirectory() as directory:
        game = Profiler(path, hz, symbols, directory)
        core = game.core
        core.retro_init()
        loaded = False
        try:
            info = cart.GameInfo(os.fsencode(rom), None, 0, None)
            loaded = core.retro_load_game(C.byref(info))
            check(loaded, f'could not load {rom}')
            core.retro_set_controller_port_device(0, cart.PAD_3_BUTTON)
            check(core.retro_get_region() == (hz == 50), f'core did not select {hz} Hz')
            return game.run(world)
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
        print(f'GX core SHA-256 {sha256(args.core.read_bytes()).hexdigest()}', flush=True)
        previous = None
        for hz in (60, 50):
            # A fresh core and blank SRAM per region, as in cartridge.py.
            with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
                job = pool.submit(profile, args.core.resolve(), args.rom.resolve(), symbols, hz,
                                  longplay.world_offset(args.symbols))
                rows, capacity, slots, saved = job.result()
            print(f'\n{hz} Hz, SGDK DMA limits: {capacity} units, {slots} entries')
            print('phase            frames  nominal s   heap B  stack* B   DMA  entries')
            for name, count, heap, stack, dma, entries in rows:
                print(f'{name:16} {count:6} {count/hz:10.3f} {heap:8} {stack:9} {dma:5} {entries:8}')
            peak = max(row[2] for row in rows)
            print(f'Heap minimum free: {HEAP_END - symbols["_bend"] - peak} B; '
                  '10 action ends OK, £190, escape at tick 215', flush=True)
            check(previous is None or saved == previous, 'region-dependent SRAM contents')
            previous = saved
        print('Kiosk and campaign SRAM identical. Menu/record times include scripted waits.')
        print('Frame-end peaks only. Stack* = deepest visible nonzero word since boot (estimate).')
        print('DMA = queued VRAM bytes + CRAM/VSRAM words; excludes immediate transfers.')
    except (OSError, RuntimeError, ValueError) as exc:
        cli.error(str(exc))


if __name__ == '__main__':
    main()
