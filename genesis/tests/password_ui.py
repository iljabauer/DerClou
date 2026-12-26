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
from longplay import V1_SOUTHAMPTON, checkpoint, console

sys.path.insert(0, str(gx.TESTS.parents[1] / 'tools/genesis'))
try:
    from convert_art import read_ilbm
finally:
    sys.path.pop(0)


# V1 output of the original host passwordEncode in chapters.c:passwordLimits, just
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

# Historical output fixtures, now read-only migration inputs. These saves
# already record the free taxi ride. Campaign play uses its own live save.
V1_KIOSK = 'CJAE8BG56EBH2ASFEZAAKT'
V1_SAFE = 'CJAE8BG56F3WATSL49ACAWU6AUS3ALV'
V1_STREETS = 'CJAE8BHDCEBH2ASFEZACDSACS68'

# Host V2 codec: campaignInit and a synthetic variant of crown.SOUTHAMPTON.
# Set Holland to 513 visits, clear the free ride, record two Maloya refusals,
# alternate answers, set dealer 3 and a high-bit RNG. No RAM writes in GX
# or BlastEm. These distinguish a full restore from replaying defaults.
V2_FRESH = 'EACRDQ8P3AAAAAAAACD6APUAAAAAAGD'
V2_LATE = ('FSMCAB5G2CJ4FN7CVGN5UPRAJA4BLCLHLLUW4XC3L3U4L5L6JJCSPSGTFL23BEDCN'
           '659999UEQJTEJAGLCJBZCGEYT4A9JUAFEYAWJB9634ZSLN')
FIXTURES = {'fresh': V2_FRESH, 'late': V2_LATE, 'legacy-safe': V1_SAFE,
            'legacy-streets': V1_STREETS, 'legacy-kiosk': V1_KIOSK}


def fixture(game, title, name):
    source = FIXTURES[name]
    code = gx.enter(game, source, typo=name in ('fresh', 'late'))
    data = gx.campaign(game)
    history = struct.unpack_from('>131H', data)
    clock = struct.unpack_from('>IH', data, 720)
    wallet = struct.unpack_from('>3I', data, 512)
    loot = {9600+i: n for i, n in enumerate(struct.unpack_from('>49I', data, 524)) if n}
    placements = ([172, 85, 81, 115, 42, 71, 164, 161, 75, 86, 91, 156, 60] if name == 'late'
                  else [115, 42, 71, 164, 161, 75, 86, 91, 156, 79, 83, 60])
    check(data[890:947] == bytes(placements).ljust(57, b'\0'), f'{name}: legacy placements')
    if name == 'fresh':
        check(not any(history) and not any(data[873:885]) and
              struct.unpack_from('>I', data, 886)[0] == gx.INITIAL_RNG,
              'fresh campaign history, choices or RNG')
        check(clock == (712878, 543) and wallet == (3, 0, 0) and not loot and
              data[861:866] == bytes([100, 0, 0, 0, 0]), 'fresh campaign clock, money or flags')
    elif name == 'late':
        checkpoint(game, 9, V1_SOUTHAMPTON)
        visits = {1, 57, 58, 61, 62, 64, 65, 66, 67, 68, 69, 70, 71, 76, 77,
                  78, 79, 83, 84, 101, 102, 105, 109, 113}
        expected = [int(i in visits) for i in range(131)]
        expected[53], expected[74] = 513, 2
        check(history == tuple(expected), 'late campaign history')
        check(data[873:885] == bytes([2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 3]) and
              struct.unpack_from('>I', data, 886)[0] == 0x81234567, 'late choices or RNG')
        check(wallet == (4779, 190, 117) and
              loot == {9600: 50, 9602: 440, 9606: 150, 9607: 1000, 9608: 20, 9611: 10},
              'late wallet or loot')
    else:
        safe = source == V1_SAFE
        survey = source == V1_STREETS
        check(clock == (712897, 1122 if survey else 892) and history[55] == 1 and
              data[861:866] == bytes([62, 1, 1, 0, 0]), f'{name}: clock, free ride or milestone')
        check(wallet == ((185, 280, 173) if safe else (129, 190, 117)) and
              loot == ({9610: 100} if safe else {}), f'{name}: wallet or loot')
        check(data[732:736] == (bytes([128, 5, 1, 0]) if survey else bytes(4)),
              f'{name}: Tante Emma survey')
    game.tap('b', wait=45)
    check(game.screen() == title, f'{name}: did not return to title')
    print(f'{game.hz} Hz: {name}, {len(source)} -> {len(code)} characters, V3 OK', flush=True)
    return code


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
        # panelMenu centers the nonempty rows, including a page indicator
        # only for codes that span more than one page.
        page = code[(number-1)*140:number*140]
        offsets = range(0, len(page), 28)
        pages = (len(code) + 139) // 140
        rows = len(offsets) + int(pages > 1)
        top, pitch = {1: (177, 0), 2: (169, 16), 3: (163, 14),
                      4: (160, 12), 5: (158, 10), 6: (157, 9)}[rows]
        for row, offset in enumerate(offsets):
            self.line(52, top + row*pitch, page[offset:offset+28], 6)
        if pages > 1:
            self.text(46, top + len(offsets)*pitch, f'Seite {number} / {pages}', self.paper, 6)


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
    round_trips = []
    with console(core, rom, symbols, hz) as (game, title):
        for name in FIXTURES:
            code = fixture(game, title, name)
            if name in ('fresh', 'late'):
                round_trips.append((name, code, gx.campaign(game)))
    with console(core, rom, symbols, hz) as (game, title):
        for name, code, expected in reversed(round_trips):
            gx.enter(game, code)
            gx.same_campaign(expected, gx.campaign(game), f'GX {name} V3 reentry')
            game.tap('b', wait=45)
            check(game.screen() == title, f'{name}: did not exit after V3 reentry')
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
        code = gx.password_text(game)
        check(code == gx.UPGRADES[CODE], 'V1 inventory did not upgrade to the host V3 password')
        panel.page(game, code, 1)
        for key, pages in [('left', [1]), ('right', [2, 3, 4, 4]), ('left', [3, 2, 1])]:
            for number in pages:
                game.tap(key, wait=35)
                panel.page(game, code, number)
        game.tap('a', wait=55)
        check(game.screen() == hotel, 'A did not close the password pages')
        game.tap('b', wait=55)
        check(game.screen() == title, 'B did not return to title')

    # Only the verified password goes back into the game, through the pad.
    with console(core, rom, symbols, hz) as (game, title):
        check(gx.campaign(game) == before, 'campaign persisted across GX restart')
        type_code(game, Panel(title), code)
        game.tap('start', wait=180)
        gx.same_campaign(saved, gx.campaign(game), 'long password reentry')
        check(game.screen() == hotel, 'long password reentry lost the hotel')
        game.tap('c', wait=140)
        check(gx.password_text(game) == code, 'long password changed on V3 reentry')
    print(f'{hz} Hz: MENU.FNT grid, wrap, scroll, invalid feedback, correction, '
          f'V1 {len(CODE)} to V3 {len(code)} characters, pages 1–4 and reentry OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
