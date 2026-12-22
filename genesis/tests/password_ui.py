#!/usr/bin/env python3
"""Check password entry and all four hotel pages in Genesis Plus GX.

Run python3 -B genesis/tests/password_ui.py --hz 60 and repeat with --hz 50.
Uses the same local core, ROM and matching SGDK symbols as cartridge.py.
"""

import argparse
from pathlib import Path
import struct
import sys

import cartridge as gx
from cartridge import check
from longplay import console

sys.path.insert(0, str(gx.TESTS.parents[1] / 'tools/genesis'))
try:
    from convert_art import read_ilbm
finally:
    sys.path.pop(0)


# V1 output of the host passwordEncode in chapters.c:passwordLimits, just
# before checkpoint(&c) with all 49 loot IDs. Synthetic inventory, real codec.
CODE = (
    'CJAE8BG5699999992UGTMHTLZVRRRSCBZR9998599999DCCJZC7AR999999SR999999JM9'
    '99999NH999999UE999999ZC9999994TZ99999629999998ET9999988K999999PFR99999'
    'XU9999994KV99999665999998LQ999999DH999999SWH99999Z4H999995XF999997YV99'
    '99983LR99999MXR99999XL5999994PR999997C2999998RN999999GYZ99999U5R999993'
    'F3999996Q7999998FRR99999BZ999999SND99999Z8D9999955C9999975T99999863H99'
    '999P6Z99999YYP999995HH999997TWR99998Z4R99999MPM99999XQZ999994VN999997H'
    'Y999998U5Z99999J7999999WHB9999936374FEG86W8NEY6AE5'
)


