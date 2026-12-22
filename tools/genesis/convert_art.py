#!/usr/bin/env python3
"""Convert locations and dialogue portraits to Genesis 4bpp tile data."""

import argparse
import struct
from collections import Counter
from pathlib import Path


DATA = Path(__file__).resolve().parents[2] / "gamedata"
BLACK = (0, 0, 0)


def unpack_body(body, size):
    """Expand ILBM ByteRun1 (128 is a no-op)."""
    result = bytearray()
    pos = 0
    while len(result) < size:
        code = body[pos]
        pos += 1
        if code < 128:
            result.extend(body[pos:pos + code + 1])
            pos += code + 1
        elif code > 128:
            result.extend([body[pos]] * (257 - code))
            pos += 1
    if len(result) != size:
        raise ValueError("Invalid ILBM body size")
    return result


def read_ilbm(name, *, indexed=False, with_palette=False):
    data = (DATA / "PICTURES" / name).read_bytes()
    if data[:4] != b"FORM" or data[8:12] != b"ILBM":
        raise ValueError(f"Not an ILBM: {name}")
    chunks = {}
    pos = 12
    while pos + 8 <= len(data):
        tag, size = struct.unpack_from(">4sI", data, pos)
        pos += 8
        chunks[tag] = data[pos:pos + size]
        pos += size + (size & 1)

    width, height, planes, mask, compression, key = struct.unpack_from(
        ">HH4xBBBxH", chunks[b"BMHD"]
    )
    if planes != 8 or mask not in (0, 2) or compression not in (0, 1):
        raise ValueError(f"Unsupported ILBM format: {name}")
    # Work in the VDP's 3-bit-per-channel color space from here on.
    colors = [tuple((c * 7 + 127) // 255 for c in rgb)
              for rgb in struct.iter_unpack("BBB", chunks[b"CMAP"])]
    if mask == 2:
        colors[key] = BLACK

    # Each scanline contains all eight planes, each padded to a word.
    stride = 2 * ((width + 15) // 16)
    body = chunks[b"BODY"]
    if compression:
        body = unpack_body(body, stride * planes * height)
    rows = []
    for y in range(height):
        row = bytearray(width)
        for plane in range(planes):
            base = (y * planes + plane) * stride
            for x in range(width):
                bit = (body[base + x // 8] >> (7 - x % 8)) & 1
                row[x] |= bit << plane
        rows.append(row if indexed else [colors[i] for i in row])
    return (rows, colors) if with_palette else rows


def crop_tiles(image, x, y, width, height):
    """Center the crop in a whole-tile rectangle, except PUB starts at y=0."""
    pad_x, pad_y = -width % 8, -height % 8
    left = pad_x // 2
    top = 0 if width == 320 else pad_y // 2
    blank = [BLACK] * (width + pad_x)
    rows = [blank] * top
    for row in image[y:y + height]:
        rows.append([BLACK] * left + row[x:x + width] + [BLACK] * (pad_x - left))
    rows.extend([blank] * (pad_y - top))
    return [
        [pixel for row in rows[ty:ty + 8] for pixel in row[tx:tx + 8]]
        for ty in range(0, len(rows), 8) for tx in range(0, len(blank), 8)
    ]


def distance(a, b):
    r, g, blue = (x - y for x, y in zip(a, b))
    return 3 * r * r + 4 * g * g + 2 * blue * blue


def make_palette(counts, distances, reserved=()):
    # Greedily add the color that most reduces total weighted squared error.
    # Slot zero is transparent: only pixels quantized to black can use it.
    palette = [BLACK, *reserved]
    errors = {c: min((distances[c][r] for r in reserved), default=1000)
              for c in counts if c not in palette}
    while errors and len(palette) < 16:
        def gain(candidate):
            return sum(counts[c] * max(0, error - distances[c][candidate])
                       for c, error in errors.items())

        chosen = max(errors, key=gain)
        palette.append(chosen)
        del errors[chosen]
        for c in errors:
            errors[c] = min(errors[c], distances[c][chosen])
    return palette + [BLACK] * (16 - len(palette))


def fit_palettes(tiles, banks, reserved=()):
    histograms = [Counter(tile) for tile in tiles]
    colors = sorted({c for hist in histograms for c in hist}.union(reserved))
    distances = {a: {b: distance(a, b) for b in colors} for a in colors}
    # Seed the pub's two banks with warm and cool tiles. Alternate fitting
    # palettes and assigning each tile to its lowest-error bank.
    choices = [0] * len(tiles)
    if banks == 2:
        choices = [int(sum(r - b for r, g, b in tile) < 0) for tile in tiles]
    elif banks == 3:
        # Separate the intro's neutral scenery from warm faces and cool skies.
        for i, tile in enumerate(tiles):
            warmth = sum(r - b for r, g, b in tile)
            choices[i] = 1 if warmth > 16 else 2 if warmth < -16 else 0
    best_error = float("inf")
    for _ in range(8):
        groups = [Counter() for _ in range(banks)]
        for bank, hist in zip(choices, histograms):
            groups[bank].update(hist)
        palettes = [make_palette(group, distances, reserved) for group in groups]
        lookups = []
        errors = []
        for palette in palettes:
            opaque = [i for i, c in enumerate(palette) if c != BLACK]
            lookup = {BLACK: 0}
            for c in colors:
                if c != BLACK:
                    lookup[c] = min(opaque, key=lambda i: distances[c][palette[i]])
            lookups.append(lookup)
            errors.append({c: distances[c][palette[lookup[c]]] for c in colors})

        choices = []
        total = 0
        for hist in histograms:
            costs = [sum(n * error[c] for c, n in hist.items()) for error in errors]
            choices.append(costs.index(min(costs)))
            total += min(costs)
        if total >= best_error:
            break
        best_error = total
        best = palettes, lookups, choices
        if banks == 1:
            break
    return best


def convert(name, tiles, banks=1, reserved=()):
    palettes, lookups, choices = fit_palettes(tiles, banks, reserved)
    words = []
    patterns = {}
    tilemap = []
    for tile, bank in zip(tiles, choices):
        indices = bytes(lookups[bank][c] for c in tile)
        if banks > 1:
            slot = patterns.setdefault(indices, len(patterns))
            tilemap.append(slot | (bank << 13))
            if slot < len(words) // 16:
                continue
        # Two big-endian words per scanline, leftmost pixel in the high nibble.
        for i in range(0, 64, 4):
            a, b, c, d = indices[i:i + 4]
            words.append((a << 12) | (b << 8) | (c << 4) | d)
    arrays = {name + "_tiles": words}
    if banks > 1:
        arrays[name + "_map"] = tilemap
    arrays[name + "_palette"] = [
        (b << 9) | (g << 5) | (r << 1) for palette in palettes for r, g, b in palette
    ]
    return arrays


def write_array(header, name, words):
    header.write(f"static const unsigned short {name}[{len(words)}] = {{\n")
    for i in range(0, len(words), 8):
        line = ", ".join(f"0x{v:04x}" for v in words[i:i + 8])
        header.write(f"    {line},\n")
    header.write("};\n\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    output = parser.parse_args().output

    # TEXTS/PICT.LST and COLL.LST: picture 140 = collection 46 (PUB).
    scene = crop_tiles(read_ilbm("PUB"), 0, 0, 320, 140)
    arrays = convert("scene", scene, banks=2)

    # ANIMD.TXT, Victoria Station: four 99x36 frames at (98,73). Include
    # the surrounding pixels so the VDP can swap whole tiles at (96,72).
    station = read_ilbm("BAHNHOF")
    animation = read_ilbm("BAHNHOF.ANI")
    frames = []
    for i in range(4):
        x, y = (i % 2) * 99, (i // 2) * 36
        for dy in range(36):
            station[73 + dy][98:197] = animation[y + dy][x:x + 99]
        frames.extend(crop_tiles(station, 96, 72, 104, 40))
    arrays.update(convert("station", crop_tiles(station, 0, 0, 320, 140) + frames, banks=2))

    # TCMAIN.DAT person 9805 has PictID 56; MATT_PICTID is 7. Both use
    # collection 99. gfxGetPicture uses list position, so Briggs is the
    # first of the two rows labeled 56, not the one at x=248.
    faces = read_ilbm("FACES1")
    arrays.update(convert("briggs", crop_tiles(faces, 62, 0, 62, 67)))
    arrays.update(convert("matt", crop_tiles(faces, 0, 67, 62, 67)))
    arrays.update(convert("old_matt", crop_tiles(read_ilbm("FACES7"), 0, 67, 62, 67)))

    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="ascii") as header:
        header.write("/* Generated by tools/genesis/convert_art.py */\n")
        header.write("#ifndef GENESIS_ART_H\n#define GENESIS_ART_H\n\n")
        for name, words in arrays.items():
            write_array(header, name, words)
        header.write("#endif\n")


if __name__ == "__main__":
    main()
