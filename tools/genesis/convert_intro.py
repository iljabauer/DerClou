#!/usr/bin/env python3
"""Convert the five IFF ANIM-5 reels to native Mega Drive tile updates."""

import argparse
import struct
from pathlib import Path

from convert_art import DATA, convert, crop_tiles, fit_palettes, unpack_body, write_array


REELS = [('AN1_1', 60), ('AN2_4', 17), ('AN3_11', 7), ('AN4_11', 7), ('AN5_11', 7)]
SLOTS = 1280


def chunks(data):
    pos = 0
    while pos < len(data):
        tag, size = struct.unpack_from('>4sI', data, pos)
        pos += 8
        yield tag, data[pos:pos + size]
        pos += size + (size & 1)


def delta(image, data):
    # ANIM-5: each plane is a sequence of vertical byte columns. Each
    # scanline in the planar buffer contains 8 planes of 40 bytes each.
    for plane, pos in enumerate(struct.unpack_from('>8I', data)):
        if not pos:
            continue
        for x in range(40):
            dst = plane * 40 + x
            ops = data[pos]
            pos += 1
            for _ in range(ops):
                op = data[pos]
                pos += 1
                if op == 0:
                    count, value = data[pos:pos + 2]
                    pos += 2
                    values = bytes([value]) * count
                elif op < 128:
                    dst += op * 320
                    continue
                else:
                    count = op & 127
                    values = data[pos:pos + count]
                    pos += count
                image[dst:dst + count * 320:320] = values
                dst += count * 320


