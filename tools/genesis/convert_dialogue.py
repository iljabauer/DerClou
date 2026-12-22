#!/usr/bin/env python3
"""Typeset the menus, arrival and Briggs exchange with the original 5x9 font."""

import argparse
import textwrap
from pathlib import Path

from convert_art import DATA, read_ilbm, write_array


# Palette 3. VDP colors are 0x0BGR with three bits per channel.
INK, PAPER, GOLD, MUTED, RULE = range(1, 6)
PALETTE = [0, 0x222, 0xCEE, 0x4AE, 0xCAA, 0x668, 0x242] + [0] * 9


def story():
    data = (DATA / 'TEXTS' / 'STORY_0D.TXT').read_bytes()
    text = bytes(c ^ 0x75 for c in data).decode('cp437')
    sections = {}
    for line in text.splitlines():
        if line.startswith('#'):
            lines = sections[line[1:]] = []
        elif line.strip() and not line.startswith(';') and sections:
            lines.append(line.strip())
    return sections


def draw(font, heading, lines, footer, selected=None):
    pixels = [bytearray([INK] * 320) for _ in range(80)]

    def label(x, y, text, color):
        if x + len(text) * 6 > 320:
            raise ValueError(f'Text too wide: {text}')
        for code in text.encode('cp437'):
            row, col = divmod(code - 32, 64)
            for dy in range(9):
                for dx in range(5):
                    if font[row * 9 + dy][col * 5 + dx]:
                        pixels[y + dy][x + dx] = color
            x += 6

    if not heading:
        skyline = read_ilbm('MENU', indexed=True)[60:120]
        for y, row in enumerate(skyline):
            pixels[y] = bytearray(6 if v else 0 for v in row)
        for i, line in enumerate(lines):
            active = i == selected
            label(160 - 3 * len(line), 3 + i * 13, line, GOLD if active else PAPER)
            if active:
                label(148 - 3 * len(line), 3 + i * 13, '>', GOLD)
        label(160 - 3 * len(footer), 44, footer, MUTED)
        for i, line in enumerate(('basierend auf der Originalversion von neo Software',
                                  'Details darüber finden Sie unter www.neo.at')):
            label(160 - 3 * len(line), 59 + 9 * i, line, PAPER)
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

    def speech(key, final='Weiter'):
        speaker = 'OLD_MATT' if key == 'ST_30_OLD' else 'MATT' if key.startswith('BRIGGS_MATT') else 'BRIGGS'
        heading = {'OLD_MATT': 'LONDON / VICTORIA STATION', 'MATT': 'MATT STUVYSUNT',
                   'BRIGGS': 'HERBERT BRIGGS'}[speaker]
        if speaker == 'OLD_MATT':
            # Keep the closing invitation on its own line as in STORY_0D.
            lines = textwrap.wrap(' '.join(sections[key][:-1]), width=38) + [sections[key][-1]]
        else:
            lines = textwrap.wrap(' '.join(sections[key]), width=38)
        for i in range(0, len(lines), 4):
            action = 'A  ' + (final if i + 4 >= len(lines) else 'Weiter')
            page(speaker, heading, lines[i:i+4], action + '    B  Zurück')

    menu = ['Neues Spiel starten', 'Direkt zum Pub', 'Intro ansehen']
    for option in range(len(menu)):
        page('NONE', '', menu, 'A Wählen   C Laden   Links Pläne   Rechts Funk', option)
    header.write(f'#define ARRIVAL {len(entries)}\n')
    speech('ST_30_OLD')
    header.write(f'#define STATION {len(entries)}\n')
    for option in range(2):
        page('MATT', 'BAHNHOF / VICTORIA STATION', ['London erkunden', 'Zurück zum Hauptmenü'],
             'Oben/Unten    A  Wählen    B  Zurück', option)
    header.write(f'#define PUB {len(entries)}\n')
    for key in ('BRIGGS_1', 'MATT_1', 'BRIGGS_2', 'MATT_2', 'BRIGGS_3'):
        speech('BRIGGS_' + key)

    header.write(f'#define CHOICE {len(entries)}\n')
    choices = [line[1:] for line in sections['BRIGGS_MATT_3'] if line.startswith('*')]
    if len(choices) != 2:
        raise ValueError('Expected two responses to Briggs')
    for option in range(2):
        page('MATT', 'MATT STUVYSUNT', choices, 'Oben/Unten    A  Wählen    B  Zurück', option)
    header.write(f'#define ACCEPT {len(entries)}\n')
    speech('BRIGGS_BRIGGS_4', final='Auftrag starten')
    header.write(f'#define DECLINE {len(entries)}\n')
    speech('BRIGGS_BRIGGS_5', final='Zum Titel')

    header.write(f'#define MENU_TILES {max(size for _, size in entries[:len(menu)])}\n')
    largest = max(size for _, size in entries[len(menu):])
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
