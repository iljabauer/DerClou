#!/usr/bin/env python3
"""Check the German intro and Victoria Station in Genesis Plus GX, audio discarded.

Run python3 -B genesis/tests/subtitles.py --hz 60 and repeat with --hz 50.
Uses the local core, patched ROM and matching SGDK symbols from cartridge.py.
"""

import argparse
from itertools import islice
from pathlib import Path
import struct
import sys
import textwrap
from typing import NamedTuple

import cartridge as gx
from cartridge import check
from crown import addresses
from longplay import console

sys.path.insert(0, str(gx.TESTS.parents[1] / 'tools/genesis'))
try:
    from convert_art import DATA, read_ilbm
    from convert_dialogue import story
    from convert_intro import frames, tiles, unpack_tile
    from convert_story import SHOP, glyphs, sections
finally:
    sys.path.pop(0)


# Anim_Play, src/intro/intro.c: first two reels take 9*60 + 67*17 ticks.
# The priest's "...bla...bla" is a second caption within INTRO_22. INTRO_11
# plays continuously across three captions, including both later CD markers.
# Minimum bright holds in animation frames (7/60 s each, shortest 1.4 s).
REELS = (
    ('AN3_11', 196, '02 03', (25, 52)),
    ('AN4_11', 500, '22a 22b 07 23 08 13 18 09 14 19 15 20 10 16 04 11a 11b 11c',
     (43, 16, 12, 19, 12, 30, 19, 12, 16, 14, 22, 23, 12, 20, 41, 12, 16, 25)),
    ('AN5_11', 180, '17 21 05 12 06', (30, 13, 40, 14, 21)),
)


class Caption(NamedTuple):
    key: str
    start: int  # sixtieths of a second from the beginning of the intro
    minimum: int  # animation frames
    mask: bytes


def inventory(rom, symbols):
    # Check every desktop WAV key, including the three omitted by the older
    # compressed cartridge. No sample data is needed to build the game.
    clips = {path.stem for path in (DATA / 'AUDIO').glob('*.WAV')}
    intro_keys = {'INTRO_' + key[:2] for _, _, keys, _ in REELS for key in keys.split()}
    check(len(clips) == 148 and len(intro_keys) == 22 and intro_keys <= clips,
          'unexpected German recording inventory')
    expected = clips - intro_keys
    found = set()
    image = rom.read_bytes()

    def string(address):
        check(0 < address < len(image), 'invalid narrative pointer')
        return image[address:image.index(b'\0', address)].decode('latin1')

    # NarrativeText: three aligned 68000 pointers, portrait and choice count.
    # Prison is shared by both books and lives in the first table's extras.
    for name, source, extras in (('texts', 'STORY_0D', 5 + len(SHOP)), ('book', 'STORY_1D', 0)):
        base, = addresses(symbols, name)
        story = sections(source)
        count = len(story) + extras
        if extras:
            story['THE_END_PRISON'] = sections('STORY_1D')['THE_END_PRISON']
        for i in range(count):
            key, _, text, _, choices = struct.unpack_from('>IIIBB', image, base + i * 14)
            key = string(key)
            if key.upper() not in expected or (name == 'book' and key == 'THE_END_PRISON'):
                continue
            lines = string(text).split('\n')
            check(not choices and all(0 < len(line) <= 38 for line in lines),
                  f'{key}: expected readable narrative lines')
            check(' '.join(' '.join(lines).split()) == ' '.join(glyphs(' '.join(story[key])).split()),
                  f'{key}: linked text differs from {source}')
            found.add(key.upper())
    check(found == expected, f'missing text for {sorted(expected - found)}')
    print(f'{len(clips)} WAV keys: {len(intro_keys)} intro and {len(found)} linked German story texts')


