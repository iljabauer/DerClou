#!/usr/bin/env python3
"""Convert London backgrounds, animated insets and story illustrations to VDP tiles."""

import argparse
import struct
from collections import Counter
from pathlib import Path

from convert_art import BLACK, DATA, convert, crop_tiles, fit_palettes, read_ilbm, write_array
from convert_intro import chunks, unpack_tile


# LOCATION.LST numbers with full-resolution travel or story art. All other
# ANIMD exteriors are static survey previews at half resolution on each axis.
FULL = (*range(9), 10, 12, 14, 25, 47, *range(48, 55), *range(58, 64), 66, 75)
# story.c gfxShow: inset picture -> underlying picture. Only FAMILY uses
# GFX_OVERLAY (transparent index 0); the others copy the entire rectangle.
INSETS = {152: 163, 157: 141, 165: 158, 169: 161}
ROM_LIMIT = 560 * 1024
TILES = 40 * 18


def records(name):
    # Like gfxGetPicture/gfxGetCollection, count non-comment records from 1;
    # the original first column contains duplicate and skipped IDs.
    lines = (DATA / 'TEXTS' / name).read_text('cp437').splitlines()
    return [None] + [line.split(',') for line in lines if line[:1].isdigit()]


def scenes():
    names = (DATA / 'TEXTS/LOCATION.LST').read_text('cp437').splitlines()
    raw = (DATA / 'TEXTS/ANIMD.TXT').read_bytes()
    descriptions = {}
    for line in bytes(c ^ 0x75 for c in raw).decode('cp437').splitlines():
        if line.startswith('#'):
            key = line[1:]
        elif line[:1].isdigit():
            descriptions[key] = tuple(map(int, line.split(',')[2:]))
    pictures = {}
    for nr, name in enumerate(names):
        key = name.replace(',', '_')
        if key not in descriptions:
            continue
        pic, *anim = descriptions[key]
        if anim or pic not in pictures:
            pictures[pic] = anim if nr in FULL else None
    pictures[168] = []  # tcDoneMafia, full screen
    for pic in INSETS:
        pictures[pic] = None if pic == 169 else []  # retain the prison preview
    return pictures


def animation_sheet(name):
    if name != 'SKY19.ANI':
        return read_ilbm(name, indexed=True)
    # The kiosk is uncompressed ILBM, one row shorter than COLL.LST says.
    parts = dict(chunks((DATA / 'PICTURES' / name).read_bytes()[12:]))
    if struct.unpack_from('>HH4xBBB', parts[b'BMHD']) != (48, 18, 8, 2, 0):
        raise ValueError('Unexpected SKY19.ANI format')
    body = parts[b'BODY']
    return [b''.join(unpack_tile(body[p+x:p+48:6]) for x in range(6))
            for p in range(0, len(body), 48)]


