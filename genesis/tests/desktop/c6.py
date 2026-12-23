#!/usr/bin/env python3
"""C6: German Profi SDL kiosk settlement, London history and sale reference."""
import argparse
from collections import Counter, defaultdict
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import compare as pc
from settlement import vectors

HERE = Path(__file__).resolve().parent
ROOT = pc.ROOT
pc.BUILD = pc.BUILD / 'c6'
REF = HERE.parent / 'settlement.tsv'
TRACE_SHA256 = '30e0090e1f7beec01ca86b47d79e3bf95e401fa8a1eea75e8e13d34eb9ee3384'
GOLDBERG = 'g48 p0 p1 g0 g4 p0'
ROOM = 'g0 g48 g3'
FRANK = 'g0 talk :Frank :Job... :zweit :Ok, :Bis'
PAID = 'g48 p1 g8 t2 g7 p3 g8 t1 p0 g8 t0 g48 g0 g4 p0'
BUY = 'g8 t2 g6 talk p0 :Brecheisen cancel p4 g2 g8 t0 g48 g3'
SHOP = 'g0 ' + BUY
SWAP = 'g51 talk p1 p0 p2 talk p0 i14 p1 p1 g1'
OFFICE = 'g0 g8 t1 g5 talk :Marc :Job... :zweit :Ok, :Bis g1'
ORG = 'plan o1 o0 :Frank o2 o3 :Frank'
MARC = 'plan o1 o0 :Marc o2 o3 :Marc'
JUSTIN = f'g0 {GOLDBERG} {ROOM} g0 g4 talk :Justin :Job... :zweit :Ok, :Bis'
J_ORG = 'plan o1 o0 :Justin o2 o3 :Justin'
READY = f'{JUSTIN} {SHOP} {J_ORG}'
F_READY = f'{FRANK} {GOLDBERG} {SHOP} {ORG}'
WAIT = 'e6 e0 u1 e2'
DOOR = 'e0 r23 e0 u5 e1 i20032 i9510'
SAFE = f'{DOOR} e0 u39 e1 i20036 i9510'
TILL = 'e0 r5 e1 i20039 i9510 e4 i9602'
BACK = 'e0 d37 e0 l23'
SAVE_RUN = 'e9 e2 p0 e6 o6 p0'
REGISTER = f'o5 e0 {DOOR} e0 u32 {TILL} e0 l5 {BACK} {SAVE_RUN}'
DRIVER = f'o5 e0 {WAIT} e8 {SAFE} e4 i9610 e4 i9602 e0 d7 {BACK} {SAVE_RUN}'.replace('r23','r13').replace('l23','l13')
AXE = (f'o5 e0 {WAIT} e8 e0 r13 e0 u5 e1 i20032 i9504 e3 i20032 e2 i20032 e0 u32 '
       f'e0 r5 e1 i20039 i9503 e3 i20039 e2 i20039 e4 i9602 e0 l5 e0 d37 e0 l13 {SAVE_RUN}')
CIGARS = f'o5 e0 {SAFE} e4 i9610 e0 d7 {BACK} e8 {WAIT} {SAVE_RUN}'
BOTH = f'o5 e0 {SAFE} e4 i9602 e4 i9610 e0 d7 {TILL} e0 l5 {BACK} e8 {WAIT} {SAVE_RUN}'
DROP = (f'o5 e0 {SAFE} e4 i9602 e4 i9610 e3 i20036 e2 i20036 e0 d7 {TILL} '
        f'e5 i9602 e0 l5 {BACK} e8 {WAIT}')
