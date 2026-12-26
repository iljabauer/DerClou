#!/usr/bin/env python3
"""Compare German Profi SDL pursuits and investigations with the cartridge resolver."""
import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from difflib import unified_diff
import json
import os
from pathlib import Path
import shlex
import subprocess

import compare as pc

CASES = ('normal', 'dismiss', 'natural', 'd35', 'history', 'forgotten', 'sailor0', 'flight',
         'patrol', 'fast', 'surrounded', 'jaguar', 'cadillac', 'seized', 'deadlock', 'missed',
         'lowMiss', 'hot', 'tie', 'confessed', 'maxconfess', 'silent', 'fled', 'matt', 'mask',
         'r240', 'r241', 'all', 'traitor')
REGISTER = {'actors': [
    {'id': 9801, 'actions': [[1, 23, 2], [1, 5, 4], [5, 45, 20032, 9510], [1, 32, 4],
                             [1, 5, 2], [5, 30, 20039, 9510], [6, 9, 20039, 9602],
                             [1, 5, 1], [1, 37, 8], [1, 23, 1]]},
    {'id': 9840, 'actions': [[2, 214]]}]}


def build():
    pc.build(pc.HERE / 'd7.c')
    src = pc.ROOT / 'genesis/src'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    *shlex.split(os.environ.get('HOST_CFLAGS', '')), '-UNDEBUG',
                    '-I', src, '-I', pc.ROOT / 'build/genesis/project/inc',
                    src / 'buildings.c', src / 'market.c', src / 'police.c', pc.HERE / 'd7_host.c',
                    '-o', 'portable'], cwd=pc.BUILD, env=dict(os.environ, TMPDIR=str(pc.BUILD)),
                   check=True)


