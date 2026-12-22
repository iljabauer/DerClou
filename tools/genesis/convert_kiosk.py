#!/usr/bin/env python3
"""Compile the kiosk's three reachable landscapes, pixel masks and sprites."""

import argparse
import struct
from pathlib import Path

from convert_art import BLACK, DATA, convert, read_ilbm, write_array


def records(name):
    data = (DATA / 'DATA' / name).read_bytes()
    pos = 0
    while pos < len(data):
        number, kind, size = struct.unpack_from('<III', data, pos)
        pos += 12
        yield number, data[pos:pos + size]
        pos += size


def landscape():
    # COLL.LST 139, 143 and 146; the SDL renderer uses the 32px palette.
    floor = read_ilbm('BODEN1', indexed=True)
    objects, colors = read_ilbm('OBJECTE1', indexed=True, with_palette=True)
    sheets = {32: objects, 16: read_ilbm('OBJECTE3', indexed=True)}
    colors[0] = BLACK
    cells = (DATA / 'DATA/TOBAETA0.LFD').read_bytes()
    # The only populated cells are columns 1..4 and rows 1..5.
    if [i for i, c in enumerate(cells) if not c & 32] != [
            y * 20 + x for y in range(1, 6) for x in range(1, 5)]:
        raise ValueError('Unexpected kiosk floor layout')
    pixels = [bytearray(floor[y % 32][(cells[20 * (y // 32) + x // 32] & 15) * 32 + x % 32]
                        for x in range(32, 160)) for y in range(32, 192)]
    items = dict(records('TCMAIN.DAT'))
    bounds = {}
    layers = []
    for number, data in records('TOBAETA0.DAT'):
        x, y, state, kind = struct.unpack('<2xHH7xII', data)
        _, offset, *rects, size, _ = struct.unpack('<10HBB', items[kind])
        rx, ry, w, h = rects[4:] if state & 1 else rects[:4]
        bounds[number] = (x + rx, y + ry, x + rx + w, y + ry + h)
        # lsBuildScrollWindow: walls, furniture, add-ons, then the door.
        priority = {9208: 0, 9204: 1, 9223: 1, 9262: 2, 9201: 3}[kind]
        layers.append((priority, y, -x, size, offset + (state & 3)))

    def paint(image, layer, extra=0):
        _, y, neg_x, size, index = layer
        x = -neg_x
        sy, sx = divmod(index + extra, (320 if size == 32 else 288) // size)
        for dy in range(size):
            for dx in range(size):
                c = sheets[size][sy * size + dy][sx * size + dx]
                if c:
                    image[y + dy - 32][x + dx - 32] = c

    layers.sort()
    for layer in layers[:-1]:
        paint(pixels, layer)
    closed = [row[:] for row in pixels]
    paint(closed, layers[-1])
    opened = [row[:] for row in pixels]
    paint(opened, layers[-2], 2)  # lsFastRefresh overlays the open register.
    return [closed, pixels, opened], colors, bounds


def tiles(image, colors):
    # 2x nearest-neighbour zoom: a 4x4 source block becomes one VDP tile.
    return [[colors[image[y + dy // 2][x + dx // 2]] for dy in range(8) for dx in range(8)]
            for y in range(0, len(image), 4) for x in range(0, len(image[0]), 4)]


def sprites():
    sheet, colors = read_ilbm('ALLMAXI', indexed=True, with_palette=True)
    # Reserve transparency exclusively for index zero, including black outlines.
    colors = [BLACK] + [tuple(min(7, v * 2) for v in c) if c != BLACK else (1, 1, 1)
                        for c in colors[1:]]
    frames = []
    # Person_1 (redmax): up, down, right, left; frame 4 is standing.
    car = 12 * 22 + 1  # LS_ESCAPE_CAR_X/Y_OFFSET = (14, 168)
    for n in [8 * d + f for d in range(4) for f in (4, 1, 6)] + [car]:
        y, x = divmod(n, 22)
        image = [bytearray(16) for _ in range(16)]
        for dy in range(14):
            image[1 + dy][1:15] = sheet[y * 14 + dy][x * 14:x * 14 + 14]
        frame = tiles(image, colors)
        # A thin rim keeps Matt visible on the dark pavement and wood floor.
        if n != car:
            for py in range(1, 31):
                for px in range(1, 31):
                    if image[py // 2][px // 2]:
                        continue
                    if any(image[ny // 2][nx // 2] for nx, ny in
                           ((px - 1, py), (px + 1, py), (px, py - 1), (px, py + 1))):
                        frame[py // 8 * 4 + px // 8][py % 8 * 8 + px % 8] = (6, 6, 5)
        frames.extend(frame[y * 4 + x] for x in range(4) for y in range(4))
    return convert('actor', frames)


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
    images, colors, bounds = landscape()
    art = convert('floor', [t for image in images for t in tiles(image, colors)])
    art['floor_map'] = []
    unique = {}
    for i in range(0, len(art['floor_tiles']), 16):
        tile = tuple(art['floor_tiles'][i:i + 16])
        art['floor_map'].append(unique.setdefault(tile, len(unique)))
    art['floor_tiles'] = [word for tile in unique for word in tile]
    rows = {}
    art['floor_rows'] = []
    for i in range(0, len(art['floor_map']), 32):
        row = tuple(art['floor_map'][i:i + 32])
        art['floor_rows'].append(rows.setdefault(row, len(rows)))
    art['floor_map'] = [attr for row in rows for attr in row]
    art.update(sprites())
    with (folder / 'panel_font.h').open('w') as header:
        write_array(header, 'hud_tiles', font_tiles())
    with (folder / 'kiosk_art.h').open('w') as header:
        for name, words in art.items():
            write_array(header, name, words)

    buildings = dict(records('TCBUILD.DAT'))
    area = buildings[508001]
    start_x = struct.unpack_from('<H', area, 25)[0] + 9
    start_y = struct.unpack_from('<H', area, 37)[0] - 18
    car_x, car_y = struct.unpack_from('<HH', buildings[509000], 21)
    rel = (DATA / 'DATA/TOBAETA0.REL').read_text().split('RTAB\n20007\n')[1].split('RTAB')[0]
    loot = {(n, item): value for n, item, value in zip(*[iter(map(int, rel.split()))] * 3)}
    with (folder / 'kiosk_data.h').open('w') as header:
        header.write(f'enum {{ START_X = {start_x}, START_Y = {start_y}, CAR_X = {car_x}, CAR_Y = {car_y}, '
                     f'CASH = {loot[20039, 9602]} }};\n')
    with (folder / 'kiosk_masks.h').open('w') as header:
        for name, number in [('door', 20032), ('till', 20039)]:
            write_array(header, name, bounds[number])
        write_array(header, 'solid', [sum((c in (0, 1)) << i for i, c in enumerate(row[x:x+16]))
                                      for image in images for row in image for x in range(0, 128, 16)])
    print(f'Kiosk: {len(unique)} landscape patterns, 208 sprite patterns, 98 glyphs')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
