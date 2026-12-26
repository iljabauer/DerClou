#!/usr/bin/env python3
"""Compile dialogue and Information pictures and the six-pixel panel font."""

import argparse
import struct
from collections import Counter
from pathlib import Path

from convert_art import BLACK, convert, crop_tiles, read_ilbm, write_array
from convert_dialogue import INK, PALETTE, keycap
from convert_game import records
from convert_streets import records as list_rows


def portraits():
    # Birthday greetings can use any resident's TCMAIN portrait. Additional
    # Say overrides: magician, narrator, sailor, phone, letter, monk, beard.
    ids = {struct.unpack_from('<H', data)[0] for obj, data in records('TCMAIN.DAT')
           if 9801 <= obj <= 9858 or 9501 <= obj <= 9528} | {124, 125, 126, 144, 151, 155, 223}
    ids.update(struct.unpack('<HHIHH', data)[-1] for obj, data in records('TCMAIN.DAT')
               if 9600 <= obj <= 9648)
    ids.update((73, 96, 119))  # Other available cells without Profi object assignments.
    ids.discard(0)  # Tool 9528 has no picture.
    pictures, collections = list_rows('PICT.LST'), list_rows('COLL.LST')
    sheets = {}
    for number in sorted(ids):
        _, collection, x, y, w, h, _, _ = map(int, pictures[number])
        name = collections[collection][1].upper()
        if name not in sheets:
            sheets[name] = read_ilbm(name, indexed=True, with_palette=True)
        sheet, colors = sheets[name]
        if number in (73, 74):  # FACES2 has only one row.
            y = 0
        if (w, h) != (62, 67) or x + w > len(sheet[0]) or y + h > len(sheet) + 1:
            raise ValueError(f'Bad picture {number} in {name}')
        # FACES3 and FACES5 omit the last scanline of the scratch surface.
        if y + h > len(sheet):
            sheet.append(bytes(len(sheet[0])))
        # gfxMCGABlit(GFX_OVERLAY) leaves only source index 0 transparent.
        # Reserve PAL1[3] for opaque black outlines over moving scenery;
        # indices 1 and 2 remain the panel's ink and gold.
        rows = [row[x:x+w] for row in sheet[y:y+h]]
        rgb = [[colors[i] if i else BLACK for i in row] for row in rows]
        art = convert('face', crop_tiles(rgb, 0, 0, w, h), reserved=((1, 1, 1), (7, 5, 2), BLACK))
        for py, row in enumerate(rows, 2):  # crop_tiles centers 62x67 in 64x72
            for px, index in enumerate(row, 1):
                if index and colors[index] == BLACK:
                    tile = py // 8 * 8 + px // 8
                    word = tile * 16 + py % 8 * 2 + px % 8 // 4
                    art['face_tiles'][word] |= 3 << (12 - px % 4 * 4)
        yield number, art['face_palette'], art['face_tiles']


