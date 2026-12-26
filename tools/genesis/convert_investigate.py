#!/usr/bin/env python3
"""Build a shared, transparent Genesis atlas for the interactive floor survey."""

import argparse
import re
import struct
import textwrap
from collections import Counter
from pathlib import Path

from convert_art import DATA, distance, make_palette, read_ilbm, write_array
from convert_buildings import object_data, records, relations, sprite
from convert_market import label, sections
from convert_streets import records as catalog


def survey_data():
    frames, order = set(), []
    header = (DATA.parent / 'src/data/tcdata.h').read_text('utf-8')
    names = {int(n): s.upper() for s, n in re.findall(r'#define LSArea_(\w+) (\d+)L', header)}
    items = records('TCMAIN.DAT', 9905)
    areas = records('TCBUILD.DAT', 509992)
    layout = relations('TCBUILD.REL')
    starts = {a: b for a, b, _ in layout[500001]}
    # Match BuildingFloor.firstObject: building number, starting floor, then area ID.
    floors = sorted((a, b != starts[a], b) for a, b, _ in layout[500002])
    for _, _, area in floors:
        small, medium, large, floor, base = struct.unpack_from('<3H6xH6xI', areas[area])
        sheets = {16: small, 32: medium, 48: large}
        name = names[area]
        raw = records(name + '.DAT', 9913)
        # AskAll appends objects in relation order. Save their draw indices
        # (convert_buildings) and original ACCESS bits: DoneInsideHouse loads
        # the database without applying the planner's lsPatchObjects.
        local = [object_data(n, raw[n], items) for a, n, _ in relations(name + '.REL')[base + 3] if a == area]
        draw = sorted(local, key=lambda o: (o[5][4], o[2], -o[1]))
        indices = {o[0]: i for i, o in enumerate(draw)}
        for n, _, _, state, _, item in local:
            order.append(indices[n] | (0x8000 if raw[n][13] & 16 else 0))
            kind, size, frame = item[:3]
            if kind != 9261:  # lsShowOneObject omits Item_Sockel
                frames.add((sheets[size], frame + (state & 3), size))
        for cell in (DATA / 'DATA' / (name + '.LFD')).read_bytes():
            if not cell & 32:
                frames.add((floor, cell & 15, 32))
    return sorted(frames), order


