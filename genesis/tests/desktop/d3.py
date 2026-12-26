#!/usr/bin/env python3
"""Reproduce the German Profi SDL D-3 work and training traces with python3 -B."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from difflib import unified_diff
import json
import os
from pathlib import Path
import subprocess

import compare as pc

HERE = Path(__file__).resolve().parent


def plans(case, directory):
    a, b = json.loads(pc.REFERENCE.read_text())['jobs'][:2]
    if case in ('survey', 'skills'):
        return
    if case in ('jobs', 'reset'):
        (directory / 'next.pln').write_text(pc.plan(b))
    elif case == 'ignored':
        actions = a['actors'][0]['actions']
        actions.insert(3, actions[2])
    elif case in ('win', 'loss'):
        a = json.loads(pc.CROWN.read_text())['jobs'][0]
        for actor in a['actors'][:4]:
            if actor['id'] == 9812:
                # Borrow Mohammed's approach only. The watched Crown uses
                # 75 ticks; d3.c sets Exactlyness=0 for the combat threshold.
                actions = actor['actions']
                fight = actions.index([5, 75, 508501, 9509])
                actor['actions'] = actions[:fight] + [[5, 87, 508501, 9509]]
            else:
                actor['actions'] = [[2, 900]]
    elif case == 'fatigue':
        a['actors'] = [dict(id=9801, actions=[[2, 3]]),
                       dict(id=9832, actions=[[1, 8, 2], [1, 8, 1]] * 8)]
    else:
        short = case in ('short', 'discount')
        ticks = 180 if short else 195
        prefix = [[2, 180]] if short else []
        a['actors'] = [dict(id=9801, actions=[[2, 3 if case == 'alone' else 90]]),
                       dict(id=9802, actions=prefix + [[1, 9, 2], [1, 4, 4], [5, ticks, 40029, 9501],
                                                       [1, 4, 8], [1, 9, 1]])]
    (directory / 'job.pln').write_text(pc.plan(a))


def run(case):
    directory = pc.BUILD / case
    directory.mkdir(exist_ok=True)
    plans(case, directory)
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(directory),
               XDG_DATA_HOME=str(directory), TMPDIR=str(directory), SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', CASE=case)
    log = directory / 'desktop.log'
    with log.open('wb') as f:
        result = subprocess.run([pc.BUILD / 'play'], cwd=directory, env=env, stdout=f,
                                stderr=subprocess.STDOUT, timeout=60)
    lines = log.read_text(encoding='latin1').splitlines()
    trace = [case + line[2:] for line in lines if line.startswith('D3\t')]
    if result.returncode or not trace:
        raise RuntimeError(f'{case}: see {log}\n' + '\n'.join(lines[-10:]))
    return trace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reuse', action='store_true')
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--build', type=Path, default=pc.ROOT / 'build/genesis/d3-reference')
    args = parser.parse_args()
    pc.BUILD = args.build.resolve()
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    if not args.reuse:
        pc.build(HERE / 'd3.c')
    cases = ('survey', 'skills', 'jobs', 'reset', 'injury', 'alone', 'miss', 'clamp', 'short',
             'discount', 'ignored', 'fatigue', 'win', 'loss')
    with ThreadPoolExecutor(max_workers=4) as pool:
        rows = [line for trace in pool.map(run, cases) for line in trace]
    expected = HERE / 'd3.tsv'
    if args.record:
        expected.write_text('\n'.join(rows) + '\n')
    else:
        diff = list(unified_diff(expected.read_text().splitlines(), rows, 'd3.tsv', 'SDL', lineterm=''))
        if diff:
            raise RuntimeError('\n'.join(diff[:50]))
    print(f'D-3 German Profi SDL: {len(cases)} cases, {len(rows)} rows.')


if __name__ == '__main__':
    main()
