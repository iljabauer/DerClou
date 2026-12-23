#!/usr/bin/env python3
"""Reproduce the German Profi C1 / C5 reference using SDL's own story and planner."""
import argparse
import difflib
import os
from pathlib import Path
import subprocess
import tempfile
import compare as pc

HERE = Path(__file__).resolve().parent
ROOT = pc.ROOT
pc.BUILD = pc.BUILD / 'c1'
REF = HERE / 'c1.tsv'
GOLDBERG = 'g0 g48 p0 p1 g0 g4'
ROOM = 'g0 g48 g3'
FRANK = 'g0 talk :Frank :Job... :zweit :Ok, :Bis g48 p0 p1 g0 g4 p0'
BUY = 'g8 t2 g6 talk p0 :Brecheisen :Hammer :Axt :Handschuhe cancel p4 g2 g8 t0 g48 g3'
SHOP = 'g0 ' + BUY
SWAP = 'g51 talk p1 p0 p2 talk p0 i14 p1 p1 g1'
OFFICE = 'g0 g8 t1 g5 talk :Marc :Job... :zweit :Ok, :Bis g1'
ORG = 'plan o1 o0 :Frank o2 o3 :Frank'
MARC = 'plan o1 o0 :Marc o2 o3 :Marc'
READY = f'{FRANK} {SHOP} {ORG}'
JUSTIN = (f'{GOLDBERG} p0 {ROOM} plan o7 g0 g4 talk :Justin :Job... :zweit :Ok, :Bis '
          f'{ROOM} plan o1 o0 :Justin o2 o3 :Justin')
EMPTY = 'o5 e2 p0 e6 o6 p0'
WALK = 'o5 e0 e0 r23 e9 e2 p0 e6 o6 p0'
DOOR = 'o5 e0 e0 r23 e0 u5 e1 i20032 i9510 e0 u32'
SAVE_RUN = 'e9 e2 p0 e6 o6 p0'
REGISTER = f'{DOOR} e0 r5 e1 i20039 i9510 e4 i9602 e0 l5 e0 d37 e0 l23 {SAVE_RUN}'
SECOND = (f'{READY} {EMPTY} g0 p1 talk :Frank :Job... :zweit :Ok, :Bis '
          f'g8 t12 watch g8 t0 g48 g3 {ORG}')
TANTE = f'o5 e0 e0 r19 e0 u4 e1 i40029 i9510 e0 u2 {SAVE_RUN}'
ROUTES = {
    'early': 'g0 g48 p0 p1 plan g0 g4 p0 ' + ROOM + ' plan o1 o5 o6 o7 end3',
    'ring': f'{GOLDBERG} p1 p1 g48 g3 p2 plan end3',
    'holy': f'{GOLDBERG} p1 p0 restart',
    'refuse': f'{GOLDBERG} p0 talk :Richard :Job... :zweit :zuviel :Bis {ROOM} plan o1 o7 end3',
    'party': (f'{FRANK} talk :Richard :Job... :zweit :Ok, :Bis {ROOM} plan '
              'o0 cancel o2 cancel o1 o0 cancel o0 :Richard o0 o2 o3 :Richard o6 '
              'o1 o1 :Richard o0 :Frank o2 o3 :Matt o3 :Frank o3 cancel o1 o1 :Frank o2 o5 o7 end3'),
    'shop': f'{READY} o5 e6 o7 plan o2 p0 o5 e6 o7 end3',
    'paid': f'g0 g48 p1 g8 t2 g7 p3 g8 t1 p0 g8 t0 g48 g0 g4 p0 {SHOP} plan o7 end3',
    'sold': f'{FRANK} g0 g8 t1 g51 talk p1 p0 p2 g1 g8 t0 g48 g3 plan end3',
    'trade': f'{FRANK} g0 g8 t1 {SWAP} g8 t0 g48 g3 {ORG} o5 e6 o7 end3',
    'stale': (f'{FRANK} {ROOM} {ORG} o7 plan o7 plan o7 g0 g8 t1 {SWAP} '
              'g8 t0 g48 g3 plan o5 e6 o7 end3'),
    'missing': f'{READY} o6 end3',
    'cancel': f'{READY} o5 e2 cancel e2 p0 e6 o6 cancel end3',
    'retry': f'{READY} o5 e2 p0 e6 o6 p1 plan o6 p0 end3',
    'mismatch': (f'{FRANK} {OFFICE} g8 t0 g48 g3 {ORG} o5 e2 p0 e6 '
                 'o1 o1 :Frank o0 :Marc o2 o3 :Marc o6 p0 end3'),
    'empty': f'{READY} {EMPTY} end3',
    'near': f'{READY} {WALK} end3',
    'unfinished': f'{READY} {DOOR} {SAVE_RUN} end3',
    'flight': f'{READY} {WALK} f10 end3',
    'justin': f'{JUSTIN} {EMPTY} g0 p1 end0',
    'marc': f'{GOLDBERG} p0 {OFFICE} g8 t0 g48 g3 {MARC} o5 e6 o7 end3',
    'register': f'{GOLDBERG} p0 {OFFICE} {SWAP} {BUY} {MARC} {REGISTER} restart',
    'later-empty': f'{SECOND} {EMPTY} end3',
    'later-unfinished': f'{SECOND} {TANTE} end3',
    'later-flight': f'{SECOND} {TANTE} f10 end3',
    'later-leave': f'{SECOND} o5 e6 o7 end3',
}