def frames(path):
    forms = []
    for tag, form in chunks(path.read_bytes()[12:]):
        if tag != b'FORM' or form[:4] != b'ILBM':
            raise ValueError(f'Unsupported ANIM form in {path}')
        forms.append(dict(chunks(form[4:])))
    first = forms[0]
    width, height, planes, mask, compression = struct.unpack_from('>HH4xBBB', first[b'BMHD'])
    if (width, planes, mask, compression) != (320, 8, 0, 1) or height < 200:
        raise ValueError(f'Unsupported ANIM format in {path}')
    image = unpack_body(first[b'BODY'], 320 * height)
    previous = image.copy()
    colors = [tuple((c * 7 + 127) // 255 for c in rgb)
              for rgb in struct.iter_unpack('BBB', first[b'CMAP'])]
    # As in src/intro/intro.c: frame zero seeds both interleaved buffers,
    # display frames 1 through n-2, using the top 200 lines only.
    for form in forms[1:-1]:
        if form[b'ANHD'][0] != 5 or b'CMAP' in form:
            raise ValueError(f'Unsupported ANIM delta in {path}')
        image, previous = previous, image
        delta(image, form[b'DLTA'])
        yield colors, image


# Expand a byte of each bitplane to eight pixels in parallel.
BITS = [sum(((v >> i) & 1) << (i * 8) for i in range(8)) for v in range(256)]


def unpack_tile(planar):
    pixels = bytearray()
    for a, b, c, d, e, f, g, h in struct.iter_unpack('8B', planar):
        line = (BITS[a] | BITS[b] << 1 | BITS[c] << 2 | BITS[d] << 3 |
                BITS[e] << 4 | BITS[f] << 5 | BITS[g] << 6 | BITS[h] << 7)
        pixels.extend(line.to_bytes(8, 'big'))
    return bytes(pixels)


def tiles(image):
    for y in range(0, 64000, 320 * 8):
        for x in range(y, y + 40):
            yield bytes(image[x:x + 320 * 8:40])


def caption_frames(path):
    # In the three dialogue reels the captions are part of the animation.
    # Six of the twelve frames of a short reaction can be almost black.
    # Hold the original full-brightness lettering through those fades,
    # keeping the picture above it and the exact reel timing.
    band = slice(174 * 320, 193 * 320)
    pending = []
    for colors, image in frames(path):
        if any(image[band]):
            # The decoder reuses both buffers for subsequent ANIM deltas.
            pending.append(image.copy())
            continue
        if pending:
            if len(pending) < 18:
                lettering = pending[len(pending) // 2][band]
                for picture in pending:
                    picture[band] = lettering
            for picture in pending:
                yield colors, picture
            pending.clear()
        yield colors, image
    if pending:
        raise ValueError(f'Caption has no trailing blank in {path}')


def title_art(output, frame, colors):
    # Center the finished logo from the second reel above the menu.
    image = [[(0, 0, 0)] * 320 for _ in range(144)]
    for y in range(140):
        for x in range(268):
            tile = frame[(y + 23) // 8 * 40 + (x + 14) // 8]
            image[y + 2][x + 26] = colors[tile[(y + 23) % 8 * 8 + (x + 14) % 8]]
    art = convert('title', crop_tiles(image, 0, 0, 320, 144))
    with output.open('w', encoding='ascii') as header:
        for name, words in art.items():
            write_array(header, name, words)


def encode_frames(sequence, patterns):
    # Plan the pattern cache offline. Never replace a visible slot: uploads
    # for the next frame run while the current map is still on screen.
    cache = [None] * SLOTS
    slots = {}
    cursor = 0
    previous = set()
    old_map = [None] * 1000
    for frame in sequence:
        current = set(frame)
        protected = current | previous
        if len(protected) > SLOTS:
            raise ValueError('Intro exceeds pattern VRAM')
        uploads = []
        for tile in dict.fromkeys(frame):
            if tile in slots:
                continue
            while cache[cursor] in protected:
                cursor = (cursor + 1) % SLOTS
            if cache[cursor] is not None:
                del slots[cache[cursor]]
            slots[tile] = cursor
            cache[cursor] = tile
            uploads.append((cursor, patterns[tile][1]))
            cursor = (cursor + 1) % SLOTS
        if previous and len(uploads) > 4 * 96:
            raise ValueError('Pattern upload exceeds PAL frame budget')
        previous = current
        new_map = [slots[tile] | patterns[tile][0] << 13 for tile in frame]
        edits = [(i, [v]) for i, v in enumerate(new_map) if v != old_map[i]]
        old_map = new_map
        # Two lists of consecutive runs per frame: patterns, then map words.
        # A zero length terminates each list.
        for changes in (uploads, edits):
            i = 0
            while i < len(changes):
                end = i + 1
                while end < len(changes) and changes[end][0] == changes[end-1][0] + 1:
                    end += 1
                yield end - i
                yield changes[i][0]
                for _, words in changes[i:end]:
                    yield from words
                i = end
            yield 0


def generate(output):
    reels = []
    with (output / 'intro_data.h').open('w', encoding='ascii') as header:
        header.write(f'#define INTRO_SLOTS {SLOTS}\n')
        # CHURCH.VOC is one unsigned 8-bit, 10 kHz PCM block. Resample to
        # the nearest Z80 rate and pad to the driver's 256-byte units.
        voc = (DATA / 'SAMPLES' / 'CHURCH.VOC').read_bytes()
        if voc[26] != 1 or voc[30:32] != b'\x9c\x00':
            raise ValueError('Unexpected church bell format')
        pcm = voc[32:30 + int.from_bytes(voc[27:30], 'little')]
        bell = bytes(pcm[i * 10000 // 11025] ^ 128 for i in range(len(pcm) * 11025 // 10000))
        bell += bytes(-len(bell) % 256)
        header.write('__attribute__((aligned(256)))\n')
        write_array(header, 'church_bell', [v for v, in struct.iter_unpack('>H', bell)])
        for index, (name, delay) in enumerate(REELS):
            unique = {}
            sequence = []
            decode = frames if index < 2 else caption_frames
            for colors, image in decode(DATA / 'INTROPIX' / (name + '.ANM')):
                sequence.append([unique.setdefault(tile, len(unique)) for tile in tiles(image)])
            pixels = [unpack_tile(tile) for tile in unique]
            if index == 1:
                title_art(output / 'title.h', [pixels[i] for i in sequence[24]], colors)
            rgb = [[colors[c] for c in tile] for tile in pixels]
            palettes, lookups, banks = fit_palettes(rgb, 1 if index < 2 else 3)
            palette = [(b << 9) | (g << 5) | (r << 1)
                       for group in palettes for r, g, b in group]
            patterns = []
            for tile, bank in zip(rgb, banks):
                indices = [lookups[bank][c] for c in tile]
                words = [(a << 12) | (b << 8) | (c << 4) | d
                         for a, b, c, d in zip(*[iter(indices)] * 4)]
                patterns.append((bank, words))
            stream = list(encode_frames(sequence, patterns))
            print(f'{name}: {len(sequence)} frames, {len(stream) * 2} bytes')
            write_array(header, name + '_palette', palette)
            write_array(header, name + '_data', stream)
            reels.append(f'    {{{name}_palette, {name}_data, {len(palette)}, {len(sequence)}, {delay}}},\n')
        header.write('static const Reel reels[] = {\n')
        header.writelines(reels)
        header.write('};\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    generate(parser.parse_args().output)
