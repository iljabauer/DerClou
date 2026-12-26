#!/usr/bin/env python3
"""Write the German Profi picture cross-reference. See genesis/PICTURES.md."""

import argparse
import csv
import re
import struct
from collections import defaultdict
from pathlib import Path

import convert_london as london
import convert_streets as streets
from convert_art import DATA
from convert_buildings import relations
from convert_game import records
from convert_market import sections
from convert_portraits import portraits


def objects():
    """Resolve shared TCMAIN crops to every object and its German display name."""
    names = sections('TCMAINOD.TXT')
    enums = sections('TCMAINED.TXT')
    labels = defaultdict(list)
    cars = set()
    for number, data in sorted(records('TCMAIN.DAT')):
        if 9600 <= number <= 9648:
            kind, special, _, _, pic = struct.unpack('<HHIHH', data)
            name = enums['enum_LootNameE'][special] if special else enums['enum_LootE'][kind]
        elif 1 <= number <= 27 or 9501 <= number <= 9528 or 9801 <= number <= 9858:
            pic, = struct.unpack_from('<H', data)
            name = names[str(number)][0]
            if number <= 27:
                cars.add(pic)
        else:
            continue
        if pic:
            labels[pic].append(f'{number} {name}')
    return labels, cars


def picture_rows(pics, files, art):
    labels, cars = objects()
    faces = {pic for pic, _, _ in portraits()}
    if labels.keys() - faces - cars:
        raise ValueError(f'Unconverted object pictures: {labels.keys() - faces - cars}')
    special = {
        8: 'same crop as 141', 154: 'interior raster', 175: 'telephone',
        211: 'escape', 213: 'escape', 215: 'escape', 217: 'interruption',
        220: 'same crop as 164', 224: 'epilogue',
    }
    for pic, row in enumerate(pics[1:], 1):
        printed, coll, *rect = map(int, row)
        filename = files[coll] if coll else ''
        if pic in art:
            use = 'street/story' if pic != 227 else 'converted, unbound'
            if pic == 166 and not coll:
                filename = 'ZEITUNG (inferred)'
        elif pic in faces:
            use = 'portrait bank' if pic in labels else 'dialogue override'
            if pic in (73, 96, 119):
                use = 'unassigned cell'
        elif pic in cars:
            use = 'vehicle'
        elif pic in special:
            use = special[pic]
        elif not coll:
            use = 'empty'
        elif filename in ('BUBBLE', 'MENU'):
            use = 'adapted panel UI'
        else:
            raise ValueError(f'Unclassified PICT row {pic}: {filename}')
        layers = '+'.join(map(str, streets.INSETS.get(pic, ())))
        yield pic, printed, coll, filename, *rect, use, layers, '; '.join(labels[pic])


def location_rows(anim, art):
    names = (DATA / 'TEXTS/LOCATION.LST').read_text('cp437').splitlines()
    graph = london.scenes()
    areas = {building: area for building, area, _ in relations('TCBUILD.REL')[500001]}
    outside = {struct.unpack_from('<I', raw)[0]: n for n, raw in london.objects('TCBUILD.DAT', 509990)}
    for loc, name in enumerate(names):
        event, _, _, exits = graph.get(loc, (0, 0, 0, []))
        pic, coll = anim.get(name.replace(',', '_'), (0, 0))
        area = building = ''
        if pic:
            use = pic
        elif loc == 64:
            use = '169 prison'
        elif loc == 9:
            use = '135 facade'
        elif exits == [loc + 1] and loc + 1 in outside:
            # DoneInsideHouse: the building record names its exterior.
            building = outside[loc + 1]
            area = areas[building]
            use = '154 raster'
        elif loc == 57:
            use = 'ending handler'
        elif not event:
            use = 'no ordinary scene'
        else:
            raise ValueError(f'Unclassified location {loc}: {name}')
        poses = art[pic][1] if coll else 0
        yield loc, name, event << 18, pic, coll, poses, use, area, building


def collection_rows(files, pics, anim):
    present = {p.name for p in (DATA / 'PICTURES').iterdir() if p.is_file()}
    for index, name in files.items():
        uses = [str(i) for i, row in enumerate(pics[1:], 1) if int(row[1]) == index]
        keys = [key for key, (_, coll) in anim.items() if coll == index]
        if (uses or keys) and name not in present:
            raise ValueError(f'Missing source {name} for collection {index}')
        yield index, name, name in present, ','.join(uses), '; '.join(keys)
    for name in sorted(present - set(files.values())):
        yield '', name, True, '', ''


def script_rows(anim):
    """Index direct C calls, keeping dynamic expressions for manual review."""
    src = DATA.parent / 'src'
    function = re.compile(r'^(?:\w+ )+\**(\w+)\(')
    call = re.compile(r'\b(gfxShow|PlayAnim)\(([^,]+),')
    for path in sorted(src.rglob('*.c')):
        handler = ''
        source = path.read_text(encoding='utf8')
        # Ignore disabled redraws in cars.c without changing source line numbers.
        source = re.sub(r'/\*.*?\*/|//[^\n]*', lambda m: '\n' * m[0].count('\n'), source, flags=re.S)
        for line_no, line in enumerate(source.splitlines(), 1):
            if match := function.match(line):
                handler = match[1]
                continue
            for kind, arg in call.findall(line):
                token = arg.removeprefix('(uword)').strip('"')
                pic = ''
                coll = ''
                if kind == 'PlayAnim':
                    pic, coll = anim.get(token, ('', ''))
                elif token.isdigit():
                    pic = int(token)
                else:
                    pic = {'ORG_PICT_ID': 3, 'BIG_SHEET': 5}.get(token, '')
                yield path.relative_to(src).as_posix(), line_no, handler, kind, token, pic, coll


def generate(folder):
    pics = streets.records('PICT.LST')
    files = {i: row[1].upper() for i, row in enumerate(streets.records('COLL.LST')[1:], 1)}
    art = streets.scenes()
    anim = london.pictures()
    tables = {
        'pictures': ('row printed collection file sx sy w h x y use layers objects',
                     list(picture_rows(pics, files, art))),
        'locations': ('location name event ANIMD_pic ANIMD_collection poses use area building',
                      list(location_rows(anim, art))),
        'collections': ('index filename exists PICT_rows ANIMD_keys', list(collection_rows(files, pics, anim))),
        'scripts': ('source line handler call argument PICT ANIMD_collection', list(script_rows(anim))),
    }
    folder.mkdir(parents=True, exist_ok=True)
    for name, (columns, rows) in tables.items():
        path = folder / (name + '.tsv')
        with path.open('w', encoding='utf8', newline='') as out:
            writer = csv.writer(out, delimiter='\t', lineterminator='\n')
            writer.writerow(columns.split())
            writer.writerows(rows)
        print(f'{path}: {len(rows)} rows')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path, nargs='?', default=DATA.parent / 'build/genesis/pictures')
    generate(parser.parse_args().folder)
