#!/usr/bin/env python3
"""Verify linked 68000 picture pointers, compression and source transparency.

Run from the root with python3 -B after building the unbanked E2 ROM.
The source mask check is independent of the converter's fitted palettes.
"""
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path.cwd() / 'tools/genesis'))
import convert_portraits
import convert_streets
from convert_art import read_ilbm

build = Path('build/genesis')
rom = (build / 'DerClou.bin').read_bytes()
symbols = {}
for row in (build / 'project/out/symbol.txt').read_text().splitlines():
    fields = row.split()
    if len(fields) == 3:
        symbols[fields[2].split('.')[0]] = int(fields[0], 16)


def words(offset, length):
    assert offset % 2 == 0 and 0 < offset < len(rom)
    return struct.unpack_from(f'>{length}H', rom, offset)


def faces():
    dictionary = words(symbols['face_words'], 256)
    pictures, collections = map(convert_streets.records, ['PICT.LST', 'COLL.LST'])
    sheets = {}
    palette_pixels = black = transparent = 0
    expected = {n: (pal, tiles) for n, pal, tiles in convert_portraits.portraits()}
    for n in range(max(expected) + 1):
        palette, p = struct.unpack_from('>II', rom, symbols['portraits'] + 8*n)
        if n not in expected:
            assert (palette, p) == (0, 0)
            continue
        assert symbols[f'palette_{n}'] == palette and symbols[f'face_{n}'] == p
        colors16 = words(palette, 16)
        assert tuple(expected[n][0]) == colors16
        tiles = []
        for i in range(144):
            mask = rom[p]
            p += 1
            for bit in range(7, -1, -1):
                if mask & (1 << bit):
                    tiles.append(dictionary[rom[p]])
                    p += 1
                else:
                    tiles.append(int.from_bytes(rom[p:p+2], 'big'))
                    p += 2
        assert tiles == expected[n][1]
        _, coll, left, top, w, h, _, _ = map(int, pictures[n])
        if n in (73, 74):  # FACES2 has only one row.
            top = 0
        if coll not in sheets:
            sheets[coll] = read_ilbm(collections[coll][1].upper(), indexed=True, with_palette=True)
        sheet, colors = sheets[coll]
        for y in range(h):
            for x in range(w):
                idx = sheet[top+y][left+x] if top+y < len(sheet) else 0
                u, v = x+1, y+2  # 62×67 centered in the 64×72 panel
                word = tiles[16*(v//8*8 + u//8) + 2*(v%8) + u%8//4]
                slot = word >> (12 - 4*(u%4)) & 15
                assert bool(slot) == bool(idx), (n, x, y, idx, slot)
                if not idx:
                    transparent += 1
                elif colors[idx] == (0, 0, 0):
                    assert slot == 3 and colors16[3] == 0
                    black += 1
                else:
                    palette_pixels += 1
    assert len(expected) == 134
    print(f'{len(expected)} linked crops: {palette_pixels} colored, {black} opaque black, {transparent} transparent')


def streets():
    header = (build / 'project/inc/street_data.h').read_text()
    pattern = r'\b((?:street|codes)_\d+)\[\d*\] = \{(.*?)\};'
    arrays = {name: [int(v, 0) for v in re.findall(r'0x[0-9a-f]+|\d+', values)]
              for name, values in re.findall(pattern, header, re.S)}
    seen = set()
    poses = 0
    for k in range(67):
        entry = struct.unpack_from('>IIH8B', rom, symbols['streets'] + 18*k)
        data, codes, count, n, anim, frames, x, y, w, h, wait = entry
        assert 0 < count <= 720 and n not in seen
        seen.add(n)
        poses += frames
        a, b = arrays[f'street_{n}'], arrays[f'codes_{n}']
        assert tuple(a) == words(data, len(a)) and rom[codes:codes+len(b)] == bytes(b)
        i = 0
        j = 32 + 512  # two palettes and 256 dictionary entries
        for _ in range(count):
            lookups = bin(b[i]).count('1')
            i += 1 + lookups
            j += 2 * (8 - lookups)
        assert i == len(b)
        cell = -1
        next_tile = 0
        for _ in range(90):
            flags = a[j]
            j += 1
            for shift in range(14, -1, -2):
                tag = flags >> shift & 3
                if tag < 2:
                    cell = next_tile
                    next_tile += 1
                elif tag == 2:
                    cell = a[j] & 2047
                    j += 1
                assert 0 <= cell < count
        assert len(a) - j == (308 if n == 176 else frames*w*h), (n, len(a)-j, frames, w, h)
        assert all((cell & 2047) < count for cell in a[j:])
    assert seen == set(convert_streets.scenes()) and poses == 207
    print(f'{len(seen)} linked street/story images: all 720-cell maps, {poses} poses and two Jaguar map swaps in bounds')


if __name__ == '__main__':
    faces()
    streets()