HANDOFF = f'{DROP} e0 r13 e0 u33 e6 e0 r3 e2 e4 i9602 e0 d33 e0 l13 {SAVE_RUN}'
HOME = 'g0 p1 g48 g3 end3'
MALOYA = f'{READY} {BOTH} g0 p1 g53 talk p1'
RETURN = f'p2 {ROOM} end3'
ROUTES = {
    'register': f'{READY} {REGISTER} {HOME}',
    'gloves': f'{READY} {REGISTER} {HOME}'.replace(':Brecheisen', ':Brecheisen :Handschuhe'),
    'driver': f"{READY} {REGISTER.replace('e0 r23','e8 e0 r13').replace('l23','l13')} {HOME}",
    'safe': f'{READY} {DRIVER} {HOME}',
    'axe': f'{READY} {AXE} {HOME}'.replace(':Brecheisen', ':Hammer :Axt'),
    'cigars': f'{READY} {CIGARS} {HOME}',
    'both': f'{READY} {BOTH} {HOME}',
    'drop': f'{READY} {DROP} {SAVE_RUN} {HOME}',
    'handoff': f'{READY} {HANDOFF} {HOME}',
    'empty': f'{JUSTIN} {ROOM} {J_ORG} o5 e0 e6 e0 r1 e2 {SAVE_RUN} {HOME}',
    'frank': f'{F_READY} {REGISTER} {HOME}',
    'other-hire': f"{F_READY.replace('g4 p0 g0', 'g4 p0 talk :Richard :Job... :zweit :Ok, :Bis g0')} {REGISTER} {HOME}",
    'frank-sale': f'{F_READY} {BOTH} g0 p1 g53 talk p1 p0 p0 {RETURN}',
    'paid': f'{FRANK} {PAID} {SHOP} {ORG} {REGISTER} {HOME}',
    'alternate': f'{FRANK} {GOLDBERG} g0 g8 t1 {SWAP} {BUY} {ORG} {REGISTER} {HOME}',
    'flight': f'{READY} {REGISTER} f162 {HOME}',
    'before-use': f'{READY} {REGISTER} f28 {HOME}',
    'started-use': f'{READY} {REGISTER} f29 {HOME}',
    'marc': f'g0 {GOLDBERG} {OFFICE} {SWAP} {BUY} {MARC} {REGISTER} restart',
    'miss': f'{READY} {REGISTER} {HOME}',
    'seize': f'{READY} {REGISTER} restart',
    'pending': f'{READY} {BOTH} end3',
    'show': f'{READY} {BOTH} g0 p0 restart',
    'decline': f'{MALOYA} p1 p1 {RETURN}',
    'sell-cash': f'{MALOYA} p0 p1 {RETURN}',
    'sell-cigars': f'{MALOYA} p1 p0 {RETURN}',
    'sell-both': f'{MALOYA} p0 p0 {RETURN}',
    'requote': f'{MALOYA} p1 p1 p1 p0 p0 {RETURN}',
    'pooly': f'{READY} {BOTH} g0 p1 g54 talk p1 p0 p0 {RETURN}',
    'split': f'{MALOYA} p0 p1 p2 g0 g54 talk p1 p0 {RETURN}',
    'parker': f'{READY} {BOTH} g0 p1 g8 t2 g52 talk p1 p2 g2 g8 t0 g48 g3 end3',
}

HEADER = ('case driver car gloves preview share ticks flags mood '
          'matt_walk matt_wait matt_work mate_walk mate_wait mate_work '
          'matt_recognition mate_recognition lock_uses matt_locks evidence_minutes '
          'car_owned car_strike initial_cash loot_cash loot_cigars room sailor '
          'wallet gross net unsold_cash unsold_cigars day minute reload').split()


