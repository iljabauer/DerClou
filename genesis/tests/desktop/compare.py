#!/usr/bin/env python3
"""Replay GX burglary plans in the original Profi SDL executable, one process per job."""

import argparse
from collections import defaultdict
import json
import os
from pathlib import Path
import re
import shlex
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SRC = ROOT / 'src'
BUILD = ROOT / 'build/genesis/desktop'
REFERENCE = HERE.parent / 'reference/longplay_gx.json'
TOWER = 509018
NAMES = {509001: 'Tante Emma', 509004: 'Pink Villa', 509005: 'Seniorenheim',
         509101: 'Baker Street', 509102: 'Madame Tussaud', 509104: 'Downing Street',
         509016: 'Victoria & Albert', 509003: 'Old Curiosity Shop', TOWER: 'Tower'}


def build():
    # Follow the desktop source list. play.c includes five of these modules
    # directly for access to private functions and to automate menu input.
    harness = HERE / 'play.c'
    included = re.findall(r'#include "([^"]+\.c)"', harness.read_text())
    sources = (SRC / 'CMakeLists.txt').read_text().split('set(SOURCE_FILES')[1].split(')')[0].split()
    files = [SRC / name for name in sources if name not in included]
    sdl = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2'], text=True))
    subprocess.run([os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-fwrapv',
                    *shlex.split(os.environ.get('CFLAGS', '')), '-I', SRC, *files, harness,
                    *shlex.split(os.environ.get('LDFLAGS', '')), '-lSDL2_image', *sdl, '-lm',
                    '-o', 'play'], cwd=BUILD, env=dict(os.environ, TMPDIR=str(BUILD)), check=True)


def plan(job):
    # Text PLN format, src/planing/system.c: SaveSystem and SaveHandler.
    # The desktop's tool/loot ID precedes the target; GX stores it last.
    rows = ['SYS ']
    tools = set()
    for actor in job['actors']:
        rows.extend(['HAND', actor['id']])
        for action in actor.get('actions', []):
            if action[0] == 5 and 9500 <= action[3] < 9600:
                tools.add(action[3])
    rows.extend(['TOOB', *sorted(tools), 'TOOE'])
    for actor in job['actors']:
        if 'actions' in actor:
            rows.extend(['ACLI', actor['id']])
            for action in actor['actions']:
                rows.extend(['ACTI', *action[:2], *reversed(action[2:])])
    return '\n'.join(map(str, rows)) + '\n'


def run(job, seed):
    building = job['building']
    directory = BUILD / str(building)
    directory.mkdir(exist_ok=True)
    (directory / 'job.pln').write_text(plan(job))
    day, minute = job['clock']
    env = dict(os.environ, DERCLOU_ROOTDIR=str(ROOT / 'gamedata'), HOME=str(directory),
               XDG_DATA_HOME=str(directory), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software', BUILDING=str(building), SEED=str(seed),
               DAY=str(day), MINUTE=str(minute), KNOWLEDGE=str(job['knowledge']))
    log = directory / 'desktop.log'
    with log.open('wb') as f:
        subprocess.run([BUILD / 'play'], cwd=directory, env=env, stdout=f,
                       stderr=subprocess.STDOUT, check=True, timeout=60)
    rows = defaultdict(list)
    for line in log.read_text(errors='replace').splitlines():
        if not line.strip():
            continue
        key, *fields = line.split()
        if key in ('message', 'say'):
            rows[key].append(' '.join(fields))
        elif key in ('start', 'end', 'times', 'work', 'floor', 'panel', 'ticks', 'terminal',
                     'result', 'flags', 'warnings', 'loot'):
            rows[key].append(list(map(int, fields)))
    return rows


def compare(job, rows):
    ticks = job['ticks']
    expected = dict(ticks=[[ticks]], terminal=[[job['flags']]],
                    result=[[job['escape'], job['escape_bits'], ticks // 3, job['alarm'], job['calls']]],
                    loot=sorted([int(k), v] for k, v in job['loot'].items()))
    for field in ('start', 'end', 'times'):
        expected[field] = [[a['id'], *a[field]] for a in job['actors'] if field in a]
    # Work starts follow the recorded track. Check the original engine's
    # independently computed action duration and object reach at each start.
    expected['work'] = []
    tick = 1
    for kind, duration, *args in job['actors'][0]['actions']:
        if kind >= 5:
            expected['work'].append([tick, kind, args[0], duration, 1])
        tick += duration
    expected['say'] = ['I_ESCAPED']
    if job['building'] == TOWER:
        expected.update(floor=[[756, 508042], [1844, 508041]],
                        panel=[[848, 2], [1022, 66], [1037, 64]])
        expected['say'].extend(['ST_25O_OLD_0', 'ST_25_PATE_0', 'ST_25_OLD_1', 'ST_25_BRIGGS_0',
                                'ST_25_MATT_0', 'ST_25_OLD_2', 'ST_26_OLD_0', 'ST_26_PATE_0',
                                'KEN_PLAN', 'ST_26_OLD_1'])
    rows['loot'].sort()
    return [f'{k}: expected {v}, desktop {rows[k]}' for k, v in expected.items() if rows[k] != v]


def main(args):
    capture = json.loads(args.gx.read_text())
    if [job['building'] for job in capture['jobs']] != list(NAMES):
        raise ValueError('incomplete or unexpected GX route')
    BUILD.mkdir(parents=True, exist_ok=True)
    build()
    print(f"Genesis Plus GX {capture['hz']} Hz {capture['rom']}, SDL srand({args.seed})")
    results = {}
    failed = False
    for job in capture['jobs']:
        building = job['building']
        try:
            rows = run(job, args.seed)
            differences = compare(job, rows)
        except (subprocess.SubprocessError, ValueError) as e:
            failed = True
            print(f'{building} {NAMES[building]} failed: {e}; see {BUILD / str(building)}')
            continue
        results[building] = rows
        print(f"{building} {NAMES[building]}: {job['ticks']} GX ticks, "
              f"£{sum(job['loot'].values())}, {'DIFFERENT' if differences else 'matched'}")
        for diff in differences:
            print('  ' + diff)
        for msg in rows['message']:
            print('  desktop message:', msg, 'warnings/DeriTime:', rows['warnings'])
        failed |= bool(differences)
    (BUILD / 'desktop.json').write_text(json.dumps(results, indent=2) + '\n')
    return int(failed)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gx', type=Path, default=REFERENCE, help='JSON exported by capture.py')
    parser.add_argument('--seed', type=int, default=1, help='C library srand() seed for each scene')
    raise SystemExit(main(parser.parse_args()))
