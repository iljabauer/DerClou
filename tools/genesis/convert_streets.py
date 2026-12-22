#!/usr/bin/env python3
"""Convert London backgrounds and their animated insets to resident VDP tiles."""

import argparse
import struct
from pathlib import Path

from convert_art import BLACK, DATA, convert, crop_tiles, read_ilbm, write_array
from convert_intro import chunks, unpack_tile


# LOCATION.LST numbers. The two police scenes share a picture, but only one
# plays the animation. Interiors with no picture in ANIMD use the game fallback.
LOCATIONS = (*range(9), 10, 12, 14, *range(48, 55), 58, 59, 66, 75)
ROM_LIMIT = 440 * 1024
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
    for nr in LOCATIONS:
        pic, *anim = descriptions[names[nr].replace(',', '_')]
        if anim or pic not in pictures:
            pictures[pic] = anim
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
    # New tiles are consecutive in display order. Encode eight entries with
    # one flag word (reuse, PAL2 per tile), followed by reused tile references.
    next_tile = 0
    for i in range(0, TILES, 8):
        flags = 0
        reused = []
        for entry in tilemap[i:i + 8]:
            flags <<= 2
            if (entry & 0x7ff) == next_tile:
                flags |= entry >> 14
                next_tile += 1
            else:
                flags |= 2
                reused.append(entry)
        yield flags
        yield from reused


def encode(name, anim, collections):
    image, colors = read_ilbm(name, with_palette=True)
    # WERKZEUG and REZEPTIO lack the rightmost pixel, HOTEL the last row.
    background = [[BLACK] * 320 for _ in range(144)]
    for dest, row in zip(background[:140], image):
        dest[:len(row)] = row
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
    result = convert('street', tiles, banks=2)
    patterns = result['street_tiles']
    count = len(patterns) // 16
    if count > TILES:
        raise ValueError(f'{name}: {count} tiles exceed VRAM limit of {TILES}')
    # convert_art uses PAL0/1; move bank 1 to PAL2 for the adventure HUD.
    tilemap = [entry + (entry & 0x2000) for entry in result['street_map']]
    data = result['street_palette'] + patterns + list(pack_map(tilemap)) + tilemap[TILES:]
    return data, (count, anim[0] if anim else 0, len(insets), *rect)


def generate(folder):
    pics, collections = records('PICT.LST'), records('COLL.LST')
    entries = []
    size = 0
    for pic, anim in scenes().items():
        name = collections[int(pics[pic][1])][1].upper()
        data, info = encode(name, anim, collections)
        entries.append((pic, data, info))
        size += len(data) * 2 + 14  # pointer, tile count, seven bytes + padding
    if size > ROM_LIMIT - 2048:  # reserve room for the C loader
        raise ValueError(f'Street art exceeds ROM budget: {size} bytes')
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / 'street_data.h').open('w', encoding='ascii') as out:
        out.write('// Generated by convert_streets.py. Palette, tiles, map, inset maps.\n')
        for pic, data, info in entries:
            write_array(out, f'street_{pic}', data)
        out.write('static const Street streets[] = {\n')
        for pic, _, (count, *params) in entries:
            values = ', '.join(map(str, [count, pic, *params]))
            out.write(f'    {{street_{pic}, {values}}},\n')
        out.write('};\n')
    print(f'Streets: {len(entries)} pictures, {sum(bool(v[2]) for _, _, v in entries)} '
          f'animations, {max(v[0] for _, _, v in entries)} tiles max, {size} bytes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