def frames(background, colors, sheet, count, width, height, gap, x, y):
    # Composite first, then crop on 8-pixel boundaries. This preserves static
    # pixels around unaligned frames and lets them share patterns with BG_B.
    left, top = x // 8, y // 8
    cols, rows = (x + width + 7) // 8 - left, (y + height + 7) // 8 - top
    across = (len(sheet[0]) + gap) // (width + gap)
    if count < 2 or not across or x + width > 320 or y + height > 140:
        raise ValueError('Invalid London animation dimensions')
    images = []
    for i in range(count):
        sy, sx = (i // across) * height, (i % across) * (width + gap)
        for dy, row in enumerate(sheet[sy:sy + height]):
            background[y + dy][x:x + width] = [colors[c] for c in row[sx:sx + width]]
        if not i:
            base = crop_tiles(background, 0, 0, 320, 144)
        images.append(crop_tiles(background, left * 8, top * 8, cols * 8, rows * 8))
    return base, images, (left, top, cols, rows)


def pack_map(tilemap):
    # 0/1: next tile PAL0/2. 2: explicit reference. 3: repeat last cell.
    next_tile = 0
    last = None
    for i in range(0, TILES, 8):
        flags = 0
        reused = []
        for entry in tilemap[i:i + 8]:
            flags <<= 2
            if (entry & 0x7ff) == next_tile:
                flags |= entry >> 14
                next_tile += 1
            elif entry == last:
                flags |= 3
            else:
                flags |= 2
                reused.append(entry)
            last = entry
        yield flags
        yield from reused


def pack_rows(patterns):
    # Common 8-pixel rows use one byte. Keep all other rows in a separate
    # word-aligned literal stream; no unaligned ROM accesses on the 68000.
    rows = list(zip(patterns[::2], patterns[1::2]))
    common = [row for row, _ in Counter(rows).most_common(256)]
    lookup = {row: i for i, row in enumerate(common)}
    words = [word for row in common for word in row]
    words.extend([0] * (512 - len(words)))
    codes = bytearray()
    for start in range(0, len(rows), 8):
        mask = len(codes)
        codes.append(0)
        for i, row in enumerate(rows[start:start + 8]):
            if row in lookup:
                codes[mask] |= 128 >> i
                codes.append(lookup[row])
            else:
                words.extend(row)
    return words, codes


def single_bank(tiles):
    # The warm/cool split in convert_art has an empty bank for KLOSTER and
    # SABIEN. Deduplicate after fitting a single bank for these and previews.
    palettes, lookups, _ = fit_palettes(tiles, 1)
    palette = [(b << 9) | (g << 5) | (r << 1) for r, g, b in palettes[0]]
    unique = {}
    tilemap = []
    for tile in tiles:
        indices = [lookups[0][c] for c in tile]
        pattern = tuple((a << 12) | (b << 8) | (c << 4) | d
                        for a, b, c, d in zip(*[iter(indices)] * 4))
        tilemap.append(unique.setdefault(pattern, len(unique)))
    return palette, [word for pattern in unique for word in pattern], tilemap


def preview(background):
    # Box-filter 2x2 source pixels. The loader doubles each nibble and row,
    # so the preview fills exactly the same 40x18 cells as a full backdrop.
    tiles = []
    for tile in crop_tiles(background, 0, 0, 320, 140):
        small = []
        for y in range(0, 64, 16):
            for i in range(y, y + 8, 2):
                block = zip(tile[i], tile[i + 1], tile[i + 8], tile[i + 9])
                small.append(tuple((sum(c) + 2) // 4 for c in block))
        tiles.append(small)
    palette, patterns, tilemap = single_bank(tiles)
    data = palette + patterns + list(pack_map(tilemap))
    return data, b'', (len(patterns) // 4, 0, 0, 0, 0, 0, 0)


def encode(pic, anim, pics, collections):
    name = collections[int(pics[INSETS.get(pic, pic)][1])][1].upper()
    image, colors = read_ilbm(name, with_palette=True)
    # WERKZEUG and REZEPTIO lack the rightmost pixel, HOTEL the last row.
    background = [[BLACK] * 320 for _ in range(144)]
    for dest, row in zip(background[:140], image):
        dest[:len(row)] = row
    if pic in INSETS:
        coll, sx, sy, width, height, x, y = map(int, pics[pic][1:])
        inset = read_ilbm(collections[coll][1].upper(), indexed=True)
        if x + width > 320 or y + height > 140 or sx + width > len(inset[0]) or sy + height > len(inset):
            raise ValueError(f'Invalid story inset {pic}')
        # gfxShow without GFX_BLEND_UP keeps the backdrop's palette.
        for dy, row in enumerate(inset[sy:sy + height], y):
            for dx, index in enumerate(row[sx:sx + width], x):
                if pic != 152 or index:
                    background[dy][dx] = colors[index]
    if anim is None:
        return preview(background)
    if anim:
        sheet = animation_sheet(collections[anim[0]][1].upper())
        base, insets, rect = frames(background, colors, sheet, *anim[1:])
    else:
        base = crop_tiles(background, 0, 0, 320, 144)
        insets, rect = [], (0, 0, 0, 0)
    # The complete pub cycle exceeds pattern VRAM. Keep both extremes and
    # the middle pose; playback traverses the frames in both directions.
    if name == 'PUB':
        insets = insets[::2]
    tiles = base + [tile for inset in insets for tile in inset]
    if name in ('KLOSTER', 'SABIEN'):
        palette, patterns, tilemap = single_bank(tiles)
        palette += [0] * 16
    else:
        result = convert('street', tiles, banks=2)
        patterns = result['street_tiles']
        palette = result['street_palette']
        # convert_art uses PAL0/1; move bank 1 to PAL2 for the adventure HUD.
        tilemap = [entry + (entry & 0x2000) for entry in result['street_map']]
    count = len(patterns) // 16
    if count > TILES:
        raise ValueError(f'{name}: {count} tiles exceed VRAM limit of {TILES}')
    words, codes = pack_rows(patterns)
    data = palette + words + list(pack_map(tilemap)) + tilemap[TILES:]
    return data, codes, (count, anim[0] if anim else 0, len(insets), *rect)


def generate(folder):
    pics, collections = records('PICT.LST'), records('COLL.LST')
    entries = []
    size = 512  # horizontal doubling table
    for pic, anim in scenes().items():
        data, codes, info = encode(pic, anim, pics, collections)
        entries.append((pic, data, codes, info))
        size += len(data) * 2 + len(codes) + (len(codes) & 1) + 18
    if size > ROM_LIMIT - 2048:  # reserve room for the C loader
        raise ValueError(f'Street art exceeds ROM budget: {size} bytes')
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / 'street_data.h').open('w', encoding='ascii') as out:
        out.write('// Generated by convert_streets.py. Palette, tiles, map, inset maps.\n')
        write_array(out, 'widePixels', [((b >> 4) * 0x1100) | ((b & 15) * 0x11) for b in range(256)])
        for pic, data, codes, info in entries:
            write_array(out, f'street_{pic}', data)
            if codes:
                out.write(f'static const unsigned char codes_{pic}[] = {{\n')
                for i in range(0, len(codes), 24):
                    out.write('    ' + ', '.join(map(str, codes[i:i + 24])) + ',\n')
                out.write('};\n')
        out.write('static const Street streets[] = {\n')
        for pic, _, codes, (count, *params) in entries:
            values = ', '.join(map(str, [count, pic, *params]))
            stream = f'codes_{pic}' if codes else '0'
            out.write(f'    {{street_{pic}, {stream}, {values}}},\n')
        out.write('};\n')
    print(f'Streets: {len(entries)} pictures, {sum(bool(v[2]) for *_, v in entries)} '
          f'animations, {max(v[0] for *_, v in entries)} tiles max, {size} bytes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