def source_captions():
    # Read the original planar animation before palette fitting or retiming.
    # Only the letters occupy source rows 174..192. Exclude dim fade frames.
    offset = 9 * 60 + 67 * 17
    captions = []
    for name, count, keys, holds in REELS:
        spans = []
        previous = None
        for number, (colors, image) in enumerate(frames(DATA / 'INTROPIX' / (name + '.ANM')), 1):
            strip = [unpack_tile(t) for t in islice(tiles(image), 21 * 40, 25 * 40)]
            pixels = b''.join(tile[y % 8 * 8:y % 8 * 8 + 8]
                              for y in range(6, 25) for tile in strip[y // 8 * 40:y // 8 * 40 + 40])
            mask = pixels.translate(bytes(min(c) >= 4 for c in colors).ljust(256, b'\0'))
            if 1 in mask and mask != previous:
                spans.append((offset + (number - 1) * 7, mask))
            previous = mask
        check(number == count and len(spans) == len(keys.split()) == len(holds),
              f'{name}: unexpected source length or caption count: {number}, {len(spans)}')
        for key, hold, (start, mask) in zip(keys.split(), holds, spans):
            captions.append(Caption('INTRO_' + key, start, hold, mask))
        offset += count * 7
    return captions


def intro(game, title, style):
    expected = source_captions()
    hz = game.hz
    # Require the high bit of each RGB component (grey >= 4/7) on black.
    # GX can deliver XRGB8888, RGB565 or 0RGB1555. Paper is nearly white.
    rgb = 0x8410 if style.paper & 0x8000 else 0x4210
    if game.pixel_size == 4:
        rgb = 0x808080

    def caption_mask(frame):
        pixels = memoryview(frame).cast('H' if game.pixel_size == 2 else 'I')
        # BG_B starts eight lines below the top of the 320x224 display.
        strip = pixels[182 * 320:201 * 320]
        mask = bytes((pixel & rgb) == rgb for pixel in strip)
        if 1 in mask:
            check(strip.tolist().count(0) == mask.count(0), 'intro: nonblack subtitle background')
        return mask

    # Capture every VBlank, including the gaps separating repeated reactions.
    game.tap('up')
    game.frames(2, 'a')
    game.frames(37 * hz - 2)
    starts = []
    lengths = []
    previous = None
    # On PAL the menu can appear one refresh before the title art settles.
    menu = title[-80 * 320 * game.pixel_size:]
    for tick in range(37 * hz, 132 * hz):
        frame = game.screen()
        if frame.endswith(menu):
            break
        mask = caption_mask(frame)
        if 1 in mask:
            if mask != previous:
                check(len(starts) < len(expected), f'extra caption at {tick / hz:.2f}s')
                cue = expected[len(starts)]
                check(mask == cue.mask, f'{cue.key}: wrong text or order at {tick / hz:.2f}s')
                # Allow reel setup and moving the start into a nearby fade.
                check(abs(tick / hz - cue.start / 60) < 1,
                      f'{cue.key}: starts at {tick / hz:.2f}s, source {cue.start / 60:.2f}s')
                starts.append(tick)
                lengths.append(0)
            lengths[-1] += 1
        previous = mask
    check(frame.endswith(menu) and tick >= 130 * hz, f'intro: expected menu after 130s, at {tick / hz:.2f}s')
    game.frames(12)
    check(game.screen() == title, 'intro: full playback did not restore title')
    check(len(starts) == len(expected), f'intro: saw {len(starts)}/{len(expected)} captions')
    for cue, length in zip(expected, lengths):
        # A PAL hold can round down by a fraction of a refresh.
        minimum = cue.minimum * 7 * hz // 60
        check(length >= minimum, f'{cue.key}: bright for {length} frames at {hz} Hz, need {minimum}')

    # Replay into a known visible caption on each spoken reel before skipping.
    for button, key in (('a', 'INTRO_02'), ('b', 'INTRO_11c'), ('start', 'INTRO_06')):
        i = next(i for i, cue in enumerate(expected) if cue.key == key)
        game.tap('up')
        game.tap('a', wait=starts[i] + lengths[i] // 2 - 2)
        check(caption_mask(game.screen()) == expected[i].mask, f'{key}: missing on replay')
        game.tap(button, wait=45)
        check(game.screen() == title, f'{key}: {button} did not restore title')
    print(f'{hz} Hz: {len(starts)} captions across 22 cues, shortest {min(lengths) / hz:.2f}s, '
          'full exit and A/B/Start skips OK')


def victoria(game, title, style):
    # Independently typeset the entire ST_30_OLD body from STORY_0D and MENU.FNT.
    source = story()['ST_30_OLD']
    lines = textwrap.wrap(' '.join(source[:-1]), width=38) + [source[-1]]
    check(len(lines) == 18 and ' '.join(lines) == ' '.join(source), 'incomplete Victoria text')
    font = read_ilbm('MENU.FNT', indexed=True)
    pages = []
    for first in range(0, len(lines), 4):
        rows = [[style.ink] * 232 for _ in range(42)]
        for line, text in enumerate(lines[first:first + 4]):
            for i, code in enumerate(text.encode('cp437')):
                row, col = divmod(code - 32, 64)
                for dy in range(9):
                    glyph = font[row * 9 + dy][col * 5:col * 5 + 5]
                    for dx, bit in enumerate(glyph):
                        if bit:
                            rows[line * 11 + dy][i * 6 + dx] = style.paper
        pages.append(rows)

    def check_page(index):
        frame = game.screen()
        pixels = memoryview(frame).cast('H' if game.pixel_size == 2 else 'I')
        for y, row in enumerate(pages[index], 160):
            check(list(pixels[y * 320 + 80:y * 320 + 312]) == row,
                  f'Victoria page {index + 1}: text differs at y={y}')
        style.footer(frame, f'Victoria page {index + 1}')

    for i in range(len(pages)):
        game.tap('start' if i % 2 else 'a', wait=26)
        check_page(i)
        if i == 0:
            game.frames(40 * game.hz)  # outlast the original narration
            check_page(i)
    game.tap('a', wait=26)
    style.selection(game.screen(), 'station choice', 80)
    for i in reversed(range(len(pages))):
        game.tap('b', wait=26)
        check_page(i)
    game.tap('b', wait=26)
    check(game.screen() == title, 'Victoria: B did not restore title')
    print(f'{game.hz} Hz: {len(pages)} Victoria pages, idle, forward, back and title OK')


def run(core, rom, symbols, hz):
    inventory(rom, symbols)
    with console(core, rom, symbols, hz) as (game, title):
        style = gx.PanelStyle(title)
        intro(game, title, style)
        victoria(game, title, style)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
