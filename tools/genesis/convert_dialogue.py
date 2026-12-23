#!/usr/bin/env python3
"""Typeset the menus, arrival and Briggs exchange with the original 5x9 font."""

import argparse
import textwrap
from pathlib import Path

from convert_art import DATA, read_ilbm, write_array


# Palette 3. VDP colors are 0x0BGR with three bits per channel.
BLACK, INK, PAPER, GOLD, BRASS, BRONZE, WINE, RED = range(8)
STEEL, SILVER = 13, 15
PALETTE = [0, 0x220, 0xCEE, 0x6CE, 0x28C, 0x248, 0x226, 0x22A,
           0x420, 0x442, 0x642, 0x662, 0x864, 0x886, 0xAA8, 0xECA]

# MENU's original skyline ramp (indices 231–245): blue-green shadows,
# illuminated clock and a few picked-out windows in the bridge towers.
SKYLINE = bytes([BLACK] * 231 + [8, 8, 9, 10, 11, 12, 9, 8, 13, 14, 14,
                                BRASS, GOLD, GOLD, PAPER] + [BLACK] * 10)

TITLE_KEYS = '↑↓ Wahl  A OK  C Passwort  ← Pläne  → Extras'
CHOICE_KEYS = '↑↓ Wahl  A/START OK  B Zurück'
NOTICES = ('basierend auf der Originalversion von neo Software',
           'Details darüber finden Sie unter www.neo.at')


