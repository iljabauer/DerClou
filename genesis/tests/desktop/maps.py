#!/usr/bin/env python3
"""Compare German Profi raster, object, network and patrol data to check-investigate."""
import argparse
from collections import Counter, defaultdict
import os
from pathlib import Path
import subprocess

import compare as pc


def expected(rows):
    # grdDraw uses half resolution: (rawX/2+4, rawY/2). The pin center
    # is (rawX+12, rawY), so +4 horizontal pixels after doubling. The
    # discarded odd pixel cannot change a tile boundary.
    cells = defaultdict(int)
    for kind, *args in rows:
        if kind == 'start':
            _, x, y = args
        elif kind == 'go':
            end_x, end_y = args
            assert x == end_x or y == end_y
            a, b = (x * 2 + 4) // 8, y // 4
            c, d = (end_x * 2 + 4) // 8, end_y // 4
            while (a, b) != (c, d):
                dx = (c > a) - (c < a)
                dy = (d > b) - (d < b)
                cells[a, b] |= 1 if dx < 0 else 2 if dx else 4 if dy < 0 else 8
                a, b = a + dx, b + dy
                cells[a, b] |= 2 if dx < 0 else 1 if dx else 8 if dy < 0 else 4
            x, y = end_x, end_y
    return cells


def floors(lines):
    result = {}
    for line in lines:
        kind, *args = line.split()
        if kind == 'floor':
            area, = args
            assert area not in result
            result[area] = []
        else:
            result[area].append((kind, *map(int, args)))
    return result


def compare(desktop, host):
    reference, port = floors(desktop), floors(host)
    assert len(reference) == 38 and reference.keys() == port.keys()
    counts = Counter()
    for area, rows in reference.items():
        counts.update(r[0] for r in rows)
        actual = port[area]
        # SDL draws walls first. The object menu and its contents preserve
        # relation order. Keep network direction, including alarmed switches.
        assert sorted(r for r in rows if r[0] == 'visible') == sorted(
            r for r in actual if r[0] == 'visible'), area
        fields = {'object', 'loot', 'link'}
        assert [r for r in rows if r[0] in fields] == [r for r in actual if r[0] in fields], area
        cells = {}
        for kind, *args in actual:
            if kind == 'cell':
                x, y, mask = args
                assert cells.setdefault((x, y), mask) == mask, (area, x, y)
        assert expected(rows) == cells, area
        counts['tiles'] += len(cells)
    assert (counts['start'], counts['go']) == (33, 1031)
    print('Profi SDL maps: 38 floors match:', dict(counts))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reuse', action='store_true', help='reuse the built SDL executable')
    parser.add_argument('--host', type=Path, default=pc.BUILD.parent / 'check-investigate')
    args = parser.parse_args()
    pc.BUILD /= 'maps'
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    if not args.reuse:
        pc.build(pc.HERE / 'maps.c')
    env = dict(os.environ, HOME=str(pc.BUILD), TMPDIR=str(pc.BUILD), XDG_DATA_HOME=str(pc.BUILD),
               DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software')
    log = pc.BUILD / 'desktop.log'
    with log.open('wb') as out:
        subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=out,
                       stderr=subprocess.STDOUT, timeout=60, check=True)
    rows = [s[4:] for s in log.read_text(errors='replace').splitlines() if s.startswith('MAP ')]
    assert rows[-1] == 'done', log
    compare(rows[:-1], subprocess.check_output([args.host, '--trace'], text=True).splitlines())