def check(name, rows):
    """Verify the original game's invariants even while recording a new fixture."""
    data = defaultdict(list)
    for row in rows:
        key, *fields = row.split('\t')
        data[key].append(fields)
    def nums(key, i=0):
        return list(map(int, data[key][i]))
    def people(tag):
        return [v[1:] for v in data['person'] if v[0] == tag]
    def wallet(tag):
        return next(list(map(int,v[1:])) for v in data['wallet'] if v[0] == tag)
    def snapshot(tag):
        i = next(i for i,s in enumerate(rows) if s.startswith(tag+'\t'))
        out = {}
        for line in rows[i+1:]:
            key, *items = line.split('\t')
            if key not in ('wallet','history','taxis','tools','loot','buildings','contacts',
                           'stock','london','residents','car'):
                break
            if key == 'wallet':
                items = items[1:]
            if key in ('taxis','tools','loot'):
                items.sort()  # native SDL relation load reverses these lists
            out.setdefault(key, []).append(items)
        return out
    result = nums('result')
    search = nums('search')
    driver, car, gloves = search[3:6]
    assert len(data['charge']) == 1 and data['charge'][0][0] == '27153'
    assert data['selected'][0] == data['request'][0]
    assert data['charge'][0][3:5] == data['picker'][0][2:4] == data['escape'][0][2:4]
    assert result[:2] == [509000,2] and result[3] == result[2] // 3
    assert result[4] == (32 if data['flight'] else 128)
    assert len(data['actor']) == len(data['trails']) == 2
    assert result[5:] == nums('actor')[1:4]
    before = wallet('selected')
    after = wallet('escape')
    assert after[:4] == before[:4] and after[4:6] == [
        sum(max(int(actor[i]),0) for actor in data['actor']) for i in (6,7)]
    assert '10' in snapshot('selected')['taxis'][0] and '10' not in snapshot('escape')['taxis'][0]
    assert not snapshot('escape')['buildings'][0]
    assert data['visit'][0][0] == '85'
    finished = Counter(d[0] for d in data['depart'])
    if finished['95']:
        del finished['94']
    assert sorted(snapshot('end')['history'][0]) == sorted(f'{s}:{n}' for s,n in finished.items())
    if name == 'other-hire':
        assert any(p.startswith('9845:11100') for p in snapshot('end')['contacts'][0])
    if name == 'parker':
        assert len(data['text']) == 2 and not data['offer'] and finished['74'] == 1
    events = [int(v[0]) for v in data['visit']]
    assert events.count(94) == 1 and int(data['visit'][events.index(94)][3]) == int(data['escape'][0][3])+10
    for slot, person in enumerate(people('police')):
        raw = nums('trails',slot)
        assert int(person[0]) == raw[0] == nums('actor',slot)[0]
        assert sum(raw[1:8]) == raw[8] and int(person[1]) == min(255, raw[8] // 3)
        assert person[5:8] == (['1','1','0'] if not slot else ['0','0','0'])
        for start, finish in zip(people('input')[slot][8:],person[8:]):
            value, uses = map(int,start.split(':'))
            new = int(finish.split(':')[0])
            growth = max(value//10, 7+4*uses if uses >= 0 else 10)
            assert new == (-1 if value < 0 else min(255,value+growth))
    settled = wallet('investigated')
    assert settled[:3] == after[:3] and settled[4:6] == after[4:6]
    assert data['investigated'][0][14] == '1'
    assert [int(r[-1]) for r in data['carCheck']] == {'seize':[1,1],'miss':[1,0],'empty':[1,0]}.get(name,[0])
    selected_car = next(r for r in snapshot('investigated')['car'] if int(r[0]) == car)
    assert int(selected_car[1]) == (name != 'seize')
    assert int(selected_car[-1]) == {'empty':249, 'miss':255, 'seize':50}.get(name,90)
    delays = sum(int(t[-1]) for t in data['delay'])
    sailor = [v for k,v in data['answer'] if k == 'SAILOR_MATT_1']
    if name in ('marc','seize'):
        assert events[-1] == 94 and not sailor
        assert any(t[-1] == ('ARRESTED' if name == 'marc' else 'DEADLOCK') for t in data['say'])
    else:
        idx = events.index(94)
        assert events[idx:idx+4] == [94,95,97,8]
        assert int(data['room'][0][3]) == int(data['escape'][0][3])+224+delays
        assert wallet('room') == settled
        history = snapshot('room')['history'][0]
        assert '94:1' not in history and '95:1' in history and '97:1' in history and '96:1' not in history
        assert {'75','16','22'} <= set(snapshot('room')['taxis'][0])
        assert sailor == ([] if name=='pending' else ['0' if name=='show' else '1'])
        if sailor:
            assert events.count(96) == 1 and wallet('sailor') == settled
            assert any(r.startswith('9822:1') for r in snapshot('end')['contacts'][0])
        if name == 'show':
            assert events[-1] == 96 and data['say'][-1][-1] == 'THE_END_MONASTERY'
    answers = [int(v) for k,v in data['answer'] if k=='DEALER_ANSWER']
    assert len(answers) == len(data['offer'])
    expected = settled.copy()
    for offer, answer in zip(data['offer'],answers):
        who, item, price, pct, gross, known = map(int,offer)
        i = {9602:4,9610:5}[item]
        dealer = {9814:6,9825:7}[who]
        assert expected[i] == price and gross == price * pct // 255 and known == expected[dealer]
        if answer == 0:
            net = max(1,gross * expected[3] // 100)
            expected[0] += net
            expected[1] += gross
            expected[2] += net
            expected[i] = 0
            for other in (6,7,8):
                expected[other] += (1 if other==dealer else -1)*(1 if item==9602 else 10)
    assert wallet('end') == expected
    if name not in ('marc','seize','show'):
        assert data['saved'] == data['loaded'] and len(data['loaded']) == 1
        assert data['restore'][0][:16] == data['end'][0][:16]
        assert snapshot('restore') == snapshot('end')
        assert people('restored') == people('saved')
    else:
        assert not data['saved']
    vals = [name,driver,car,gloves,data['org'][-1][8],settled[3],result[2],result[4],search[2],
            *nums('actor')[1:4],*nums('actor',1)[1:4],*(p[1] for p in people('police')),
            people('input')[0][9].split(':')[1],people('police')[0][9].split(':')[0],delays,
            selected_car[1],selected_car[-1],before[0],*after[4:6],data['room'][0][3] if data['room'] else '-',
            sailor[0] if sailor else '-',*expected[:3],*expected[4:6],*data['end'][0][2:4],len(data['loaded'])]
    assert len(vals) == len(HEADER)
    return '\t'.join(map(str,vals))+'\n'


def run(name, script):
    dest = pc.BUILD / name
    dest.mkdir(exist_ok=True)
    log = dest / 'desktop.log'
    with tempfile.TemporaryDirectory(dir=dest) as work:
        env = dict(os.environ, HOME=work, XDG_DATA_HOME=work, TMPDIR=work, C1=script,
                   DERCLOU_ROOTDIR=str(ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software')
        env.pop('C6_LOAD', None)
        env.pop('C6_CAR', None)
        if name in ('miss','seize'):
            env['C6_CAR'] = name

        def play(mode):
            with log.open(mode) as out:
                p = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                                   stderr=subprocess.STDOUT, timeout=60)
            raw = log.read_bytes().decode('cp437')
            lines = [line[3:] for line in raw.split('\n') if line.startswith('C1\t')]
            if p.returncode or not lines or lines[-1] != 'pass':
                raise RuntimeError(f'{name} failed ({p.returncode}):\n{raw[-1800:]}')
            return lines
        rows = play('wb')
        for path in Path(work).rglob('*.PLN'):
            (dest / path.name).write_bytes(path.read_bytes())
        saved = [line for line in rows if line.startswith('saved\t')]
        if saved:
            env['C6_LOAD'] = saved[0].split('\t')[1]
            rows = play('ab')
    print(name, len(rows), 'rows', flush=True)
    return rows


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
        pc.build(HERE / 'c6.c', ('-I', ROOT / 'genesis/src'))
    if args.script:
        run('manual', args.script)
        return
    names = [args.case] if args.case else ROUTES
    actual = []
    summary = ['\t'.join(HEADER)+'\n']
    for name in names:
        rows = run(name, ROUTES[name])
        summary.append(check(name,rows))
        actual.extend(f'{name}\t{line}\n' for line in rows)
    (pc.BUILD / 'summary.tsv').write_text(''.join(summary), encoding='utf8')
    (pc.BUILD / 'actual.tsv').write_text(''.join(actual), encoding='utf8')
    if args.case:
        return
    digest = hashlib.sha256(''.join(actual).encode()).hexdigest()
    compact = vectors(pc.BUILD, actual, summary)
    if args.record:
        REF.write_text(compact, encoding='utf8')
        print('Review the updated fixture and trace digest:', digest)
        return
    if compact != REF.read_text(encoding='utf8') or digest != TRACE_SHA256:
        raise ValueError(f'C6 mismatch: inspect {pc.BUILD}/actual.tsv ({digest}) and settlement.tsv')
    print(f'C6 matched {len(actual)} rows in {len(names)} German Profi SDL cases')


if __name__ == '__main__':
    main()
