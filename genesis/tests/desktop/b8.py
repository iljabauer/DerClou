#!/usr/bin/env python3
"""Reproduce the German Profi SDL opening using the original PlayStory loop."""
import argparse
import csv
import json
import os
from pathlib import Path
import subprocess
import compare as pc

HERE = Path(__file__).resolve().parent
ROOT = pc.ROOT

WALK = 'g0 g48 p0 p1 g0 g4'
ROOM = 'g0 g48 g3'
JUSTIN = (WALK + ' p0 ' + ROOM + ' plan o7 g0 g4 talk :Justin :Job... :zweit :Ok, :Bis '
          + ROOM + ' plan o1 o0 :Justin o2 o3 :Justin o6 g0 ')
FRANK = ('g0 talk :Frank :Job... :zweit :Ok, :Bis g48 p0 p1 g0 g4 p0 '
         'g0 g8 t2 g6 talk p0 :Brecheisen cancel p4 g2 g8 t0 g48 g3 plan o1 o0 :Frank o2 o3 :Frank ')
ROUTES = {
    'walk': WALK + ' p0 ' + ROOM + ' plan o1 o6 o7 g0 g4 end4',
    'libc': 'native ' + WALK + ' p0 ' + ROOM + ' plan o1 o6 o7 g0 g4 end4',
    'ring': WALK + ' p1 p1 g48 g3 p2 plan g0 g4 end4',
    'holy': WALK + ' p1 p0 restart',
    'ride': 'g8 t0 g48 p1 g8 t2 g7 p0 g8 t0 g48 g0 g4 p0 ' + ROOM + ' end3',
    'locks': 'g75 g58 g0 g4 g0 g8 cancel g48 p2 p3 p0 p4 g48 g8 t1 g8 t2 '
             'g7 p3 g7 g2 g8 t1 p2 g8 t0 g48 g0 g4 p0 ' + ROOM + ' end3',
    'hours': WALK + ' p0 g0 g8 t2 w7 ' + 'look cancel ' * 7 +
             'g6 g2 g6 w13 g6 g2 g8 t0 g48 g3 end3',
    'open': WALK + ' p0 g0 g8 t2 w12 w8 ' + 'look cancel ' * 6 + 'g6 info p6 g6 end6',
    'loan': 'g0 g48 p1 g8 t2 g7 p0 g8 t0 g48 g0 g4 p0 ' + ROOM + ' end3',
    'danner': 'g0 g48 p1 g8 t2 g7 p3 g8 t1 p0 g8 t0 g48 g0 g4 p0 ' + ROOM + ' end3',
    'silent': 'g0 g48 p1 g8 t2 g7 p0 g8 t1 g8 t0 g48 g0 g4 p0 ' + ROOM + ' end3',
    'cancel': 'g8 cancel calltaxi t0 g48 p0 p1 g0 g4 p0 ' + ROOM + ' end3',
    'train': 'g75 watch g58 g0 g48 p0 p1 plan g0 g4 p0 ' + ROOM + ' end3',
    'early': 'look p0 p2 info p6 g0 g48 p0 p1 plan phone cancel g0 g4 p0 end4',
    'after': JUSTIN + 'p1 end0',
    'prison': JUSTIN + 'p0 restart',
    'shopping': FRANK + 'o7 plan o7 end3',
    'register': FRANK + 'o6 g0 p1 end0',
    'baseline': WALK + ' p0 g0 g8 t2 g6 talk p0 :Brecheisen cancel p4 g2 g8 t0 g48 g3 plan o3 :Matt o6 o7 end3',
}
JOB = dict(building=509000, knowledge=255, actors=[
    dict(id=9801, actions=[[2, 3]]), dict(id=9840, actions=[[2, 3]])])
REGISTER = dict(building=509000, knowledge=255, actors=[
    dict(id=9801, actions=[[1,23,2], [1,5,4], [5,45,20032,9510], [1,32,4], [1,5,2],
                           [5,30,20039,9510], [6,9,20039,9602], [1,5,1], [1,37,8], [1,23,1]]),
    dict(id=9814, actions=[])])

