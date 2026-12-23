#!/usr/bin/env python3
"""Compile the shared 98-glyph panel font from MENU.FNT."""

import argparse
from pathlib import Path

from convert_art import read_ilbm, write_array


def font_tiles():
    font = read_ilbm('MENU.FNT', indexed=True)
    # MENU.FNT has 5x9 cells, usually four ink columns and a spacer. Spread
    # those columns into overlapping two-pixel stems on a six-pixel body.
    # Reserve the last column and scanline even on consecutive lines of text.
    stems = (0b110000, 0b011000, 0b000110, 0b000011)

    # Hand-fit the shapes that don't survive widening or losing the ninth
    # scanline. One mask per row, MSB left; M/W borrow the left margin.
    fitted = {
        '$': '0e 1b 18 3e 18 18 3f',  # pound sign
        '%': '31 33 06 0c 18 33 23',
        '(': '06 0c 18 18 18 0c 06',
        ')': '18 0c 06 06 06 0c 18',
        ',': '00 00 00 00 0c 0c 18',
        '/': '03 06 06 0c 18 18 30',
        '0': '1e 33 37 33 3b 33 1e',
        '1': '0c 1c 0c 0c 0c 0c 3f',
        '4': '06 0e 1e 36 3f 06 06',
        '7': '3f 03 06 06 0c 0c 0c',
        ';': '00 00 0c 00 0c 0c 18',
        '<': '01 07 1f 3f 1f 07 01',
        '>': '20 38 3e 3f 3e 38 20',
        'I': '1e 0c 0c 0c 0c 0c 1e',
        'J': '1f 06 06 06 06 36 1c',
        'M': '63 77 7f 6b 63 63 63',
        'T': '3f 0c 0c 0c 0c 0c 0c',
        'V': '33 33 33 33 33 1e 0c',
        'W': '63 63 63 6b 6b 6b 36',
        'X': '33 33 1e 0c 1e 33 33',
        'Y': '33 33 33 1e 0c 0c 0c',
        'Z': '3f 03 06 0c 18 30 3f',
        '\\': '30 18 18 0c 06 06 03',
        '_': '00 00 00 00 00 00 3f',
        'a': '00 00 1e 03 1f 33 1f',
        'ä': '33 00 1e 03 1f 33 1f',
        'g': '00 00 1f 33 1f 03 1e',
        'i': '0c 00 1c 0c 0c 0c 1e',
        'j': '06 00 0e 06 06 06 1c',
        'l': '1c 0c 0c 0c 0c 0c 1e',
        'm': '00 00 76 6b 6b 6b 6b',
        'p': '00 00 3e 33 33 3e 30',
        'q': '00 00 1f 33 33 1f 03',
        'r': '00 00 36 3b 30 30 30',
        'v': '00 00 33 33 33 1e 0c',
        'w': '00 00 63 6b 6b 6b 36',
        'x': '00 00 33 1e 0c 1e 33',
        'y': '00 00 33 33 1e 06 1c',
        'z': '00 00 3f 06 0c 18 3f',
        # MENU.FNT leaves the last four printable ASCII cells empty.
        '{': '07 0c 0c 38 0c 0c 07',
        '|': '0c 0c 0c 0c 0c 0c 0c',
        '}': '38 0c 0c 07 0c 0c 38',
        '~': '00 00 19 3f 26 00 00',
    }
    words = []
    # Keep ASCII indices. Add three CP437 glyphs after the printable range.
    for char in bytes(range(32, 127)).decode('ascii') + 'äöü':
        if char in fitted:
            rows = list(bytes.fromhex(fitted[char]))
        else:
            y, x = divmod(char.encode('cp437')[0] - 32, 64)
            rows = []
            for line in font[y * 9:y * 9 + 7]:
                mask = 0
                for dx, stem in enumerate(stems):
                    if line[x * 5 + dx]:
                        mask |= stem
                rows.append(mask)
        # Survey art reuses both panel palettes from index 3 onwards.
        for mask in rows + [0]:
            bits = [2 if mask & (1 << bit) else 1 for bit in range(6, -1, -1)] + [1]
            words.extend((a << 12) | (b << 8) | (c << 4) | d for a, b, c, d in zip(*[iter(bits)] * 4))
    return words


def generate(folder):
    with (folder / 'panel_font.h').open('w') as header:
        write_array(header, 'hud_tiles', font_tiles())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
