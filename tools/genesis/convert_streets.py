#!/usr/bin/env python3
"""Convert London backgrounds, animated insets and story illustrations to VDP tiles."""

import argparse
import struct
from collections import Counter
from pathlib import Path

from convert_art import BLACK, DATA, crop_tiles, distance, fit_palettes, read_ilbm, write_array
from convert_intro import chunks, unpack_tile


# story.c gfxShow: inset picture -> underlying picture. Only FAMILY uses
# GFX_OVERLAY (transparent index 0); the others copy the entire rectangle.
INSETS = {152: 163, 157: 141, 165: 158, 169: 161}
ROM_LIMIT = 800 * 1024  # all exteriors at native resolution on the 4 MiB cartridge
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
            _, wait, pic, *anim = map(int, line.split(','))
            # All London animations omit PLAY_MODE_POS (ping-pong).
            if anim and (len(anim) != 7 or not 1 <= wait <= 255):
                raise ValueError(f'Unexpected London animation: {key}')
            descriptions[key] = pic, (anim + [wait] if anim else [])
    pictures = {}
    for name in names:
        key = name.replace(',', '_')
        if key not in descriptions:
            continue
        pic, anim = descriptions[key]
        if anim or pic not in pictures:
            pictures[pic] = anim
    pictures[168] = []  # tcDoneMafia, full screen
    for pic in INSETS:
        pictures[pic] = []
    return pictures


def animation_sheet(name):
    if name != 'SKY19.ANI':
        return read_ilbm(name, indexed=True)
    # The kiosk is one row shorter than COLL.LST. gfxPrepareColl pads the
    # sheet with index zero; GFX_ONE_STEP copies even that final row.
    parts = dict(chunks((DATA / 'PICTURES' / name).read_bytes()[12:]))
    if struct.unpack_from('>HH4xBBB', parts[b'BMHD']) != (48, 18, 8, 2, 0):
        raise ValueError('Unexpected SKY19.ANI format')
    body = parts[b'BODY']
    return [b''.join(unpack_tile(body[p+x:p+48:6]) for x in range(6))
            for p in range(0, len(body), 48)] + [bytes(48)]