def keycap(font, key):
    """The same 10px-high pad buttons are stamped by the live panel renderer."""
    width = 6 * len(key) + 5
    face = SILVER if key in '↑↓←→' else GOLD
    rows = [bytearray([face] * width) for _ in range(10)]
    rows[0][:] = bytes([INK, INK] + [PAPER] * (width - 4) + [INK, INK])
    rows[1][0] = rows[1][-1] = rows[-1][0] = rows[-1][-1] = INK
    if key in '↑↓←→':
        for dy, length in enumerate((1, 3, 5, 7, 3, 3, 3)):
            for dx in range(-(length // 2), length // 2 + 1):
                a = dy if key in '↑←' else 6 - dy
                x, y = (5 + dx, a) if key in '↑↓' else (2 + a, 3 + dx)
                rows[2+y][x] = BLACK
    else:
        for i, code in enumerate(key.encode('cp437')):
            row, col = divmod(code - 32, 64)
            for y in range(7):
                for x in range(5):
                    if font[row*9+y][col*5+x]:
                        rows[2+y][3+6*i+x] = BLACK
    return rows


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


def draw(font, heading, lines, footer, selected=None, *, cinema=False):
    height = 16 if cinema and not heading else 80
    pixels = [bytearray([INK if heading or cinema else BLACK] * 320) for _ in range(height)]

    def bar(x, y, width, color):
        pixels[y][x:x + width] = bytes([color]) * width

    def label(x, y, text, color, bold=False):
        advance = 7 if bold else 6
        if x < 8 or x + len(text) * advance > 312 or not 0 <= y <= height - 9:
            raise ValueError(f'Text outside panel: {text}')
        for code in text.encode('cp437'):
            row, col = divmod(code - 32, 64)
            for dy in range(9):
                for dx in range(5):
                    if font[row * 9 + dy][col * 5 + dx]:
                        pixels[y + dy][x + dx] = color
                        if bold:
                            pixels[y + dy][x + dx + 1] = BRONZE if color == GOLD else STEEL
            x += advance

    def ribbon(x, y, width):
        # A clipped velvet band with a shaded gold pointer in the left gutter.
        for dy in range(-2, 10):
            inset = max(0, -dy, dy - 7)
            color = RED if dy == -2 else BRONZE if dy == 9 else WINE
            bar(x + inset, y + dy, width - 2 * inset, color)
        shades = (PAPER, GOLD, GOLD, GOLD, GOLD, BRASS, BRASS)
        for dy, length in enumerate((2, 4, 6, 8, 6, 4, 2)):
            bar(x + 4, y + dy, length, shades[dy])

    def button(x, y, key):
        for dy, row in enumerate(keycap(font, key)):
            if cinema:  # Keep the scrolling names behind the entire cap.
                row = row.replace(bytes([BLACK]), bytes([INK]))
            pixels[y + dy - 2][x:x + len(row)] = row
        return x + len(row)

    def controls(x, y, gap):
        # Two spaces separate commands, including the epilogue's own hints.
        for command in footer.split('  '):
            key, action = command.split(' ', 1)
            if key == '↑↓':
                x = button(x, y, '↑') + 1
                key = '↓'
            *prefix, key = key.split('/')
            for alternative in prefix:
                x = button(x, y, alternative)
                label(x + 2, y, '/', PAPER)
                x += 8
            x = button(x, y, key) + 4
            label(x, y, action, PAPER)
            x += len(action) * 6 + gap
        return x - gap

    if cinema:
        # A fixed strip below the 200-line reels and over the scrolling roll.
        # The end card repeats the title notices between two jeweled rules.
        y = 64 if heading else 4
        gap = 18
        width = -gap
        for command in footer.split('  '):
            key, action = command.split(' ', 1)
            width += sum(6 * len(k) + 5 for k in key.split('/')) + key.count('/') * 8
            width += 4 + len(action) * 6 + gap
        x = (320 - width) // 2
        if x < 24 or controls(x, y, gap) != x + width:
            raise ValueError(f'Bad cinema legend: {footer}')
        for left, right, cy in ((10, x - 10, y + 3), (330 - x, 310, y + 3)):
            bar(left, cy, right - left, BRONZE)
        for cx in (x - 11, 330 - x):
            for dy, length in enumerate((1, 3, 5, 3, 1)):
                bar(cx - length // 2, y + 1 + dy, length, GOLD)
        bar(0, 0, 320, BRASS)
        if heading:
            label(160 - 7 * len(heading) // 2, 8, heading, GOLD, bold=True)
            bar(96, 20, 128, BRONZE)
            for i, line in enumerate(lines):
                label(160 - 3 * len(line), 28 + 12 * i, line, PAPER)
            bar(96, 54, 128, BRONZE)
    elif not heading:
        # Pan the landmarks apart to flank the menu without cutting either tower.
        for y, row in enumerate(read_ilbm('MENU', indexed=True)[65:104]):
            skyline = row.translate(SKYLINE)
            pixels[y][:75] = skyline[14:89]
            pixels[y][245:] = skyline[223:298]
            for x in (76, 243):
                pixels[y][x] = GOLD if y in (0, 1, 37, 38) else BRONZE
        for i, line in enumerate(lines):
            x = 160 - 7 * len(line) // 2
            if x < 94:  # Leave four clear pixels beyond the pointer tip.
                raise ValueError(f'Title option too wide: {line}')
            y = 4 + 12 * i
            if i == selected:
                ribbon(78, y, 164)
            label(x, y, line, GOLD if i == selected else PAPER, bold=True)
        bar(0, 39, 320, BRASS)
        for y in range(40, 54):
            bar(0, y, 320, INK)
        controls(11, 43, 9)
        bar(0, 54, 320, BRONZE)
        for i, line in enumerate(NOTICES):
            label(160 - 3 * len(line), 56 + 10 * i, line, PAPER)
    else:
        # Keep the capitals, choice lines and key legends on tile rows. Even
        # one extra scanline per label is expensive across all 24 pages.
        label(80, 1, heading, GOLD, bold=True)
        bar(80, 12, 232, BRONZE)
        bar(80, 12, len(heading) * 7, BRASS)
        bar(80, 13, 6, BRONZE)
        for dy, width in enumerate((1, 3, 5, 3, 1)):
            bar(304 - width // 2, 10 + dy, width, GOLD)
        if selected is None:
            for i, line in enumerate(lines):
                label(80, 16 + 11 * i, line, PAPER)
        else:
            for i, line in enumerate(lines):
                y = 24 + 16 * i
                if i == selected:
                    ribbon(80, y, 232)
                label(100, y, line, GOLD if i == selected else PAPER)
        bar(80, 59, 232, BRONZE)
        controls(80, 64, 14)
    return pixels


def pack_map(indices):
    # Local patterns are numbered by first use. Encode runs of new tiles,
    # repeats of the last cell and single references (extended above 127).
    out = bytearray()
    i = new = 0
    while i < len(indices):
        tile = indices[i]
        n = 1
        if tile == new:
            while n < 64 and i+n < len(indices) and indices[i+n] == new+n:
                n += 1
            out.append(128 + n - 1)
            new += n
        elif tile == indices[i-1]:
            while n < 63 and i+n < len(indices) and indices[i+n] == tile:
                n += 1
            out.append(192 + n - 1)
        elif tile < 128:
            out.append(tile)
        else:
            out.extend((255, tile - 128))
        i += n
    return out


def emit_page(header, name, pixels, speaker, patterns):
    # Each page has a local tile dictionary; only two pages need VRAM.
    tiles = {}
    indices = []
    for y in range(0, len(pixels), 8):
        for x in range(0, 320, 8):
            tile = bytes(v for row in pixels[y:y+8] for v in row[x:x+8])
            indices.append(tiles.setdefault(tile, len(tiles)))
    write_array(header, name + '_tiles', [patterns.setdefault(t, len(patterns)) for t in tiles])
    packed = pack_map(indices)
    header.write(f'static const unsigned char {name}_map[] = {{\n')
    for i in range(0, len(packed), 24):
        header.write('    ' + ','.join(map(str, packed[i:i+24])) + ',\n')
    header.write('};\n')
    return f'    {{{name}_tiles, {name}_map, {len(tiles)}, {speaker}}},\n', len(tiles)


def generate(header):
    font = read_ilbm('MENU.FNT', indexed=True)
    sections = story()
    entries = []
    voices = []
    patterns = {}
    write_array(header, 'ui_palette', PALETTE)

    def page(speaker, *args):
        pixels = draw(font, *args)
        entries.append(emit_page(header, f'page_{len(entries)}', pixels, speaker, patterns))

    def speech(key, final='Weiter'):
        first = len(entries)
        speaker = 'OLD_MATT' if key == 'ST_30_OLD' else 'MATT' if key.startswith('BRIGGS_MATT') else 'BRIGGS'
        heading = {'OLD_MATT': 'LONDON / VICTORIA STATION', 'MATT': 'MATT STUVYSUNT',
                   'BRIGGS': 'HERBERT BRIGGS'}[speaker]
        if speaker == 'OLD_MATT':
            # Keep the closing invitation on its own line as in STORY_0D.
            lines = textwrap.wrap(' '.join(sections[key][:-1]), width=38) + [sections[key][-1]]
        else:
            lines = textwrap.wrap(' '.join(sections[key]), width=38)
        for i in range(0, len(lines), 4):
            action = final if i + 4 >= len(lines) else 'Weiter'
            page(speaker, heading, lines[i:i+4], f'A/START {action}  B Zurück')
        if (DATA / 'AUDIO' / f'{key}.WAV').is_file():
            voices.append((first, len(entries), key))

    menu = ['Neues Spiel starten', 'Direkt zum Pub', 'Intro ansehen']
    for option in range(len(menu)):
        page('NONE', '', menu, TITLE_KEYS, option)
    header.write(f'#define ARRIVAL {len(entries)}\n')
    speech('ST_30_OLD')
    header.write(f'#define STATION {len(entries)}\n')
    for option in range(2):
        page('MATT', 'BAHNHOF / VICTORIA STATION', ['London erkunden', 'Zurück zum Hauptmenü'],
             CHOICE_KEYS, option)
    header.write(f'#define PUB {len(entries)}\n')
    for key in ('BRIGGS_1', 'MATT_1', 'BRIGGS_2', 'MATT_2', 'BRIGGS_3'):
        speech('BRIGGS_' + key)

    header.write(f'#define CHOICE {len(entries)}\n')
    choices = [line[1:] for line in sections['BRIGGS_MATT_3'] if line.startswith('*')]
    if len(choices) != 2:
        raise ValueError('Expected two responses to Briggs')
    for option in range(2):
        page('MATT', 'MATT STUVYSUNT', choices, CHOICE_KEYS, option)
    header.write(f'#define ACCEPT {len(entries)}\n')
    speech('BRIGGS_BRIGGS_4', final='Auftrag starten')
    header.write(f'#define DECLINE {len(entries)}\n')
    speech('BRIGGS_BRIGGS_5')

    stills = []
    for name, heading, keys in [('intro_hint', '', 'A/B/START Zum Titel'),
                                ('roll_hint', '', 'A Schneller  START/B Zum Titel'),
                                ('end_card', 'Der Clou!', 'A/B/START Zum Titel')]:
        pixels = draw(font, heading, NOTICES, keys, cinema=True)
        stills.append(emit_page(header, name, pixels, 'NONE', patterns))
    header.write('static const Page stills[] = {\n')
    header.writelines(entry for entry, _ in stills)
    header.write('};\n')

    # Share repeated glyphs, headings and key legends across the opening.
    # Each global tile is four pairs of scanlines, expanded in DMA batches.
    pairs = {}
    write_array(header, 'panel_patterns', [pairs.setdefault(tile[i:i+16], len(pairs))
                                         for tile in patterns for i in range(0, 64, 16)])
    write_array(header, 'panel_pairs', [(a << 12) | (b << 8) | (c << 4) | d for pair in pairs
                                        for a, b, c, d in zip(*[iter(pair)] * 4)])
    header.write(f'#define MENU_TILES {max(size for _, size in entries[:len(menu)])}\n')
    largest = max(size for _, size in entries[len(menu):])
    header.write(f'#define PANEL_TILES {largest}\n')
    header.write('static const Page pages[] = {\n')
    header.writelines(entry for entry, _ in entries)
    header.write('};\n')
    header.write('static const struct { u16 first, end; const char *key; } openingVoices[] = {\n')
    for first, end, key in voices:
        header.write(f'    {{{first}, {end}, "{key}"}},\n')
    header.write('};\n')
    print(f'{len(entries)} dialogue panels, max {largest} tiles ({largest * 32} bytes)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    with parser.parse_args().output.open('w', encoding='ascii') as out:
        generate(out)
