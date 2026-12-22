#!/usr/bin/env python3
"""Typeset the Briggs exchange with the original 5x9 menu font at build time."""

import argparse
import textwrap
from pathlib import Path

from convert_art import DATA, read_ilbm, write_array


# Palette 3. VDP colors are 0x0BGR with three bits per channel.
INK, PAPER, GOLD, MUTED, RULE = range(1, 6)
PALETTE = [0, 0x222, 0xCEE, 0x4AE, 0xCAA, 0x668] + [0] * 10


def story():
    data = (DATA / 'TEXTS' / 'STORY_0D.TXT').read_bytes()
    text = bytes(c ^ 0x75 for c in data).decode('cp437')
    sections = {}
    for line in text.splitlines():
        if line.startswith('#'):
            lines = sections[line[1:]] = []
        elif line.strip() and sections:
            lines.append(line.strip())
    return sections


def draw(font, heading, lines, footer, selected=None):
    pixels = [bytearray([INK] * 320) for _ in range(80)]

    def label(x, y, text, color, scale=1):
        if x + len(text) * 6 * scale > 320:
            raise ValueError(f'Text too wide: {text}')
        for code in text.encode('cp437'):
            row, col = divmod(code - 32, 64)
            for dy in range(9 * scale):
                for dx in range(5 * scale):
                    if font[row * 9 + dy // scale][col * 5 + dx // scale]:
                        pixels[y + dy][x + dx] = color
            x += 6 * scale

    if not heading:
        label(106, 4, 'DER CLOU!', GOLD, 2)
        label(103, 23, 'MEGA DRIVE EDITION', PAPER)
        for i, line in enumerate(lines):
            label(160 - 3 * len(line), 35 + 10 * i, line, MUTED)
        label(160 - 3 * len(footer), 61, footer, GOLD)
    else:
        label(80, 3, heading, GOLD)
        pixels[13][80:312] = bytes([RULE] * 232)
        if selected is None:
            for i, line in enumerate(lines):
                label(80, 17 + 11 * i, line, PAPER)
        else:
            for i, line in enumerate(lines):
                active = i == selected
                label(80, 23 + 16 * i, ('> ' if active else '  ') + line,
                      GOLD if active else MUTED)
        label(80, 63, footer, MUTED)
    return pixels


def emit_page(header, name, pixels, speaker):
    # Each page has a local tile dictionary; only two pages need VRAM.
    tiles = {}
    indices = []
    for y in range(0, 80, 8):
        for x in range(0, 320, 8):
            tile = bytes(v for row in pixels[y:y+8] for v in row[x:x+8])
            indices.append(tiles.setdefault(tile, len(tiles)))
    words = [(a << 12) | (b << 8) | (c << 4) | d for tile in tiles
             for a, b, c, d in zip(*[iter(tile)] * 4)]
    write_array(header, name + '_tiles', words)
    write_array(header, name + '_map', indices)
    return f'    {{{name}_tiles, {name}_map, {len(tiles)}, {speaker}}},\n', len(tiles)


def generate(header):
    font = read_ilbm('MENU.FNT', indexed=True)
    sections = story()
    entries = []
    write_array(header, 'ui_palette', PALETTE)

    def page(speaker, *args):
        pixels = draw(font, *args)
        entries.append(emit_page(header, f'page_{len(entries)}', pixels, speaker))

    def speech(key, final=False):
        speaker = 'MATT' if key.startswith('MATT') else 'BRIGGS'
        heading = 'MATT STUVYSUNT' if speaker == 'MATT' else 'HERBERT BRIGGS'
        lines = textwrap.wrap(' '.join(sections['BRIGGS_' + key]), width=38)
        for i in range(0, len(lines), 4):
            ending = final and i + 4 >= len(lines)
            action = 'A  Nochmal' if ending else 'A  Weiter'
            page(speaker, heading, lines[i:i+4], action + '    B  Zurück')

    page('NONE', '', ['basierend auf der Originalversion von neo Software',
                      'Details darüber finden Sie unter www.neo.at'], 'START   Im Pub')
    for key in ('BRIGGS_1', 'MATT_1', 'BRIGGS_2', 'MATT_2', 'BRIGGS_3'):
        speech(key)

    header.write(f'#define CHOICE {len(entries)}\n')
    choices = [line[1:] for line in sections['BRIGGS_MATT_3'] if line.startswith('*')]
    if len(choices) != 2:
        raise ValueError('Expected two responses to Briggs')
    for option in range(2):
        page('MATT', 'MATT STUVYSUNT', choices, 'Oben/Unten    A  Wählen    B  Zurück', option)
    header.write(f'#define ACCEPT {len(entries)}\n')
    speech('BRIGGS_4', final=True)
    header.write(f'#define DECLINE {len(entries)}\n')
    speech('BRIGGS_5', final=True)

    largest = max(size for _, size in entries)
    header.write(f'#define PANEL_TILES {largest}\n')
    header.write('static const Page pages[] = {\n')
    header.writelines(entry for entry, _ in entries)
    header.write('};\n')
    print(f'{len(entries)} dialogue panels, max {largest} tiles ({largest * 32} bytes)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii') as out:
        generate(out)