def frames(background, colors, sheet, count, width, height, gap, x, y):
    # Composite first, then crop on 8-pixel boundaries. This preserves static
    # pixels around unaligned frames and lets them share patterns with BG_B.
    left, top = x // 8, y // 8
    cols, rows = (x + width + 7) // 8 - left, (y + height + 7) // 8 - top
    across = (len(sheet[0]) + gap) // (width + gap)
    if (count < 2 or not across or x + width > 320 or y + height > 140 or
            (count + across - 1) // across * height > len(sheet)):
        raise ValueError('Invalid London animation dimensions')
    images = []
    for i in range(count):
        sy, sx = (i // across) * height, (i % across) * (width + gap)
        for dy, row in enumerate(sheet[sy:sy + height]):
            background[y + dy][x:x + width] = [colors[c] for c in row[sx:sx + width]]
        images.append(crop_tiles(background, left * 8, top * 8, cols * 8, rows * 8))
    return images, (left, top, cols, rows)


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


def scene_tiles(base, insets, rect, banks):
    # Fit one bank per screen position across the whole animation. Otherwise
    # even stationary pixels around an unaligned inset can change color.
    x, y, w, h = rect
    positions = [(y + row) * 40 + x + col for row in range(h) for col in range(w)]
    groups = base.copy()
    for pos, poses in zip(positions, zip(*insets)):
        groups[pos] = base[pos] + [pixel for tile in poses for pixel in tile]
    palettes, lookups, choices = fit_palettes(groups, banks)
    palette = [(b << 9) | (g << 5) | (r << 1) for bank in palettes for r, g, b in bank]
    palette += [0] * (32 - len(palette))
    tiles = base + [tile for inset in insets for tile in inset]
    choices += [choices[pos] for pos in positions] * len(insets)
    unique = {}
    tilemap = []
    for tile, bank in zip(tiles, choices):
        indices = [lookups[bank][c] for c in tile]
        pattern = tuple((a << 12) | (b << 8) | (c << 4) | d
                        for a, b, c, d in zip(*[iter(indices)] * 4))
        # PAL0/2 keep the portrait and HUD banks free.
        tilemap.append(unique.setdefault(pattern, len(unique)) | (bank << 14))
    return palette, [word for pattern in unique for word in pattern], tilemap


def fit_patterns(palette, patterns, tilemap, rect):
    """Keep every animation tile resident. Merge only similar static tiles."""
    excess = len(patterns) // 16 - TILES
    if excess <= 0:
        return patterns, tilemap
    x, y, w, h = rect
    uses = Counter(cell & 0x7ff for cell in tilemap)
    colors = [tuple((word >> i) & 7 for i in (1, 5, 9)) for word in palette]
    costs = [[distance(a, b) for b in colors] for a in colors]
    candidates = []
    # Leave the partially filled bottom row and the short SKY23 right edge
    # alone: replacing them can paint over the padding outside the picture.
    for i, cell in enumerate(tilemap[:TILES - 40]):
        index = cell & 0x7ff
        row, col = divmod(i, 40)
        if uses[index] > 1 or col == 39 or (x <= col < x + w and y <= row < y + h):
            continue
        bank = (cell >> 14) * 16
        pixels = [bank + ((word >> shift) & 15) for word in patterns[index * 16:(index + 1) * 16]
                  for shift in (12, 8, 4, 0)]
        # Compare neighbors in brightness order, using the same weighted
        # RGB error as palette fitting. Each tile participates at most once.
        brightness = sum(sum(colors[p]) for p in pixels)
        candidates.append((brightness, cell, pixels))
    candidates.sort()
    pairs = []
    for pos, (_, cell, pixels) in enumerate(candidates):
        for _, other, target in candidates[pos + 1:pos + 17]:
            error = sum(costs[a][b] for a, b in zip(pixels, target))
            pairs.append((error, cell, other))
    replace = {}
    keep = set()
    for _, cell, other in sorted(pairs):
        if cell in replace or cell in keep or other in replace or other in keep:
            continue
        replace[cell] = other
        keep.add(other)
        if len(replace) == excess:
            break
    # pack_map relies on pattern indices being assigned in first-use order.
    indices = {}
    result = []
    for cell in tilemap:
        cell = replace.get(cell, cell)
        result.append((cell & 0x4000) | indices.setdefault(cell & 0x7ff, len(indices)))
    return [word for i in indices for word in patterns[i * 16:(i + 1) * 16]], result


def trim_frames(tilemap, rect):
    # Drop unchanged borders so even National Galery's 208-pixel animation
    # fits alongside a face, footer, two palettes and 40x10 panel (3936 bytes).
    x, y, w, h = rect
    changes = []
    for i in range(w * h):
        base = tilemap[(y + i // w) * 40 + x + i % w]
        if any(cell != base for cell in tilemap[TILES + i::w * h]):
            changes.append(i)
    if not changes:
        raise ValueError('London animation has no visible frames')
    left, right = min(i % w for i in changes), max(i % w for i in changes) + 1
    top, bottom = min(changes) // w, max(changes) // w + 1
    if 3936 + 2 * (right - left) * (bottom - top) > 4096:
        raise ValueError('London animation exceeds DMA budget')
    maps = [tilemap[start + row * w + col] for start in range(TILES, len(tilemap), w * h)
            for row in range(top, bottom) for col in range(left, right)]
    return maps, (x + left, y + top, right - left, bottom - top)


def telephone(palette, patterns, tilemap, pics, collections):
    """Fit tcTelefon into the unused end of HOTEL's tile bank."""
    coll, sx, sy, width, height, x, y = map(int, pics[175][1:])
    if (sx, sy, width, height, x, y) != (0, 0, 80, 64, 120, 40):
        raise ValueError('Unexpected telephone rectangle')
    phone = read_ilbm(collections[coll][1].upper(), indexed=True)
    # GFX_ONE_STEP even copies index zero. Use the live HOTEL palette,
    # including that entry's actual color rather than the ILBM mask key.
    name = collections[int(pics[173][1])][1].upper()
    cmap = dict(chunks((DATA / 'PICTURES' / name).read_bytes()[12:]))[b'CMAP']
    colors = [sum(((v * 7 + 127) // 255) << (1 + 4 * i) for i, v in enumerate(rgb))
              for rgb in struct.iter_unpack('BBB', cmap)]
    tiles = crop_tiles([[colors[i] for i in row] for row in phone], sx, sy, width, height)

    unique = {}

    def pattern(indices):
        return unique.setdefault(bytes(indices), len(unique))

    # PAL0 lacks the bright gray. Its last shade also occurs in PAL2:
    # cover those few pixels on BG_A while slot 15 shows the highlight.
    # The two telephone corners use BG_A for HOTEL's index zero as well.
    back, front = palette[:15] + [0xaaa], palette[16:]
    shade = front.index(palette[15])
    room, call, masks = [], [], []
    for pos, cell in enumerate(tilemap):
        row, col = divmod(pos, 40)
        if x <= col * 8 < x + width and y <= row * 8 < y + height:
            tile = tiles[len(room)]
            room.append(cell)
            call.append(pattern(back.index(c) if c in back else 0 for c in tile))
            mask = [0 if c in back else front.index(c) for c in tile]
        elif not cell & 0x4000:
            words = patterns[cell * 16:(cell + 1) * 16]
            mask = [shade if ((word >> shift) & 15) == 15 else 0
                    for word in words for shift in (12, 8, 4, 0)]
        else:
            continue
        if any(mask):
            masks.extend((col, row, 0x4000 | pattern(mask)))
    if len(patterns) // 16 + len(unique) > TILES:
        raise ValueError('Telephone overlaps hotel room tiles')
    transfers = len(masks) // 3
    if transfers > 8 or 32 * len(unique) + 2 * (1 + len(call) + transfers) > 4096:
        raise ValueError('Telephone exceeds DMA budget')
    words = [(a << 12) | (b << 8) | (c << 4) | d
             for tile in unique for a, b, c, d in struct.iter_unpack('4B', tile)]
    return dict(phone_colors=[palette[15], back[15]], phone_tiles=words,
                room_map=room, phone_map=call, phone_masks=masks)


def encode(pic, anim, pics, collections, phone=None):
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
    # PlayAnim shows the original backdrop before animator's first tick.
    # Picture 161 is also used without animation in the police office.
    base = crop_tiles(background, 0, 0, 320, 144)
    if anim:
        sheet = animation_sheet(collections[anim[0]][1].upper())
        insets, rect = frames(background, colors, sheet, *anim[1:-1])
    else:
        insets, rect = [], (0, 0, 0, 0)
    # The warm/cool split leaves an empty bank for these pictures.
    banks = 1 if name in ('KLOSTER', 'SABIEN', 'SKY23') else 2
    palette, patterns, tilemap = scene_tiles(base, insets, rect, banks)
    patterns, tilemap = fit_patterns(palette, patterns, tilemap, rect)
    if pic == 173 and phone is not None:
        if anim:
            raise ValueError('Telephone needs the static hotel room')
        phone.update(telephone(palette, patterns, tilemap, pics, collections))
    count = len(patterns) // 16
    if count > TILES:
        raise ValueError(f'{name}: {count} tiles exceed VRAM limit of {TILES}')
    words, codes = pack_rows(patterns)
    maps, rect = trim_frames(tilemap, rect) if anim else ([], rect)
    data = palette + words + list(pack_map(tilemap)) + maps
    return data, codes, (count, anim[0] if anim else 0, len(insets), *rect, anim[-1] if anim else 0)


def generate(folder):
    pics, collections = records('PICT.LST'), records('COLL.LST')
    entries = []
    phone = {}
    size = 0
    for pic, anim in scenes().items():
        data, codes, info = encode(pic, anim, pics, collections, phone)
        entries.append((pic, data, codes, info))
        size += len(data) * 2 + len(codes) + (len(codes) & 1) + 18
    if not phone:
        raise ValueError('Missing hotel room for telephone')
    size += sum(2 * len(values) for values in phone.values())
    if size > ROM_LIMIT - 2048:  # reserve room for the C loader
        raise ValueError(f'Street art exceeds ROM budget: {size} bytes')
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / 'telephone_data.h').open('w', encoding='ascii') as out:
        out.write('// Generated by convert_streets.py. Maps relative to each tile bank.\n')
        for name, values in phone.items():
            write_array(out, name, values)
    with (folder / 'street_data.h').open('w', encoding='ascii') as out:
        out.write('// Generated by convert_streets.py. Palette, tiles, map, inset maps.\n')
        for pic, data, codes, info in entries:
            write_array(out, f'street_{pic}', data)
            out.write(f'static const unsigned char codes_{pic}[] = {{\n')
            for i in range(0, len(codes), 24):
                out.write('    ' + ', '.join(map(str, codes[i:i + 24])) + ',\n')
            out.write('};\n')
        out.write('static const Street streets[] = {\n')
        for pic, _, _, (count, *params) in entries:
            values = ', '.join(map(str, [count, pic, *params]))
            out.write(f'    {{street_{pic}, codes_{pic}, {values}}},\n')
        out.write('};\n')
    print(f'Streets: {len(entries)} pictures + telephone, {sum(bool(v[2]) for *_, v in entries)} '
          f'animations, {max(v[0] for *_, v in entries)} tiles max, {size} bytes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
