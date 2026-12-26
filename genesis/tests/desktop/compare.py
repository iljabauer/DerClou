#!/usr/bin/env python3
"""Replay GX burglary plans in the original Profi SDL executable, one process per job."""

import argparse
from collections import defaultdict
from difflib import SequenceMatcher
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
CROWN = HERE.parent / 'reference/crown_gx.json'
TOWER = 509018
NAMES = {509001: 'Tante Emma', 509004: 'Pink Villa', 509005: 'Seniorenheim',
         509101: 'Baker Street', 509102: 'Madame Tussaud', 509104: 'Downing Street',
         509016: 'Victoria & Albert', 509003: 'Old Curiosity Shop', TOWER: 'Tower'}


def build(harness=None, extra=()):
    # Follow the desktop source list. play.c includes several of these modules
    # directly for access to private functions and to automate menu input.
    if harness is None:
        harness = HERE / 'play.c'
    included = re.findall(r'#include "([^"]+\.c)"', harness.read_text())
    sources = (SRC / 'CMakeLists.txt').read_text().split('set(SOURCE_FILES')[1].split(')')[0].split()
    files = [SRC / name for name in sources if name not in included]
    sdl = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2'], text=True))
    subprocess.run([os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-fwrapv',
                    *shlex.split(os.environ.get('CFLAGS', '')), '-I', SRC, *files, harness, *extra,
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


def output(job, seed):
    return BUILD / (f'crown-{seed}' if 'security' in job else str(job['building']))


def run(job, seed, directory=None):
    building = job['building']
    if directory is None:
        directory = output(job, seed)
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
                     'result', 'flags', 'warnings', 'loot', 'pickup', 'security', 'vault',
                     'patrol', 'blocked', 'pixels', 'offscreen', 'practice'):
            rows[key].append(list(map(int, fields)))
    return rows


def compare(job, rows):
    ticks = job['ticks']
    crown = 'security' in job
    expected = dict(ticks=[[ticks]], terminal=[[job['flags']]],
                    result=[[job['escape'], job['escape_bits'], ticks // 3, job['alarm'], job['calls']]],
                    loot=sorted([int(k), v] for k, v in job['loot'].items()))
    for field in ('start', 'end', 'times'):
        expected[field] = [[a['id'], *a[field]] for a in job['actors'] if field in a]
    # Work starts follow the recorded track. Check the original engine's
    # independently computed action duration and object reach at each start.
    expected['work'] = []
    for actor in job['actors']:
        tick = 1
        for kind, duration, *args in actor.get('actions', []):
            if kind >= 5:
                expected['work'].append([tick, actor['id'], kind, args[0], duration, 1])
            tick += duration
    expected['work'].sort(key=lambda row: row[0])  # ties retain slot order
    expected['say'] = ['I_ESCAPED']
    if job['building'] == TOWER:
        expected.update(floor=[[756, 508042], [1844, 508041]],
                        panel=[[848, 2], [1022, 66], [1037, 64]])
        if crown:
            # Controller checkpoints in crown.c/crown.py, plus guard and
            # countdown values read from the finished job in GX.
            expected.update(floor=[[756, 508042], [1976, 508043], [5117, 508042], [5330, 508041]],
                            panel=[[848, 2], [998, 66], [1013, 64]],
                            pickup=[[4890, 508043, 292, 54]], security=[job['security']],
                            vault=[[1, 1, 1]], practice=job['practice'])
        expected['say'].extend(['ST_25_OLD_0' if crown else 'ST_25O_OLD_0',
                                'ST_25_PATE_0', 'ST_25_OLD_1', 'ST_25_BRIGGS_0',
                                'ST_25_MATT_0', 'ST_25_OLD_2', 'ST_26_OLD_0', 'ST_26_PATE_0',
                                'KEN_PLAN', 'ST_26_OLD_1'])
    rows['loot'].sort()
    differences = []
    for key, wanted in expected.items():
        actual = rows[key]
        if actual == wanted:
            continue
        # Show only changed rows, even if a missed stair shifts later work.
        matcher = SequenceMatcher(None, list(map(tuple, wanted)), list(map(tuple, actual)))
        for tag, i, j, m, n in matcher.get_opcodes():
            if tag != 'equal':
                differences.append(f'{key}: expected {wanted[i:j]}, desktop {actual[m:n]}')
    return differences


def main(args):
    capture = json.loads((args.gx or (CROWN if args.crown else REFERENCE)).read_text())
    if args.crown:
        jobs = capture['jobs']
        if (len(jobs) != 1 or jobs[0]['building'] != TOWER or 'security' not in jobs[0]
                or jobs[0]['knowledge'] != 255 or jobs[0]['loot'] != {'9633': 850000}):
            raise ValueError('expected Crown route after a full watch')
        if len(jobs[0].get('practice', [])) != 4:
            raise ValueError('recapture the Crown with desktop/capture.py --crown for D-3 practice')
    elif [job['building'] for job in capture['jobs']] != list(NAMES):
        raise ValueError('incomplete or unexpected GX route')
    seed = args.seed if args.seed is not None else (3 if args.crown else 1)
    BUILD.mkdir(parents=True, exist_ok=True)
    build()
    print(f"Genesis Plus GX {capture['hz']} Hz {capture['rom']}, SDL srand({seed})")
    results = {}
    failed = False
    for job in capture['jobs']:
        building = job['building']
        try:
            rows = run(job, seed)
            differences = compare(job, rows)
        except (subprocess.SubprocessError, ValueError) as e:
            failed = True
            print(f'{building} {NAMES[building]} failed: {e}; see {output(job, seed)}')
            continue
        results[building] = rows
        print(f"{building} {NAMES[building]}: {job['ticks']} GX ticks, "
              f"£{sum(job['loot'].values())}, {'DIFFERENT' if differences else 'matched'}")
        for diff in differences:
            print('  ' + diff)
        if args.crown:
            for key in ('pickup', 'blocked', 'pixels', 'offscreen', 'patrol'):
                if rows.get(key):
                    print(f'  desktop {key}: {rows[key]}')
        for msg in rows['message']:
            print('  desktop message:', msg, 'warnings/DeriTime:', rows['warnings'])
        failed |= bool(differences)
    dest = f'crown-{seed}.json' if args.crown else 'desktop.json'
    (BUILD / dest).write_text(json.dumps(results, indent=2) + '\n')
    return int(failed)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--crown', action='store_true', help='compare the separate Crown route')
    parser.add_argument('--gx', type=Path, help='JSON exported by capture.py')
    parser.add_argument('--seed', type=int, help='srand() seed (default 1, or 3 for --crown)')
    raise SystemExit(main(parser.parse_args()))