def check(name, rows):
    """Sanity-check the order independently of the checked-in table, even on --record."""
    state = None
    charge = None
    for row in rows:
        key, *data = row.split('\t')
        if key == 'request':
            assert data[:2] == ['8', '3'] and not charge
            state = data
        elif key == 'org':
            assert data[0] == state[3] and data[-1] == state[-2]
            assert data[9:11] == ['1', '1']
            last_choice = data[2]
        elif key == 'edit':
            assert data[2] == state[3] and data[-1] == state[-2]
        elif key == 'selected':
            assert state == data and charge is None
            charge = {'6': 27153, '7': 443}[last_choice]
        elif key == 'charge':
            assert int(data[0]) == charge and data[1:3] == state[2:4]
            assert (int(data[3])-int(data[1]))*1440 + int(data[4])-int(data[2]) == charge
            expected_time = data[3:5]
            if charge == 443:
                charge = None
        elif key == 'picker':
            assert charge == 27153 and data[2:4] == expected_time
            assert data[16] == state[16] and int(data[17]) == int(state[17]) + 2
        elif key == 'result':
            assert charge == 27153
            charge = None
    assert charge is None, name
    if name in ('unfinished', 'later-unfinished'):
        assert 'notice\tPLAN_NOT_FINISHED\t0' in rows
        assert 'notice\tPLAYER_NOT_FINISHED\t0' in rows


def run(name, script):
    dest = pc.BUILD / name
    dest.mkdir(exist_ok=True)
    log = dest / 'desktop.log'
    # SDL reads user DATADISK first. A clean prefs directory is essential for NO_PLAN.
    with tempfile.TemporaryDirectory(dir=dest) as work:
        env = dict(os.environ, HOME=work, XDG_DATA_HOME=work, TMPDIR=work, C1=script,
                   DERCLOU_ROOTDIR=str(ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software')
        with log.open('wb') as out:
            p = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                               stderr=subprocess.STDOUT, timeout=60)
        for path in Path(work).rglob('*.PLN'):
            (dest / path.name).write_bytes(path.read_bytes())
    raw = log.read_bytes().decode('cp437')
    lines = [line[3:] for line in raw.split('\n') if line.startswith('C1\t')]
    if p.returncode or not lines or lines[-1] != 'pass':
        raise RuntimeError(f'{name} failed ({p.returncode}):\n{raw[-1800:]}')
    check(name, lines)
    print(name, len(lines), 'rows')
    return [f'{name}\t{line}\n' for line in lines]


def checkpoints(actual):
    """Keep the unwieldy German menu lines out of the quick comparison view."""
    header = ('case', 'phase', 'scene', 'location', 'day', 'minute', 'cash', 'room', 'id_card',
              'owns_15', 'owns_kiosk', 'knowledge', 'strike', 'crowbar', 'offers', 'popularity',
              'jobs', 'share', 'story_draws', 'resident_draws', 'rng_hex', 'other_draws')
    table = ['\t'.join(header) + '\n']
    for line in actual:
        fields = line.rstrip('\n').split('\t')
        if fields[1] in ('before', 'reply', 'request', 'selected', 'picker', 'escape', 'end'):
            assert len(fields) == len(header)
            table.append(line)
    (pc.BUILD / 'checkpoints.tsv').write_text(''.join(table), encoding='utf8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reuse', action='store_true', help='reuse executable')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--record', action='store_true', help='replace comparison fixture')
    group.add_argument('--case', choices=ROUTES)
    group.add_argument('--script', help='try a private space-separated input script')
    args = parser.parse_args()
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    if not args.reuse:
        pc.build(HERE / 'c1.c', ('-I', ROOT / 'genesis/src'))
    if args.script:
        run('manual', args.script)
        return
    names = [args.case] if args.case else ROUTES
    actual = [line for name in names for line in run(name, ROUTES[name])]
    (pc.BUILD / 'actual.tsv').write_text(''.join(actual), encoding='utf8')
    checkpoints(actual)
    if args.record:
        REF.write_text(''.join(actual), encoding='utf8')
        return
    expected = [line for line in REF.read_text(encoding='utf8').splitlines(keepends=True)
                if not args.case or line.startswith(args.case + '\t')]
    if actual != expected:
        diff = difflib.unified_diff(expected, actual, 'reference', 'actual')
        raise ValueError('C1/C5 mismatch:\n' + ''.join(diff)[:2500])
    print(f'C1/C5 matched {len(actual)} rows in {len(names)} German Profi SDL cases')


if __name__ == '__main__':
    main()
