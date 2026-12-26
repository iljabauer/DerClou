#!/usr/bin/env python3
"""Sprite and pixel checks for the GX routes in spot_ui.py."""
import struct

import cartridge as gx
import crown
from longplay import Finale, taps, world_offset

RED, GOLD, WHITE = 0xea28, 0xee64, 0xef7d
TATE_STATIC = [(237, 2, 23), (293, 2, 23)]
TATE_HIT = [(132, 142, 39), *TATE_STATIC]
TUSSAUD_STATIC = [(180, -10, 39), (231, -7, 39), (118, 88, 23), (175, 89, 23), (243, 89, 23)]
TUSSAUD_ON = [(95, 17, 23), *TUSSAUD_STATIC]


def snapshot(game, name, tick, boxes, danger=True):
    """Check SGDK's linked SAT cache, then the actual visible RGB565 pixels."""
    frame = game.screen()
    pixels = memoryview(frame).cast('H')
    actual = game.ticks()
    gx.check(actual == tick, f'{name}: tick {actual}, expected {tick}')
    font, = crown.addresses(gx.SYMBOLS, 'font')
    base = struct.unpack_from('=H', game.ram, font & 65535)[0]
    gx.check(base + 128 + 96 <= 1536, 'overlap with reserved VRAM')
    sat, = crown.addresses(gx.SYMBOLS, 'vdpSpriteCache')
    data = crown.ram(game, sat & 65535, 64*8)
    lines, widths = [0]*224, [0]*224
    seen, actors, lamps = set(), [], []
    link = 0
    while True:
        gx.check(link < 64 and link not in seen, 'invalid sprite chain')
        seen.add(link)
        y, size, link, attr, x = struct.unpack_from('>HBBHH', data, 8*link)
        x, y = x-128, y-128
        w, h = 1 + (size >> 2), 1 + (size & 3)
        tile = (attr & 2047) - (base - 48)
        gx.check(w <= 4 and attr >> 13 == 1 and -12 <= tile and tile + w*h <= 35,
                 f'{name}: unexpected sprite {attr:#x}/{size}')
        for r in range(max(y, 0), y+8*h):
            lines[r] += 1
            widths[r] += 8*w
        if tile >= 0:
            lamps.append((x, y, w, h, tile))
        elif not lamps:
            actors.append((x, y, 8*w, 8*h))
        if not link:
            break
    gx.check(max(lines) <= 20 and max(widths) <= 320, f'{name}: H40 overflow')
    expected, ink = [], {}
    for left, top, side in boxes:
        tile = {7: 0, 23: 1, 39: 10}[side]
        for y in range(top, top+side, 24):
            for x in range(left, left+side, 24):
                w = min(3, (left+side+7-x)//8)
                h = min(3, (top+side+7-y)//8)
                if x < 320 and y < 160 and x+8*w > 0 and y+8*h > 0:
                    expected.append((x, y, w, h, tile))
                tile += w*h
        for v in range(side):
            for u in range(side):
                x, y = left+u, top+v
                if not (0 <= x < 320 and 0 <= y < 160):
                    continue
                if any(a <= x < a+w and b <= y < b+h for a, b, w, h in actors):
                    continue
                edge = min(u, v, side-1-u, side-1-v)
                if danger and not edge:
                    ink.setdefault((x, y), RED)
                elif danger and (edge == 1 or (u+2*v) % 4 == 0):
                    ink.setdefault((x, y), GOLD)
                elif not danger and ((u+v) % 4 != 3 if not edge else (u+2*v) % 8 == 0):
                    ink.setdefault((x, y), WHITE)
    gx.check(lamps == expected, f'{name}: {lamps} vs {expected}')
    for (x, y), color in ink.items():
        gx.check(pixels[y*320+x] == color, f'{name}: beam pixel {x},{y}')
    gx.check(not boxes or ink, f'{name}: no visible pixels')
    if danger:
        gx.check(RED not in pixels[160*320:], f'{name}: red leaked into panel')
    print(f'{game.hz} Hz {name} tick {tick}: {len(ink)} visible pixels, '
          f'{len(lamps)} beam pieces, SAT {len(seen)}, peak line {max(lines)} / {max(widths)}px')
    return pixels


def tate(game):
    snapshot(game, 'Tate car', 0, [(149, 2, 23), (205, 2, 23)])
    taps(game, 'L44D7LDLD2L14', wait=14)
    snapshot(game, 'Tate contact', 70, TATE_HIT)
    taps(game, 'CDRA')
    snapshot(game, 'Tate wait', 85, [(85, 142, 39), *TATE_STATIC])
    game.tap('b', wait=180)
    snapshot(game, 'Tate undo', 70, TATE_HIT)
    taps(game, 'CDLZUA')  # one six-tick wait, as in the SDL plan


def tussaud(game):
    taps(game, 'R6U3RUR11U37A', wait=14)
    snapshot(game, 'Tussaud open', 83, [(35, 17, 23), *TUSSAUD_STATIC])
    game.tap('a', wait=90)
    off = snapshot(game, 'Tussaud off', 197, [])
    for x, y, side in TUSSAUD_STATIC[2:]:
        gx.check(RED not in off[y*320+x:y*320+x+side], 'stale outline after switch')
    game.tap('a', wait=90)
    snapshot(game, 'Tussaud restored', 311, TUSSAUD_ON)
    taps(game, 'CDRA')  # Matt waits 15 ticks
    taps(game, 'CACDR3ZD10LA')  # Justin waits 149 ticks, then walks into the unlit square
    game.frames(65)
    gx.check(game.ticks() == 149, 'Justin wait')
    taps(game, 'L2U3LUR29U8RU17', wait=14)
    gx.check(game.ticks() == 211, 'Justin preview')
    game.tap('c', 'a', wait=180)  # return to Matt


def tower(game):
    gx.enter(game, crown.SOUTHAMPTON)
    plan = Finale(game, world_offset(gx.SYMBOLS), False)
    static = [(304, -36, 39), (228, 36, 23), (110, 47, 23)]
    snapshot(game, 'Tower car', 0, [*static, (48, 50, 7)], False)
    plan.wait(18)
    snapshot(game, 'Tower wait', 18, [*static, (48, 34, 7)], False)
    plan.wait(477)
    plan.route('L11U4R116U32R15U8R16U35A', 756)
    snapshot(game, 'Tower upstairs', 756, [(40, 150, 39), (146, 13, 39), (184, 53, 23),
                                           (129, 141, 39), (288, 101, 23), (74, 47, 23)], False)