def font(out):
    # Store only a five-bit index per scanline. A tiny table expands that to
    # a 4bpp mask, independent of the foreground and background colors.
    sheet = read_ilbm('MENU.FNT', indexed=True)
    # Fit descenders to seven scanlines, keeping the eighth as a line gap.
    fitted = {'$': [6, 9, 8, 28, 8, 8, 31], ',': [0, 0, 0, 0, 4, 4, 8],
              'g': [0, 0, 14, 18, 14, 2, 28], 'j': [4, 0, 4, 4, 4, 20, 8],
              'p': [0, 0, 28, 18, 28, 16, 16], 'q': [0, 0, 14, 18, 14, 2, 2],
              'y': [0, 0, 18, 18, 14, 2, 28]}
    out.write('static const unsigned int speech_masks[] = {\n')
    for mask in range(32):
        bits = sum(15 << (28 - i*4) for i in range(5) if mask & (16 >> i))
        out.write(f'    0x{bits:08x},\n')
    out.write('};\nstatic const unsigned char speech_font[][7] = {\n')
    for char in bytes(range(32, 127)).decode('ascii') + 'äöü':
        y, x = divmod(char.encode('cp437')[0] - 32, 64)
        rows = fitted.get(char) or [sum(16 >> i for i in range(5) if row[x*5+i])
                                    for row in sheet[y*9:y*9+7]]
        out.write('    {' + ', '.join(map(str, rows)) + '},\n')
    out.write('};\n')
    # Tile-aligned brushes in scanline order. A slash separates A and START.
    def brush(name, keys, caps, height):
        rows = [bytearray() for _ in range(height)]
        for key in keys.split():
            if key == '/':
                for y, row in enumerate(rows):
                    row.extend([INK] * 7)
                    dy = y if height == 7 else y - 2
                    if 0 <= dy <= 6:
                        row[-2-dy*2//3] = 2
            else:
                for row, cap in zip(rows, caps(key)):
                    row.extend(cap)
                    row.append(INK)
        out.write(f'static const unsigned long skin_{name}[] = {{\n')
        for row in rows:
            row.extend([INK] * (-len(row) % 8))
            data = ''.join(f'{v:x}' for v in row)
            out.write('    ' + ', '.join('0x' + data[i:i+8] for i in range(0, len(row), 8)) + ',\n')
        out.write('};\n')

    for name, keys in [('arrows', '↑ ↓'), ('confirm', 'A / START'), ('back', 'B'),
                       ('horizontal', '← →'), ('accept', 'A'), ('action', 'C'), ('start', 'START')]:
        brush(name, keys, lambda key: keycap(sheet, key), 10)

    # Give the MENU strokes a slightly heavier leading edge in an 8px cell.
    out.write('static const unsigned int hud_masks[] = {\n')
    for mask in range(32):
        bits = [1] + [2 if mask & i else 1 for i in (16, 16, 8, 4, 2, 1)] + [1]
        out.write('    0x' + ''.join(map(str, bits)) + ',\n')
    out.write('};\n')

    # Resident 8px-high keycaps. Fit Start in five tiles and each letter in
    # two. Even the dark pixels must be opaque over the moving floor.
    # Keep one scanline between adjacent buttons, with a solid cap above
    # and below each letter so A and B don't open into the background.
    letters = {'A': (14, 17, 31, 17, 17), 'B': (30, 17, 30, 17, 30),
               'C': (15, 16, 16, 16, 15), 'S': (15, 16, 14, 1, 30),
               'T': (31, 4, 4, 4, 4), 'R': (30, 17, 30, 18, 17)}
    buttons = []
    compact = {}
    for key in ('A', 'B', 'C', 'START'):
        width = 6 * len(key) + 5
        rows = [bytearray([2] * width) for _ in range(8)]
        rows[0][:] = bytes([1, 1] + [15] * (width-4) + [1, 1])
        rows[6][:] = bytes([1, 1] + [2] * (width-4) + [1, 1])
        rows[7][:] = bytes([1] * width)
        for i, char in enumerate(key):
            for y, mask in enumerate(letters[char]):
                for x in range(5):
                    if mask & (16 >> x):
                        rows[y+1][3+6*i+x] = INK
        # Eight-line narrative pages have one tile row for the controls.
        # Map the HUD's gold/highlight to the dialogue palette.
        compact[key] = [bytes(row).translate(bytes.maketrans(b'\x02\x0f', b'\x03\x02')) for row in rows[:7]]
        for x in range(0, len(rows[0]), 8):
            for row in rows:
                tile = row[x:x+8].ljust(8, b'\x01')
                for a, b, c, d in zip(*[iter(tile)] * 4):
                    buttons.append(a << 12 | b << 8 | c << 4 | d)
    write_array(out, 'hud_buttons', buttons)
    brush('short_confirm', 'A / START', compact.get, 7)
    brush('short_back', 'B', compact.get, 7)


def generate(path):
    faces = list(portraits())
    counts = Counter(word for _, _, tiles in faces for word in tiles)
    common = {word: i for i, (word, _) in enumerate(counts.most_common(256))}
    with (path / 'portrait_data.h').open('w', encoding='ascii') as out:
        out.write('// Generated by convert_portraits.py\n')
        write_array(out, 'skin_palette', PALETTE)
        font(out)
        write_array(out, 'face_words', list(common))
        for number, palette, tiles in faces:
            write_array(out, f'palette_{number}', palette)
            # One flag byte per eight words, followed by indices or literal pairs.
            data = bytearray()
            for i in range(0, len(tiles), 8):
                group = tiles[i:i+8]
                data.append(sum(128 >> j for j, v in enumerate(group) if v in common))
                for v in group:
                    if v in common:
                        data.append(common[v])
                    else:
                        data.extend(struct.pack('>H', v))
            out.write(f'static const unsigned char face_{number}[] = {{\n')
            for i in range(0, len(data), 24):
                out.write('    ' + ','.join(map(str, data[i:i+24])) + ',\n')
            out.write('};\n')
        out.write('static const Portrait portraits[] = {\n')
        for number, _, _ in faces:
            out.write(f'    [{number}] = {{palette_{number}, face_{number}}},\n')
        out.write('};\n')
    print(f'Dialogue and Information: {len(faces)} pictures')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    generate(parser.parse_args().path)
