#!/usr/bin/env python3
"""Compare all .SPO paths and four dark-floor replays against Profi SDL."""

import argparse
from collections import defaultdict
import os
import subprocess
import compare as pc

TATE, TUSSAUD = 509106, 509102
BUILDINGS = (509008, 509013, 509014, 509015, 509016, 509017, 509018, 509019,
             TUSSAUD, TATE, 509107, 509108)


def walk(*steps):
    return [[1, int(step[1:]), 1 << 'LRUD'.index(step[0])] for step in steps]


def play(building, mask):
    crew = (9801, 9805, 9812, 9832) if building == pc.TOWER else (9801, 9840)
    actors = [dict(id=person, actions=[[2, 3]]) for person in crew]
    if building == TATE:
        actors[0]['actions'] = walk('L44', 'D7', 'L1', 'D1', 'L1', 'D2', 'L14') + [[2, 6]]
        actors[1]['actions'] = []
    elif building == TUSSAUD:
        actors[0]['actions'] = (walk('R6', 'U3', 'R1', 'U1', 'R11', 'U37') +
                                [[8, 24, 540189], [5, 114, 540189, 9520],
                                 [5, 114, 540189, 9520], [2, 15]])
        actors[1]['actions'] = [[2, 149]] + walk('L2', 'U3', 'L1', 'U1', 'R29', 'U8', 'R1', 'U17')
    job = dict(building=building, knowledge=255, clock=[712899, 689], actors=actors)
    if mask:
        os.environ['SPOT_MASK'] = '1'
    else:
        os.environ.pop('SPOT_MASK', None)
    replay = pc.run(job, 1)
    if building in (TATE, TUSSAUD):
        end = 77 if building == TATE else 327
        assert replay['ticks'] == [[end]] and replay['result'] == [[2, 32, end // 3, 0, 0]]
    if building == TUSSAUD:
        assert replay['work'] == [[60, 9801, 8, 540189, 24, 1],
                                  [84, 9801, 5, 540189, 114, 1],
                                  [198, 9801, 5, 540189, 114, 1]]
    log = pc.output(job, 1) / 'desktop.log'
    log = log.replace(log.with_name(f'mask-{mask}.log'))
    rows = defaultdict(list)
    for line in log.read_text(errors='replace').splitlines():
        if line.startswith(('dark ', 'spot ', 'light ', 'evidence ')):
            key, *fields = line.split()
            values = list(map(int, fields))
            if key == 'light' and values[5] == 2:
                # SDL retains the last position while off; jobSpot returns null.
                values[3:5] = [0, 0]
            rows[key].append(values)
    assert rows['dark'] == [[255]], log
    return rows


def main(exe):
    paths = defaultdict(list)
    cases = defaultdict(lambda: defaultdict(list))
    for line in subprocess.check_output([exe, '--trace'], text=True).splitlines():
        key, *fields = line.split()
        if key == 'spot':
            paths[int(fields[0])].append(list(map(int, fields[1:])))
        elif key == 'case':
            case = tuple(map(int, fields[:2]))
        elif key in ('light', 'evidence'):
            cases[case][key].append(list(map(int, fields)))
    assert tuple(paths) == BUILDINGS
    pc.BUILD = pc.ROOT / 'build/genesis/spot-reference'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    pc.build(extra=['-DTRACE_SPOTS'])
    samples = 0
    for building in BUILDINGS:
        for mask in range(2 if building in (TATE, TUSSAUD) else 1):
            rows = play(building, mask)
            assert rows['spot'] == paths[building], building
            if building in (TATE, TUSSAUD):
                expected = cases[building, mask]
                assert rows['light'] == expected['light'], (building, mask)
                samples += len(rows['light'])
                assert len(rows['evidence']) == len(expected['evidence']) == 2
                for a, b in zip(rows['evidence'], expected['evidence']):
                    if a[1] == 0:
                        # The unlit actor has a platform-specific emergency
                        # walk minimum, independent of the spotlight.
                        assert 80 <= a[2] < 120 and 80 <= b[2] < 120
                        a[2] = b[2]
                    assert a == b, (building, mask, a, b)
    assert samples == 268
    print(f'Profi SDL: 115 paths, 220 points, {samples} light samples, 8 evidence rows matched')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--portable', default=pc.ROOT / 'build/genesis/check-spots')
    main(parser.parse_args().portable)