def atlas():
    catalog = (DATA / 'TEXTS/COLL.LST').read_text('ascii')
    names = {int(n): s.upper() for n, s in re.findall(r'^(\d+),([^,]+),', catalog, re.M)}
    frames = {}
    tables = {}
    counts = Counter()
    used, order = survey_data()
    for sheet, index, size in used:
        name = names[sheet]
        image = sprite(name, size, index)
        if name.startswith('BODEN'):
            # Use two blue ink ramps (normal and active patrol room), reserving
            # slots 1-2 in PAL3 for the panel font. Keep the actual floor texture.
            colors = read_ilbm(name, indexed=True, with_palette=True)[1]
            ramp = [3 + min(12, (r * 3 + g * 5 + b * 2) // 4) for r, g, b in colors]
            image = [bytes(ramp[c] for c in row) for row in image]
        else:
            for row in image:
                counts.update(row)
        frames[sheet, index] = image

    # Original object collections share the main 32px palette. Keep opaque
    # shadows distinct from index zero, even if they quantize to black.
    colors = read_ilbm('OBJECTE1', indexed=True, with_palette=True)[1]
    hist = Counter()
    for c, count in sorted(counts.items()):
        if c:
            hist[colors[c]] += count
    distances = {a: {b: distance(a, b) for b in hist} for a in hist}
    palette = make_palette(hist, distances)
    lookup = {i: min(range(1, 16), key=lambda k: distance(c, palette[k])) for i, c in enumerate(colors)}
    lookup[0] = 0
    words = []
    slots = {}
    offsets = {}
    tiles = []
    for (sheet, index), image in frames.items():
        if not names[sheet].startswith('BODEN'):
            image = [bytes(lookup[c] for c in row) for row in image]
        table = tables.setdefault(sheet, {})
        key = tuple(image)
        if key in offsets:
            table[index] = offsets[key]
            continue
        table[index] = offsets[key] = len(tiles)
        for y in range(0, len(image), 8):
            for x in range(0, len(image), 8):
                tile = tuple(row[x:x + 8] for row in image[y:y + 8])
                if not any(map(any, tile)):
                    tiles.append(0xffff)
                    continue
                if tile not in slots:
                    slot = len(words) // 16
                    for v in (0, 1):
                        for h in (0, 1):
                            flip = tuple(r[::-1] if h else r for r in (tile[::-1] if v else tile))
                            slots.setdefault(flip, slot | h << 11 | v << 12)
                    for row in tile:
                        for a, b, c, d in zip(*[iter(row)] * 4):
                            words.append(a << 12 | b << 8 | c << 4 | d)
                tiles.append(slots[tile])
    bases = [0] * (max(tables) + 1)
    offsets = []
    for sheet, table in sorted(tables.items()):
        bases[sheet] = len(offsets)
        offsets.extend(table.get(i, 0xffff) for i in range(max(table) + 1))
    return dict(surveyTiles=words, surveyMap=tiles, surveyBases=bases, surveyOffsets=offsets, surveyOrder=order,
                surveyPalette=[b << 9 | g << 5 | r << 1 for r, g, b in palette])


def beams(danger):
    """Column-major SAT pieces, with the final row/column left transparent."""
    words = []
    for side in (7, 23, 39):
        def pixel(x, y):
            if x >= side or y >= side:
                return 0
            edge = min(x, y, side - 1 - x, side - 1 - y)
            if not edge:
                if danger:
                    return 7  # continuous red perimeter
                return 4 if (x + y) % 4 < 3 else 0
            if danger and edge == 1:
                return 6
            return (6 if danger else 4) if (x + 2*y) % (4 if danger else 8) == 0 else 0

        # A 39px square needs four sprites: 3x3, 2x3, 3x2, 2x2.
        for top in range(0, side, 24):
            for left in range(0, side, 24):
                for col in range(left, min(left + 24, side), 8):
                    for row in range(top, min(top + 24, side), 8):
                        for y in range(row, row + 8):
                            for x in (col, col + 4):
                                words.append(sum(pixel(x+i, y) << (12-4*i) for i in range(4)))
    return words


def karate(arrays):
    """tcKarateOpa: the 80x64 ACTION crop in the live NCH4 palette."""
    sheet, sx, sy, w, h, x, y = map(int, catalog('PICT.LST')[217][1:])
    if (sx, sy, w, h, x, y) != (0, 0, 80, 64, 20, 61):
        raise ValueError('Unexpected picture 217 rectangle')
    collections = catalog('COLL.LST')
    image = read_ilbm(collections[sheet][1].upper(), indexed=True)
    colors = read_ilbm(collections[137][1].upper(), indexed=True, with_palette=True)[1]
    area = records('TCBUILD.DAT', 509992)[508011]
    small, medium, large, floor = struct.unpack_from('<3H6xH', area)
    # GFX_ONE_STEP copies even index zero from the landscape palette.
    colors[0] = read_ilbm(collections[medium][1].upper(), indexed=True, with_palette=True)[1][0]
    palette, words = {}, []
    # Six sprites, two rows of 4+4+2 tiles wide. Within each sprite
    # the VDP traverses columns first. PAL3[1:3] still serve the HUD.
    for top in (0, 32):
        for left in range(0, w, 8):
            for row in image[top:top + 32]:
                for start in (left, left + 4):
                    word = 0
                    for i in row[start:start + 4]:
                        if i and not 128 <= i < 192:
                            raise ValueError('Unexpected ACTION palette index')
                        word = word << 4 | palette.setdefault(colors[i], 3 + len(palette))
                    words.append(word)
    if len(words) != 80 * 16 or len(palette) > 13:
        raise ValueError('Picture 217 exceeds sprite or palette budget')
    # Borrow the atlas tail after the camera stops. No frame on this floor
    # may point into the borrowed region, even after a door changes state.
    first = len(arrays['surveyTiles']) // 16 - 80
    for coll, index, size in survey_data()[0]:
        if coll not in (small, medium, large, floor):
            continue
        offset = arrays['surveyOffsets'][arrays['surveyBases'][coll] + index]
        tiles = arrays['surveyMap'][offset:offset + (size // 8) ** 2]
        if any(t != 0xffff and (t & 2047) >= first for t in tiles):
            raise ValueError('Picture 217 overlaps Seniorenheim tiles')
    arrays['karatePalette'] = [b << 9 | g << 5 | r << 1 for r, g, b in palette]
    arrays['karateTiles'] = words


def generate(folder):
    arrays = atlas()
    arrays.update(dangerTiles=beams(True), lightTiles=beams(False))
    karate(arrays)
    names = sections('TCMAINOD.TXT')
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / 'karate_text.h').open('w', encoding='ascii', newline='\n') as out:
        lines = [line for row in sections('PLAND.TXT')['PLAYER_ACTION_1'] for line in textwrap.wrap(row, 38)]
        if not 1 <= len(lines) <= 5:
            raise ValueError('PLAYER_ACTION_1 does not fit the flight panel')
        out.write('// Generated by convert_investigate.py\n')
        out.write('static const char *const karateText[] = {' + ', '.join(map(label, lines)) + '};\n')
    with (folder / 'investigate_data.h').open('w', encoding='ascii', newline='\n') as out:
        out.write('// Generated by convert_investigate.py\n')
        for name, words in arrays.items():
            write_array(out, name, words)
        lines = sections('BUSINESD.TXT')['CANT_LOOK']
        out.write('static const char *const cantLook[] = {' + ', '.join(map(label, lines)) + '};\n')
        for name, ids in [('surveyBuildings', sorted(records('TCBUILD.DAT', 509990))),
                          ('surveyItems', [*range(290, 296), *range(9201, 9309)]),
                          ('surveyLoot', range(9600, 9649))]:
            out.write(f'static const char *const {name}[] = {{\n')
            for n in ids:
                out.write('    ' + label(names.get(str(n), ['?'])[0]) + ',\n')
            out.write('};\n')
    print(f'Investigation: {len(arrays["surveyTiles"]) // 16} patterns, '
          f'{sum(map(len, arrays.values())) * 2} bytes before labels')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
