#!/usr/bin/env python3
"""Compile SDL landscape geometry and switchable pixel collision to buildings_data.h."""

import argparse
import re
import struct
from functools import lru_cache
from pathlib import Path

from convert_art import DATA, read_ilbm


def records(name, kind):
    raw = (DATA / 'DATA' / name).read_bytes()
    result = {}
    pos = 0
    while pos < len(raw):
        number, tag, size = struct.unpack_from('<III', raw, pos)
        pos += 12
        if pos + size > len(raw):
            raise ValueError(f'Bad record {number} in {name}')
        if tag == kind:
            # dbNewObject appends; dbGetObject takes the first matching ID.
            result.setdefault(number, raw[pos:pos + size])
        pos += size
    return result


def relations(name):
    # LoadRelations / SetP: insert at head, a repeated pair updates the value.
    text = (DATA / 'DATA' / name).read_text('ascii').strip('\x1a\n')
    tables = {}
    for section in text.split('RTAB')[1:]:
        key, *data = map(int, section.split())
        if len(data) % 3:
            raise ValueError(f'Incomplete relation {key} in {name}')
        pairs = {}
        for a, b, p in zip(*[iter(data)] * 3):
            if p != -1 or (a, b) not in pairs:
                pairs[a, b] = p
        tables[key] = [(a, b, p) for (a, b), p in reversed(pairs.items())]
    return tables


def layer(kind):
    # access.c and lsBuildScrollWindow (including Profidisk).
    if kind in (9201, 9202, 9207, 9250):
        return 4
    if kind in (9208, 9209, 9253, 9261, 9284, 9285, 9292, 9306) or 290 <= kind <= 295:
        return 0
    if kind in (9262, 9268, 9233, 9236, 9237):
        return 2
    if kind == 9281 or 9293 <= kind <= 9300:
        return 3
    return 1


def object_data(number, raw, items):
    x, y, visible, chained, state, kind = struct.unpack('<2xHH5xBBII', raw)
    state &= 65535
    if not visible or x >= 640 or y >= 256 or state > 127:
        raise ValueError(f'Unexpected placement/status for {number}')
    # landscap.c: lsPatchObjects, lsCalcExactSize (paintings use both bits).
    if kind == 9233:
        state |= 16
    if kind in (9214, 9224, 9260, 9273, 9306):
        state |= 4
    if kind in (9253, 9223, 9268, 9261, 9307):
        state &= ~16
    if number == 440221:
        state |= 64
    category, frame, *boxes, size, _ = struct.unpack('<10HBB', items[kind])
    if kind == 9234:
        frame = 16
    box = boxes[4:] if state & (3 if kind in (9206, 9265) else 1) else boxes[:4]
    item = (kind, size, frame, category, layer(kind), *box)
    return number, x, y, state, chained, item


@lru_cache(None)
def sheet(name):
    # SDL zero-fills the 320-wide scratch surface before blitting the ILBM.
    image = read_ilbm(name, indexed=True)
    return [bytes(row).ljust(320, b'\0') for row in image] + [bytes(320)] * (200 - len(image))