def compare_job(directory, number, rows):
    """Send only the SDL inputs to policeResolve. Compare the output in execution order."""
    data = defaultdict(list)
    expected = []
    for i, row in enumerate(rows):
        tag, *fields = row.split()
        if tag == 'say':
            data[tag].append(fields[0])
            continue
        if tag in ('message', 'pass'):
            continue
        data[tag].append(tuple(map(int, fields)))
        if tag == 'clock':
            # AddVTime draws two resident IDs before returning to the inquiry.
            moves = []
            for move in (rows[i + 1], rows[i + 2]):
                kind, lo, hi, who = move.split()
                assert (kind, lo, hi) == ('draw', '9802', '9859'), move
                moves.append(who)
            expected.append(' '.join([row, *moves]))
        elif tag in ('escape', 'chase', 'trail', 'person', 'car', 'result'):
            expected.append(row)

    job, = data['job']
    assert job[0] == 508999 + number and [a[0] for a in data['actor']] == [9801, 9840]
    stream = [job, *data['actor'], *data['draw']]
    inputs = '\n'.join(' '.join(map(str, fields)) for fields in stream) + '\n'
    name = f'{directory.name}, job {number}'
    result = subprocess.run([pc.BUILD / 'portable'], cwd=directory, input=inputs, text=True,
                            capture_output=True, timeout=15)
    if result.returncode:
        raise RuntimeError(f'{name}: see {directory}/desktop.log\n{result.stderr}')
    diff = list(unified_diff(expected, result.stdout.splitlines(), 'SDL', 'policeResolve', lineterm=''))
    if diff:
        raise ValueError(f'{name}\n' + '\n'.join(diff))

    # SDL displays one sheet per nonzero trail. Its bars wrap to bytes;
    # recognition in the saved person record saturates instead.
    trails = {who: values for who, *values in data['trail']}
    remaining = {(who, k) for who, values in trails.items() for k, v in enumerate(values) if v}
    totals = defaultdict(int)
    for who, k, shown in data['sheet']:
        remaining.remove((who, k))
        totals[who] += trails[who][k]
        assert shown == (totals[who] // 3) % 256, name
    assert not remaining, name
    for who, _, recognition, *_ in data['person']:
        assert recognition == min(255, totals[who] // 3), name
    return data


def run(case):
    directory = pc.BUILD / case
    directory.mkdir(exist_ok=True)
    shop = json.loads(pc.REFERENCE.read_text())['jobs'][0]
    assert shop['building'] == 509001
    if case == 'surrounded':
        shop['actors'][0]['actions'].append([2, 2400])
    (directory / 'one.pln').write_text(pc.plan(REGISTER))
    (directory / 'two.pln').write_text(pc.plan(shop))
    env = dict(os.environ, HOME=str(directory), XDG_DATA_HOME=str(directory), TMPDIR=str(directory),
               DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', D7=case)
    log = directory / 'desktop.log'
    with log.open('wb') as out:
        result = subprocess.run([pc.BUILD / 'play'], cwd=directory, env=env, stdout=out,
                                stderr=subprocess.STDOUT, timeout=60)
    lines = log.read_text(encoding='cp437').splitlines()
    count = 1 if case == 'sailor0' else 2
    trace = defaultdict(list)
    for line in lines:
        if line.startswith('D7 '):
            _, number, row = line.split(' ', 2)
            trace[int(number)].append(row)
    if result.returncode or trace[count][-1:] != ['pass']:
        raise RuntimeError(f'{case}: see {log}\n' + '\n'.join(lines[-10:]))
    jobs = [compare_job(directory, n, trace[n]) for n in range(1, count + 1)]
    first = jobs[0]
    assert first['play'] == [(215, 190)] and first['sailor'] == [(count - 1,)], case
    if count == 2:
        second = jobs[1]
        finish = {'surrounded': (2199, 318), 'flight': (106, 190)}.get(case, (173, 318))
        assert second['play'] == [finish], case
        if case != 'forgotten':
            assert [p[2] for p in first['person']] == [a[1] for a in second['actor']], case
        if case not in ('forgotten', 'hot'):
            assert first['car'][0][1] == second['car'][0][0], case
    return jobs


def coverage(routes):
    """Keep the intended SDL branches exercised even if both implementations change."""
    shop = {case: jobs[1] for case, jobs in routes.items() if len(jobs) == 2}
    assert routes['normal'] == routes['dismiss']
    assert routes['history'][0] == routes['forgotten'][0]
    assert routes['history'][0]['flight'] == [(214,)] and shop['flight']['flight'] == [(105,)]
    for case, recognition in [('normal', [22, 5]), ('d35', [23, 6]),
                              ('history', [23, 8]), ('forgotten', [21, 6])]:
        assert [p[2] for p in shop[case]['person']] == recognition, case
    assert shop['history']['car'] == [(90, 90, 1, 0, 112, 4)]
    assert shop['forgotten']['car'] == [(50, 90, 0, 0, 61, 0)]
    for case in ('patrol', 'fast', 'surrounded', 'jaguar', 'cadillac'):
        assert shop[case]['patrol'] == [(90,), (93,), (96,), (99,)], case
        assert bool(shop[case]['trail']) == (case in ('jaguar', 'cadillac')), case
    assert not shop['surrounded']['chase'] and shop['surrounded']['escape'][0][-1] == 0
    assert shop['jaguar']['car'][0][3] and shop['cadillac']['check'][0][0] == 24
    assert shop['missed']['car'][0][1] == 255 and shop['lowMiss']['car'][0][1] == 240
    assert shop['tie']['check'] == [(57, 0)] and shop['hot']['car'][0][4] == 255
    assert shop['r240']['person'][1][2] == 240 and 'ARREST_HIM' not in shop['r240']['say']
    assert shop['r241']['person'][1][2] == 241 and 'ARREST_HIM' in shop['r241']['say']
    assert all(shop['all']['trail'][1][1:])
    assert shop['mask']['trail'][1][-1] == shop['confessed']['trail'][1][-1] * 2 // 3
    assert shop['traitor']['result'][0][2] == 9840
    for case, key in [('fled', 'ESCAPED'), ('silent', 'ER_GESTEHT_NICHT'), ('matt', 'ER_GESTEHT_NICHT'),
                      ('maxconfess', 'ER_GESTEHT'), ('traitor', 'ARRESTED'), ('seized', 'CAR_FOUND'),
                      ('deadlock', 'DEADLOCK')]:
        assert key in shop[case]['say'], case


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=pc.ROOT / 'build/genesis/d7-police')
    parser.add_argument('-j', type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    pc.BUILD = args.build.resolve()
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    build()
    with ThreadPoolExecutor(max_workers=args.j) as pool:
        routes = dict(zip(CASES, pool.map(run, CASES)))
    coverage(routes)
    jobs = [job for route in routes.values() for job in route]
    people, sheets, draws, clocks = (sum(len(job[tag]) for job in jobs)
                                     for tag in ('person', 'sheet', 'draw', 'clock'))
    print(f'D-7 German Profi SDL: {len(routes)} routes, {len(jobs)} results, {people} people, '
          f'{sheets} sheets, {draws} ordered draws including {2 * clocks} residents in {clocks} advances.')


if __name__ == '__main__':
    main()