def run(mode, script):
    work = pc.BUILD / mode
    work.mkdir(exist_ok=True)
    if 'o6 g0' in script:
        (work / 'job.pln').write_text(pc.plan(REGISTER if ':Frank' in script else JOB))
    env = dict(os.environ, HOME=str(work), XDG_DATA_HOME=str(work), TMPDIR=str(work),
               DERCLOU_ROOTDIR=str(ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', B8=script)
    log = work / 'desktop.log'
    with log.open('wb') as out:
        p = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                           stderr=subprocess.STDOUT, timeout=60)
    rows = [s.decode('cp437')[3:].split('\t') for s in log.read_bytes().split(b'\n')
            if s.startswith(b'B8\t')]
    if p.returncode or not rows or rows[-1] != ['pass']:
        raise RuntimeError(log.read_bytes()[-2000:].decode('cp437'))
    print(mode, len(rows), 'rows')
    return rows

STATES = ('begin', 'done', 'town', 'closed', 'job', 'final')


def gameplay(rows):
    # libc rand() changes the residents and incidental dialogue per platform.
    # Keep the location, clock, scan counts, ownership and story outcomes.
    return [r[:8] + r[9:20] for r in rows if r[0] in STATES]


def check(traces):
    # A previous independent reference covers exactly this route before PLAN.
    if 'baseline' in traces:
        expected = json.loads((ROOT / 'genesis/tests/reference/pc_story.json').read_text())
        actual = []
        for r in traces['baseline']:
            if r[0] == 'done':
                _, loc, code, _, minute, money, *_ = r
            elif r[0] == 'depart':
                assert r[1] == code
                actual.append([int(code)<<18, int(loc), int(minute)+int(r[2]), int(money)])
        assert actual == expected['before_plan']
        print('Matched all', len(actual), 'pc_story.json departures')
    if 'walk' in traces and 'libc' in traces:
        assert gameplay(traces['walk']) == gameplay(traces['libc'])
        print('Matched libc and controlled walk clocks, locations, checks, moves and outcomes')
    for mode, rows in traces.items():
        prev, count, rng = None, 0, 0x9e3779b9
        for r in rows:
            if r[0] not in STATES:
                continue
            if prev and prev[0] == 'closed':
                assert r[0] == 'town' and r[1:] == prev[1:]
            prev = r
            if mode != 'libc':
                total = int(r[6])+int(r[7])+int(r[21])
                assert total >= count and int(r[7]) % 2 == 0
                while count < total:
                    rng ^= (rng << 13) & 0xffffffff
                    rng ^= rng >> 17
                    rng ^= (rng << 5) & 0xffffffff
                    count += 1
                assert rng == int(r[8], 16)

def summary(traces):
    with (pc.BUILD / 'states.tsv').open('w', encoding='utf8', newline='') as f:
        out = csv.writer(f, delimiter='\t', lineterminator='\n')
        out.writerow('case phase loc scene day minute pounds scans moves rng room badge fiat kiosk '
                     'knowledge strike ring jobs justinJoin justinCrew bar other watchDraws time eventID'.split())
        for mode, rows in traces.items():
            for r in rows:
                if r[0] in STATES:
                    h, m = divmod(int(r[4]), 60)
                    out.writerow([mode, *r, f'{h:02d}:{m:02d}', int(r[2])<<18])

def projection(rows):
    """Compare arrivals and story dialogue, excluding ordinary menu speech."""
    story = False
    for row in rows:
        kind = row[0]
        if kind == 'begin':
            story = int(row[2]) in (81, 85, 86, 87, 88, 91, 92, 120, 177)
            if story:
                continue
        if kind in ('begin', 'final', 'closed') or (kind == 'done' and story):
            yield ' '.join(row[:6] + row[8:17] + [row[19]])
            story = False
        elif kind == 'say' and story:
            yield ' '.join(row).replace(' Bye', ' BUSINESS_BYE')
        elif kind == 'sheet' and story:
            yield ' '.join(row[:2])
        elif kind == 'taxis':
            yield 'taxis ' + ' '.join(sorted(row[1:], key=int))
        elif kind in ('pub', 'history', 'contacts'):
            yield ' '.join(row)


def portable(executable, traces):
    from difflib import unified_diff
    cases = subprocess.check_output([executable, '--trace'], text=True).split('case ')[1:]
    checked = 0
    for case in cases:
        name, *actual = case.splitlines()
        expected = list(projection(traces[name]))
        if name in ('baseline', 'shopping'):
            # Stop on entering organization. The SDL final rows include
            # charges for leaving and, in shopping, a driver selection.
            expected = expected[:next(i for i, t in enumerate(expected) if t.startswith('final '))]
            actual = actual[:-3]
        if actual != expected:
            raise ValueError('\n'.join(unified_diff(expected, actual, f'SDL {name}', 'host', lineterm='')))
        checked += len(actual)
    assert len(cases) == 15
    print(f'{len(cases)} portable routes, {checked} rows match German Profi SDL')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--reuse', action='store_true')
    parser.add_argument('--case', choices=ROUTES)
    parser.add_argument('--script')
    parser.add_argument('--portable', type=Path)
    args = parser.parse_args()
    if args.portable:
        portable(args.portable, json.loads((HERE / 'b8.json').read_text('utf8')))
        return
    pc.BUILD = pc.BUILD / 'victoria'
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    if not args.reuse:
        pc.build(HERE / 'b8.c', ('-I', ROOT / 'genesis/src'))
    if args.script:
        run('manual', args.script)
        return
    ref = HERE / 'b8.json'
    cases = [args.case] if args.case else ROUTES
    traces = {k: run(k, ROUTES[k]) for k in cases}
    check(traces)
    if args.record:
        if args.case:
            return
        sections = []
        for key, rows in traces.items():
            contents = ',\n'.join('    ' + json.dumps(row, ensure_ascii=False) for row in rows)
            sections.append(f'  "{key}": [\n{contents}\n  ]')
        ref.write_text('{\n' + ',\n'.join(sections) + '\n}\n', encoding='utf8')
        summary(traces)
    else:
        expected = json.loads(ref.read_text('utf8'))
        for key, rows in traces.items():
            if key == 'libc':
                assert gameplay(rows) == gameplay(expected[key])
            elif rows != expected[key]:
                raise ValueError(f'B8 {key} differs; inspect {pc.BUILD / key}')
        print('B8 German Profi SDL matches:', sum(map(len, traces.values())), 'rows')

if __name__ == '__main__':
    main()
