#!/usr/bin/env python3
"""Verify the shared resident fixtures with Profi SDL, or emit them for host tests."""

import argparse
import os
from pathlib import Path
import struct
import subprocess
import sys

import compare as pc


# Recorded with StdHandle(WAIT) and AddVTime. Case: name, LocationNr, start
# minute, first burglary done, advance (-1 = wait), final input, initial
# occupants, Talk order, steps. A step records the two controlled person IDs,
# day and minute, their resulting locations (-1 = absent), ordered occupants
# before menu refresh, NEW_PEOPLE and WURZEL_SEPP. L/R click, T times out.
DAY = 712897
SKIP = (9802, 9858)  # both outside London, also the inclusive Profi bounds
JUSTIN = (9840, 9845)
DAN = (9821, 9845)
LUTHMILLA = (9842, 9845)
PUB = (9845,)  # Richard Doil alone
QUIET = (SKIP, DAY, 660, (-1, -1), PUB, 0, 0)
NOON = (JUSTIN, DAY, 720, (4, 4), JUSTIN, 1, 0)

CASES = [
    ('interrupt', 4, 600, 0, -1, 'L', PUB, (9845, 9840), [QUIET, NOON]),
    ('continue', 4, 600, 0, -1, 'R', PUB, PUB, [
        QUIET, NOON, (JUSTIN, DAY, 780, (49, 4), PUB, 0, 0)]),
    ('overnight', 4, 1350, 0, -1, 'L', PUB, (9845, 9840), [
        (JUSTIN, DAY, 1410, (49, 4), PUB, 0, 0),
        (JUSTIN, DAY + 1, 30, (4, 4), JUSTIN, 1, 0)]),
    ('empty_overnight', 58, 1350, 0, -1, 'R', (), (), [
        (DAN, DAY, 1410, (58, 4), (9821,), 0, 0),
        (DAN, DAY + 1, 30, (49, 4), (), 0, 0)]),
    ('first_hour', 4, 600, 0, -1, 'R', PUB, (9845, 9840), [
        (JUSTIN, DAY, 660, (4, 4), JUSTIN, 0, 0)]),
    ('from_zero', 58, 900, 0, -1, 'L', (), (9821,), [
        (SKIP, DAY, 960, (-1, -1), (), 0, 0),
        (DAN, DAY, 1020, (58, 4), (9821,), 0, 0)]),
    ('swap', 4, 660, 0, -1, 'L', PUB, (9845, 9836), [
        (JUSTIN, DAY, 720, (4, 4), JUSTIN, 0, 0),
        ((9840, 9836), DAY, 780, (49, 4), (9836, 9845), 0, 0)]),
    ('two_arrivals', 4, 600, 0, -1, 'L', PUB, (9845, 9840, 9821), [
        QUIET, ((9821, 9840), DAY, 720, (4, 4), (9840, 9821, 9845), 1, 0)]),
    ('repeat_draw', 4, 900, 0, -1, 'L', PUB, (9845, 9840), [
        ((9840, 9840), DAY, 960, (4, 4), JUSTIN, 0, 0)]),
    ('empty_schedule', 49, 900, 0, -1, 'L', (9843, 9821), (9843, 9840, 9821), [
        ((9845, 9840), DAY, 960, (4, 49), (9840, 9843, 9821), 0, 0)]),
    ('nonresident', 49, 900, 0, -1, 'L', (9843, 9821), (9843, 9840, 9821), [
        ((9802, 9840), DAY, 960, (-1, 49), (9840, 9843, 9821), 0, 0)]),
    ('hotel_return', 48, 1320, 0, -1, 'L', (9844,), (9844,), [
        ((9844, 9845), DAY, 1380, (0, 4), (), 0, 0)]),
    ('holland_return', 0, 960, 0, -1, 'L', (9814,), (9814,), [
        ((9814, 9845), DAY, 1020, (2, 4), (), 0, 0)]),
    ('cap', 4, 1380, 0, -1, 'T', PUB, (9845, 9821), [
        *((SKIP, DAY + 1, m, (-1, -1), PUB, 0, 0) for m in range(0, 900, 60)),
        (DAN, DAY + 1, 900, (4, 4), DAN, 1, 1)]),
    ('luthmilla_before', 4, 841, 0, -1, 'L', PUB, PUB, [
        (LUTHMILLA, DAY, 901, (-1, 4), PUB, 0, 0),
        (LUTHMILLA, DAY, 961, (-1, 4), PUB, 0, 0)]),
    ('luthmilla_after', 4, 841, 1, -1, 'L', PUB, (9845, 9842), [
        (LUTHMILLA, DAY, 901, (49, 4), PUB, 0, 0),
        (LUTHMILLA, DAY, 961, (4, 4), LUTHMILLA, 1, 0)]),
    ('walrus', 49, 840, 0, -1, 'L', (9843, 9821), (9843, 9840, 9821), [
        (SKIP, DAY, 900, (-1, -1), (9843, 9821), 0, 0),
        ((9840, 9827), DAY, 960, (49, 57), (9840, 9843, 9821), 1, 0)]),
    ('police_return', 7, 960, 0, 1, '-', (9823, 9822), (9823, 9822), [
        ((9822, 9823), DAY, 961, (4, 7), (9823,), 0, 0)]),
    ('office_before', 5, 960, 0, 1, '-', (9832,), (9832,), [
        ((9832, 9845), DAY, 961, (5, 4), (9832,), 0, 0)]),
    ('office_return', 5, 960, 1, 1, '-', (9832,), (9832,), [
        ((9832, 9845), DAY, 961, (4, 4), (), 0, 0)]),
    ('zero_minutes', 4, 721, 0, 0, '-', PUB, PUB, [
        (JUSTIN, DAY, 721, (49, 4), PUB, 0, 0)]),
    ('one_lump', 4, 600, 0, 120, '-', PUB, (9845, 9840), [
        (JUSTIN, DAY, 720, (4, 4), JUSTIN, 0, 0)]),
    ('plan_commit', 4, 892, 0, 27153, '-', PUB, (9845, 9821), [
        (DAN, 712916, 685, (4, 4), DAN, 0, 0)]),
    ('dan_480', 4, 479, 0, 1, '-', PUB, PUB, [(DAN, DAY, 480, (49, 4), PUB, 0, 0)]),
    ('dan_481', 4, 480, 0, 1, '-', PUB, (9845, 9821), [(DAN, DAY, 481, (4, 4), DAN, 0, 0)]),
    ('dan_960', 4, 959, 0, 1, '-', PUB, (9845, 9821), [(DAN, DAY, 960, (4, 4), DAN, 0, 0)]),
    ('dan_961', 4, 960, 0, 1, '-', PUB, PUB, [(DAN, DAY, 961, (58, 4), PUB, 0, 0)]),
    ('justin_720', 4, 719, 0, 1, '-', PUB, (9845, 9840), [(JUSTIN, DAY, 720, (4, 4), JUSTIN, 0, 0)]),
    ('justin_721', 4, 720, 0, 1, '-', PUB, PUB, [(JUSTIN, DAY, 721, (49, 4), PUB, 0, 0)]),
]

