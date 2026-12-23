#!/usr/bin/env python3
"""Record kiosk plans in the original Profi editor, then play the saved tracks."""

import argparse
from collections import defaultdict
from itertools import zip_longest
import os
import shlex
import subprocess

import compare as pc


def build_host():
    src = pc.ROOT / 'genesis/src'
    modules = 'planner editor mission job patrols campaign market narrative police buildings crew residents lookout'
    exe = pc.BUILD / 'portable'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    *shlex.split(os.environ.get('HOST_CFLAGS', '')), '-UNDEBUG',
                    '-I', src, '-I', pc.ROOT / 'build/genesis/project/inc',
                    *(src / (m + '.c') for m in modules.split()), pc.HERE.parent / 'portrait.c',
                    pc.HERE.parent / 'kiosk_routes.c', '-o', exe], cwd=pc.BUILD, check=True,
                   env=dict(os.environ, TMPDIR=str(pc.BUILD)))
    return exe


def saved_actions(path):
    # Original SaveHandler text records. Tools and loot precede the target.
    rows = path.read_text().split()
    stream = iter(rows[rows.index('TOOE') + 1:])
    actions = []
    for tag in stream:
        if tag == 'ACLI':
            actor, tick = int(next(stream)), 1
        elif tag == 'ACTI':
            kind, ticks = int(next(stream)), int(next(stream))
            param = int(next(stream)) if kind in (5, 6, 7) else 0
            target = 0 if kind == 2 else int(next(stream))
            actions.append((tick, actor, kind, ticks, target, param))
            tick += ticks
        else:
            raise ValueError(f'{path}: unexpected {tag}')
    return sorted(actions)


def normalized(actions):
    # The pad enters Justin's nine ticks of waiting as three one-second
    # waits. Merge only contiguous waits on the same actor's track.
    tracks = defaultdict(list)
    for tick, actor, kind, ticks, target, param in actions:
        track = tracks[actor]
        if kind == 2 and track and track[-1][2] == 2 and track[-1][0] + track[-1][3] == tick:
            start, _, _, prev, _, _ = track.pop()
            tick, ticks = start, prev + ticks
        track.append((tick, actor, kind, ticks, target, param))
    return sorted(action for track in tracks.values() for action in track)


def numbers(lines, key):
    return [tuple(map(int, row.split()[1:])) for row in lines if row.startswith(key + ' ')]


def match(what, expected, actual):
    for index, (want, got) in enumerate(zip_longest(expected, actual)):
        if want != got:
            raise ValueError(f'{what} row {index}: expected {want}, got {got}')


def by_tick(draws):
    rows = defaultdict(list)
    for tick, lo, hi, value in draws:
        rows[tick].append((lo, hi, value))
    return rows


def compare_host(directory, lines, exe):
    route = directory.name
    actions = saved_actions(directory / 'job.pln')
    uses = [(t, actor, target, tool, ticks)
            for t, actor, kind, ticks, target, tool in actions if kind == 5]
    match(route + ' SDL player tool use vs plan', uses, numbers(lines, 'use'))
    result, = [row.split() for row in lines if row.startswith('result ')]
    finish = tuple(int(result[result.index(k) + 1]) for k in ('ticks', 'cash', 'cigars'))
    states = numbers(lines, 'state')
    match(route + ' SDL ticks', range(finish[0] + 1), [s[0] for s in states])
    draws = numbers(lines, 'draw')
    # D-3: player.c calls tcGetDanger and tcGuyUsesToolInPlayer once per USE.
    # The current Genesis work callback still omits those two draws.
    risk = [(t, lo, hi, hi - 1) for t, *_ in uses for lo, hi in ((40, 255), (0, 230))]
    match(route + ' SDL tool draws', risk, [d for d in draws if d[1] or d[2] == 230])
    common = [d for d in draws if not d[1] and d[2] != 230]
    for hz in (50, 60):
        log = directory / f'host-{hz}.log'
        with log.open('wb') as out:
            p = subprocess.run([exe, route, str(hz)], stdout=out, stderr=subprocess.STDOUT,
                               timeout=15, cwd=directory)
        if p.returncode:
            raise RuntimeError(f'{route} host failed: see {log}')
        host = log.read_text().splitlines()
        match(f'{log} actions vs job.pln', actions, normalized(numbers(host, 'action')))
        match(f'{log} state vs SDL', states, numbers(host, 'state'))
        match(f'{log} finish vs SDL', [finish], numbers(host, 'finish'))
        # SDL checks a waiting actor's lookout inline; Genesis does so after
        # both actors. Compare the full multiset per tick, report order drift.
        actual = numbers(host, 'draw')
        match(f'{log} draws vs SDL', sorted(common), sorted(actual))
        reordered = 0
        order = by_tick(actual)
        for tick, expected in by_tick(common).items():
            if expected == order[tick]:
                continue
            if route not in ('safe', 'axe') or [d[1] for d in expected[-4:]] != [4, 255, 2500, 15]:
                raise ValueError(f'{log}: unexpected draw order at tick {tick}')
            match(f'{log} order at {tick}', expected[:-3] + expected[-1:] + expected[-3:-1], order[tick])
            reordered += 1
        print(f'  {hz} Hz: {len(actions)} actions, {len(states)} states, {len(common)} draws; '
              f'{len(risk)} SDL-only tool draws, {reordered} ticks with different draw order')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compare-host', action='store_true',
                        help='also play the full pad editor with controlled draws (needs ROM headers)')
    args = parser.parse_args()
    pc.BUILD = pc.ROOT / 'build/genesis/kiosk-reference'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    pc.build(pc.HERE / 'kiosk.c')
    if args.compare_host:
        exe = build_host()
    for route in ('register', 'safe', 'both', 'handoff', 'axe', 'cigars', 'empty'):
        directory = pc.BUILD / route
        directory.mkdir(exist_ok=True)
        env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(directory),
                   XDG_DATA_HOME=str(directory), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                   SDL_RENDER_DRIVER='software', ROUTE=route)
        env.pop('C2_TRACE', None)
        for controlled in ((False, True) if args.compare_host else (False,)):
            log = directory / ('controlled.log' if controlled else 'desktop.log')
            if controlled:
                env['C2_TRACE'] = '1'
            with log.open('wb') as f:
                result = subprocess.run([pc.BUILD / 'play'], cwd=directory, env=env, stdout=f,
                                        stderr=subprocess.STDOUT, timeout=60)
            lines = log.read_text(errors='replace').splitlines()
            summary = [line for line in lines if line.startswith('Kiosk: ')]
            if result.returncode or len(summary) != 1:
                raise RuntimeError(f'{route}: see {log}\n' + '\n'.join(lines[-10:]))
            if not controlled:
                print(summary[0])
                fixture = (directory / 'job.pln').read_bytes()
            else:
                if (directory / 'job.pln').read_bytes() != fixture:
                    raise ValueError(f'{route}: controlled SDL changed the saved plan')
                compare_host(directory, lines, exe)