class Panel(gx.PanelStyle):
    # The seven-line cartridge font shortens these descenders and uses a
    # pound sign for $. Other glyphs retain the first seven MENU.FNT rows.
    fitted = {'$': [6, 9, 8, 28, 8, 8, 31], ',': [0, 0, 0, 0, 4, 4, 8],
              'g': [0, 0, 14, 18, 14, 2, 28], 'j': [4, 0, 4, 4, 4, 20, 8],
              'p': [0, 0, 28, 18, 28, 16, 16], 'q': [0, 0, 14, 18, 14, 2, 2],
              'y': [0, 0, 18, 18, 14, 2, 28]}

    def __init__(self, title):
        super().__init__(title)
        self.font = read_ilbm('MENU.FNT', indexed=True)

    def capture(self, game, label):
        self.label = label
        self.pixels = memoryview(game.screen()).cast('H' if game.pixel_size == 2 else 'I')

    def text(self, x, y, text, color, width=8):
        # Compare actual pixels, including spacing. The entry HUD doubles
        # the leading stroke; the hotel menu uses six-pixel columns.
        for i, ch in enumerate(text.encode('cp437')):
            row, col = divmod(ch - 32, 64)
            for dy in range(7):
                bits = self.font[9*row + dy][5*col:5*col+5]
                if text[i] in self.fitted:
                    bits = [self.fitted[text[i]][dy] & bit for bit in (16, 8, 4, 2, 1)]
                mask = [0, bits[0], *bits, 0] if width == 8 else [*bits, 0]
                start = (y + dy)*320 + x + width*i
                expected = [color if bit else self.ink for bit in mask]
                check(list(self.pixels[start:start+width]) == expected,
                      f'{self.label}: {text[i]!r} differs at ({x+width*i}, {y+dy})')

    def line(self, x, y, code, width):
        for group in range(7):
            part = code[group*4:group*4+4].ljust(4)
            self.text(x + group*5*width, y, part + ' ', self.paper if group % 2 else self.gold, width)

    def entry(self, game, code, cursor, invalid=False):
        n = len(code)
        self.capture(game, f'entry length {n}, cursor {cursor}, invalid={invalid}')
        heading = 'PASSWORT UNGüLTIG!' if invalid else 'PASSWORT EINGEBEN'
        self.text(16, 144, heading.ljust(18), self.gold)
        self.text(208, 144, f'{n:<5}Zeichen', self.paper)
        # The previous complete line stays on screen as a new one starts.
        first = max(0, (n-1)//28 - 1) * 28
        self.line(24, 152, code[first:first+28], 8)
        self.line(24, 160, code[first+28:], 8)
        for i, ch in enumerate(gx.ALPHABET):
            selected = ch == cursor
            self.text(32 + 32*(i % 8), 176 + 8*(i // 8), f'>{ch}<' if selected else f' {ch} ',
                      self.gold if selected else self.paper)

    def page(self, game, code, number):
        self.capture(game, f'hotel page {number}')
        self.text(216, 145, f'{len(code):<5}Zeichen', self.paper, 6)
        # Five code rows plus pagination; the last 50 symbols use two rows.
        top, pitch = (163, 14) if number == 4 else (157, 9)
        page = code[(number-1)*140:number*140]
        offsets = range(0, len(page), 28)
        for row, offset in enumerate(offsets):
            self.line(52, top + row*pitch, page[offset:offset+28], 6)
        self.text(46, top + len(offsets)*pitch, f'Seite {number} / 4', self.paper, 6)


def type_code(game, panel, code):
    game.tap('c', wait=35)
    x = y = 0
    for n, ch in enumerate(code, 1):
        row, col = divmod(gx.ALPHABET.index(ch), 8)
        dx, dy = (col-x) % 8, (row-y) % 4
        game.tap(*(['right']*dx if dx <= 4 else ['left']*(8-dx)),
                 *(['down']*dy if dy <= 2 else ['up']*(4-dy)), 'a', wait=3)
        x, y = col, row
        if n % 28 in (0, 1) or n == len(code):
            panel.entry(game, code[:n], ch)
        if n == 57:
            game.tap('b')
            panel.entry(game, code[:56], ch)
            game.tap('a')


def run(core, rom, symbols, hz):
    with console(core, rom, symbols, hz) as (game, title):
        panel = Panel(title)
        before = gx.campaign(game)
        for key, cursor in [('c', 'A'), ('left', 'H'), ('up', '9'), ('right', '2'), ('down', 'A')]:
            game.tap(key, wait=35)
            panel.entry(game, '', cursor)
        game.tap('a', 'c', wait=45)
        check(game.screen() == title, 'C did not cancel nonempty entry')
        game.tap('c', 'b', wait=45)
        check(game.screen() == title, 'B did not cancel empty entry')

        # Replace just the last checksum symbol. Correct it in place.
        typo = CODE[:-1] + '6'
        type_code(game, panel, typo)
        game.tap('start', wait=120)
        panel.entry(game, typo, '6', invalid=True)
        check(gx.campaign(game) == before, 'invalid input changed campaign')
        game.tap('b')
        panel.entry(game, CODE[:-1], '6')
        game.tap('left', 'a')
        panel.entry(game, CODE, '5')
        game.tap('start', wait=180)
        saved = gx.campaign(game)
        check(struct.unpack_from('>3I', saved, 512) == (0xffffffff, 0x12345678, 0xabcdef)
              and struct.unpack_from('>49I', saved, 524) == tuple(0xffffffff-i for i in range(49)),
              'host wallet or loot did not restore')
        hotel = game.screen()
        # A dense inventory needs longer to encode than the usual hotel code.
        game.tap('c', wait=140)
        code = gx.ram_bytes(game, 'passwordText', len(CODE)+1)
        check(code == CODE.encode() + b'\0', 'hotel did not reproduce host code')
        panel.page(game, CODE, 1)
        for key, pages in [('left', [1]), ('right', [2, 3, 4, 4]), ('left', [3, 2, 1])]:
            for number in pages:
                game.tap(key, wait=35)
                panel.page(game, CODE, number)
        game.tap('a', wait=55)
        check(game.screen() == hotel, 'A did not close the password pages')
        game.tap('b', wait=55)
        check(game.screen() == title, 'B did not return to title')

    # Only the verified password goes back into the game, through the pad.
    with console(core, rom, symbols, hz) as (game, title):
        check(gx.campaign(game) == before, 'campaign persisted across GX restart')
        type_code(game, Panel(title), code[:-1].decode())
        game.tap('start', wait=180)
        check(gx.campaign(game) == saved and game.screen() == hotel, 'long password reentry failed')
    print(f'{hz} Hz: MENU.FNT grid, wrap, scroll, invalid feedback, correction, '
          f'{len(CODE)} characters, pages 1–4 and reentry OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