HEADER = """// Generated from Profi SDL by residents.py; host tests only.
#ifndef B3_CASES_H
#define B3_CASES_H
#include <stdint.h>
typedef struct {
    uint16_t person[2]; // prescribed draws, inclusive IDs
    uint32_t day;
    uint16_t minute;
    int16_t at[2]; // final locations of the drawn people (-1 if absent)
    uint16_t here[4]; // occupants before menu refresh, zero terminated
    uint8_t arrival, cap; // NEW_PEOPLE, WURZEL_SEPP
} B3Step;
typedef struct {
    const char *name;
    uint32_t day;
    uint16_t minute, location, firstJob;
    int32_t advance; // -1: wait; >= 0: a single AddVTime call
    char stop; // L/R on final hour, T timeout to cap, - direct advance
    uint16_t firstStep, stepCount;
    uint16_t start[4], talk[4]; // before wait, then after menu refresh
} B3Case;
static const B3Step b3Steps[] = {"""


def write_header(path):
    path = path.resolve()
    if path.name != 'b3_cases.h' or (pc.ROOT / 'build').resolve() not in path.parents:
        raise ValueError('write b3_cases.h under build/')

    def row(*fields):
        def field(value):
            if isinstance(value, tuple):
                return '{' + ', '.join(map(str, value or (0,))) + '}'
            return str(value)
        return '    {' + ', '.join(map(field, fields)) + '},'

    steps, cases = [], []
    offset = 0
    for name, loc, minute, job, advance, stop, start, talk, records in CASES:
        if max(map(len, [start, talk, *(s[4] for s in records)])) >= 4:
            raise ValueError(f'{name}: missing room for the ID list terminator')
        cases.append(row(f'"{name}"', DAY, minute, loc, job, advance, repr(stop),
                         offset, len(records), start, talk))
        steps.append('    // ' + name)
        steps.extend(row(*step) for step in records)
        offset += len(records)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text('\n'.join([HEADER, *steps, '};', 'static const B3Case b3Cases[] = {',
                               *cases, '};', '#define B3_CASE_COUNT (sizeof b3Cases / sizeof b3Cases[0])',
                               '#endif', '']), encoding='ascii')


def check_profiles(lines):
    # Check that the offline relation reader preserves the order actually
    # returned by likes_to_beAll, including people absent from these routes.
    sys.path.insert(0, str(pc.ROOT / 'tools/genesis'))
    from convert_buildings import records, relations

    loc = {obj: struct.unpack_from('<I', raw)[0] for obj, raw in records('TCMAIN.DAT', 9903).items()}
    tables = relations('TCMAIN.REL')
    resident = {p for city, p, _ in tables[10] if city == 30}
    placed = {p: loc[obj] for p, obj, _ in tables[4] if obj in loc}
    profiles = [list(map(int, line.split()[1:])) for line in lines if line.startswith('person ')]
    if len(profiles) != 58:
        raise RuntimeError('incomplete desktop resident profiles')
    for p, actual in enumerate(profiles, 9801):
        likes = [loc[obj] for person, obj, _ in tables[6] if person == p]
        expected = [p, int(p in resident), placed.get(p, -1), *likes]
        if actual != expected:
            raise RuntimeError(f'{p}: desktop {actual}, TCMAIN {expected}')


def compare():
    pc.BUILD = pc.BUILD / 'residents'
    write_header(pc.BUILD / 'b3_cases.h')
    pc.build(pc.HERE / 'residents.c', ('-I', pc.BUILD))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(pc.BUILD),
               XDG_DATA_HOME=str(pc.BUILD), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software')
    log = pc.BUILD / 'desktop.log'
    with log.open('wb') as out:
        result = subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=out,
                                stderr=subprocess.STDOUT, timeout=60)
    lines = log.read_text(errors='replace').splitlines()
    summary = [line for line in lines if line.startswith('Residents: ')]
    if result.returncode or len(summary) != 1:
        raise RuntimeError(f'see {log}\n' + '\n'.join(lines[-10:]))
    check_profiles(lines)
    print(summary[0])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--header', type=Path, help='only write build/.../b3_cases.h (no SDL needed)')
    args = parser.parse_args()
    if args.header:
        write_header(args.header)
    else:
        compare()