def sprite(name, size, frame):
    # lsBlitOneObject uses 288 for counting 16/48px frames but a 320 stride.
    y, x = divmod(frame, (320 if size == 32 else 288) // size)
    return [row[x * size:(x + 1) * size] for row in sheet(name)[y * size:(y + 1) * size]]


def stamp(cells, x, y, image):
    for j, row in enumerate(image, y):
        if j >= 256:
            break
        for i, pixel in enumerate(row, x):
            if pixel and 0 <= i < 640 and j >= 0:
                index = j // 32 * 20 + i // 32
                if index not in cells:
                    cells[index] = bytearray(1024)
                cells[index][j % 32 * 32 + i % 32] = pixel


def stamp_object(cells, sheets, obj, state):
    # hardware.c: lsShowOneObject redraws the alarm icon after each frame,
    # including the open container drawn by lsFastRefresh.
    _, x, y, _, chained, item = obj
    _, size, frame, _, _, dx, dy, w, h = item
    stamp(cells, x, y, sprite(sheets[size], size, frame + (state & 3)))
    if chained & 1:  # lsSetAlarmPict, C division truncates toward zero.
        stamp(cells, x + dx + int((w - 6) / 2) - 1, y + dy + int((h - 7) / 2) + 2,
              sprite(sheets[16], 16, 24))


def intern(table, key):
    return table.setdefault(key, len(table))


class Collision:
    """A 20x8 grid of shared 32px masks. A switch node selects one of two
    masks (or further switches for overlapping doors) by local object index.
    Share 16px quadrants and 8px bitmaps across all floors and states.
    """
    def __init__(self):
        self.grid = []
        self.switches = {}
        self.blocks = {}
        self.quads = {}
        self.bits = {}

    def encode(self, pixels, overlays):
        if overlays:
            index, opened, image = overlays[0]
            painted = bytes(b or a for a, b in zip(pixels, image))
            a = self.encode(pixels, overlays[1:])
            b = self.encode(painted, overlays[1:])
            if a == b:
                return a
            key = (index, a, b) if opened else (index, b, a)
            return 0x8000 | intern(self.switches, key)
        # LS_COLLIS_COLOR_0..3, bit zero is the leftmost pixel.
        quads = []
        for corner in (0, 16, 512, 528):
            tiles = []
            for offset in (0, 8, 256, 264):
                start = corner + offset
                rows = tuple(sum((pixels[i + x] in (0, 1, 64, 65)) << x for x in range(8))
                             for i in range(start, start + 256, 32))
                tiles.append(intern(self.bits, rows))
            quads.append(intern(self.quads, tuple(tiles)))
        return intern(self.blocks, tuple(quads))

    def add_floor(self, cells, objects, sheets, openable):
        base = {i: bytearray(1024) if c & 32 else bytearray(b''.join(sprite(sheets[0], 32, c & 15)))
                for i, c in enumerate(cells)}
        overlays = [[] for _ in cells]
        for index, obj in enumerate(objects):
            _, x, y, state, _, item = obj
            kind, priority = item[0], item[4]
            if kind == 9261:  # Item_Sockel is not drawn.
                continue
            cells[y // 32 * 20 + x // 32] |= 128 | (64 if kind == 9264 else 0)
            door = priority == 4
            target = {} if door else base
            stamp_object(target, sheets, obj, state)
            # lsFastRefresh restores the background for doors. Other opened
            # containers overpaint their closed image with transparency.
            if not door:
                if kind not in openable or state & 2 or kind == 9306:
                    continue
                target = {}
                stamp_object(target, sheets, obj, state | 2)
            for cell, pixels in target.items():
                overlays[cell].append((index, not door, pixels))
        self.grid.append([self.encode(base[i], layers) for i, layers in enumerate(overlays)])


def emit(out, ctype, name, rows, columns=0):
    suffix = f'[{columns}]' if columns else ''
    out.write(f'static const {ctype} {name}[]{suffix} = {{\n')
    for row in rows:
        out.write('    {' + ','.join(str(v) for v in row) + '},\n')
    out.write('};\n')


def load_spots(name, ids, controllers, spots, points):
    # lsLoadSpots preserves duplicates. lsGetAreaForSpot's second switch
    # replaces the first in Profi, including its default (no contact).
    contact = {520: 508101, 530: 508102, 540: 508103, 560: 508105, 580: 508107,
               600: 508109, 610: 508110, 620: 508111, 640: 508113, 650: 508114,
               660: 508115, 670: 508116}
    path = DATA / 'DATA' / (name + '.SPO')
    stream = iter(map(int, path.read_text('ascii').strip('\x1a\n').split()))
    first, count = len(spots), next(stream)
    if not 0 <= count <= 16:
        raise ValueError(f'Bad spot count in {path}')
    for _ in range(count):
        size, speed, ctrl, n = [next(stream) for _ in range(4)]
        if size not in (16, 32, 48) or not 1 <= speed < 256 or not 0 <= n < 128:
            raise ValueError(f'Invalid spot dimensions in {path}')
        # Five stale Tate paths have no controller. Tower's 420125 is a
        # wall (visible, never switched). Natural Museum has an empty path.
        floor, item = controllers.get(ctrl, (255, None))
        if not (item == 9213 or (ctrl == 420125 and item == 9208) or
                (name == 'TATEETA' and ctrl == 486257 and item is None)):
            raise ValueError(f'Invalid spot controller {ctrl} in {path}')
        area = contact.get(ctrl // 1000)
        if area and (floor == 255 or ids[floor] != area):
            raise ValueError(f'Contact area mismatch for {ctrl}')
        spots.append((ctrl, len(points), floor, int(bool(area)), size, speed, n))
        for _ in range(n):
            x, y = next(stream) - 9, next(stream) + 19  # LS_PC_CORRECT_X/Y
            if not (0 <= x < 640 and 0 <= y < 256):
                raise ValueError(f'Invalid spot position in {path}')
            points.append((x, y))
    if next(stream, None) is not None or len(points) > 65535 or len(spots) > 255:
        raise ValueError(f'Unexpected spot data in {path}')
    return first, count


def generate(folder):
    # Use the same ID-to-file mapping as the desktop, not directory order.
    header = (DATA.parent / 'src/data/tcdata.h').read_text('utf-8')
    names = {int(n): s.upper() for s, n in re.findall(r'#define LSArea_(\w+) (\d+)L', header)}
    catalog = (DATA / 'TEXTS/COLL.LST').read_text('ascii')
    images = {int(n): s.upper() for n, s in re.findall(r'^(\d+),([^,]+),', catalog, re.M)}
    items = records('TCMAIN.DAT', 9905)
    openable = {a for a, tool, _ in relations('TCMAIN.REL')[14] if tool == 9501}
    areas = records('TCBUILD.DAT', 509992)
    layout = relations('TCBUILD.REL')
    starts = {a: b for a, b, _ in layout[500001]}
    defs, floors, objects, rooms, links, cells = [], [], [], [], [], []
    spots, points = [], []
    kinds = {}
    masks = Collision()
    for number, data in sorted(records('TCBUILD.DAT', 509990).items()):
        location, police, guard, _, rate, _, value, route, length, radio, volume, strength, cx, cy, disk = \
            struct.unpack('<IHHBBB I HBBBB HHB', data)
        ids = sorted(b for a, b, _ in layout[500002] if a == number)
        ids.remove(starts[number])
        ids.insert(0, starts[number])
        defs.append((number, value, cx, cy, police, guard, len(floors), len(ids), location,
                     route, length, rate, strength, volume, radio, disk))
        global_rel = relations(names[ids[0]][:-1] + '.GRE')
        controllers = {}
        for floor_index, area in enumerate(ids):
            name = names[area]
            small, medium, large, floor, base, dark, *starts_xy = struct.unpack('<3H6xH6xIB12H', areas[area])
            rel = relations(name + '.REL')
            raw = records(name + '.DAT', 9913)
            raw_rooms = records(name + '.DAT', 509993)
            # Some .DAT files contain deleted objects. Use only consistsOf.
            local = [object_data(n, raw[n], items) for a, n, _ in rel[base + 3] if a == area]
            local.sort(key=lambda o: (o[5][4], o[2], -o[1]))
            first_object, first_room, first_link = len(objects), len(rooms), len(links)
            active = set()
            for n, x, y, state, chained, item in local:
                active.add(n)
                controllers[n] = floor_index, item[0]
                objects.append((n - base, x, y, intern(kinds, item), state, chained))
            for a, n, _ in rel[base + 10]:
                if a == area:
                    x, y, w, h = struct.unpack('<hhHH', raw_rooms[n])
                    rooms.append((n - base, max(x, 0), max(y, 0), w, h))
            for kind in (2, 3):
                for n, _, value in global_rel.get(kind, []):
                    if n in active:
                        links.append((value if kind == 3 else n, 0 if kind == 3 else value, n - base, kind))
            for kind in range(4, 8):
                for n, target, param in rel[base + kind]:
                    if n not in active or (target >= 10000 and target not in active):
                        raise ValueError(f'Dangling relation in {name}: {n} -> {target}')
                    links.append((target, max(param, 0), n - base, kind))
            guards = sum(1 << (n - 508500) for a, n, dest in layout[500003] if a == number and dest == area)
            coords = []
            for values, offsets in ((starts_xy[:6], (9, 5)), (starts_xy[6:], (-18, -7))):
                adjusted = [v + offsets[i >= 4] if v else 0 for i, v in enumerate(values)]
                coords.append('{' + ','.join(map(str, adjusted)) + '}')
            floors.append((area, base, first_object, len(local), first_link, len(links) - first_link,
                           first_room, len(rooms) - first_room, len(floors), dark, guards,
                           small, medium, large, floor, *coords))
            grid = bytearray((DATA / 'DATA' / (name + '.LFD')).read_bytes())
            if len(grid) != 160:
                raise ValueError(f'Wrong floor size for {name}')
            sheets = {0: images[floor], 16: images[small], 32: images[medium], 48: images[large]}
            masks.add_floor(grid, local, sheets, openable)
            cells.append(grid)
        defs[-1] += load_spots(names[ids[0]][:-1], ids, controllers, spots, points)

    if (len(floors) != len(areas) or len(floors) > 255 or len(kinds) > 256 or
            max(len(masks.switches), len(masks.blocks)) >= 32768 or
            max(len(objects), len(rooms), len(links), len(masks.quads), len(masks.bits)) >= 65536):
        raise ValueError('Building table coverage or index overflow')
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / 'buildings_data.h').open('w', encoding='ascii', newline='\n') as out:
        out.write('// Generated by tools/genesis/convert_buildings.py. Include in buildings.c only.\n')
        emit(out, 'BuildingDef', 'defs', defs)
        emit(out, 'BuildingSpot', 'spots', spots)
        emit(out, 'BuildingPoint', 'points', points)
        emit(out, 'BuildingFloor', 'floors', floors)
        emit(out, 'BuildingObject', 'objects', objects)
        emit(out, 'BuildingItem', 'items', kinds)
        emit(out, 'BuildingRoom', 'rooms', rooms)
        emit(out, 'BuildingLink', 'links', links)
        emit(out, 'uint8_t', 'cells', cells, 160)
        emit(out, 'uint16_t', 'grid', masks.grid, 160)
        emit(out, 'uint16_t', 'switches', masks.switches, 3)
        emit(out, 'uint16_t', 'blocks', masks.blocks, 4)
        emit(out, 'uint16_t', 'quads', masks.quads, 4)
        emit(out, 'uint8_t', 'bits', masks.bits, 8)
    print(f'Buildings: {len(defs)} jobs, {len(floors)} floors, {len(objects)} objects, '
          f'{len(rooms)} rooms, {len(links)} links, {len(masks.bits)} collision tiles, '
          f'{len(spots)} spotlights with {len(points)} positions')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    generate(parser.parse_args().folder)
