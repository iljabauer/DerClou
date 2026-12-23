"""Extract portable test vectors directly from C6's German Profi SDL recordings."""
import csv
from collections import defaultdict


def plan(directory):
    p = (directory / 'TOBAETA1.PLN').read_text().splitlines()
    yield [sum(1 << (int(n)-9501) for n in p[p.index('TOOB')+1:p.index('TOOE')])]
    for block in '\n'.join(p).split('ACLI\n')[1:]:
        who,*actions = block.split('ACTI\n')
        yield [int(who),len(actions)]
        for action in actions:
            kind,duration,*args = map(int,action.split())
            yield [kind,duration,*reversed(args),*([0]*(2-len(args)))]

def encode(directory, trace, row):
    name = row['case']
    rows = trace[name]
    d = defaultdict(list)
    for key,*fields in rows:
        d[key].append(fields)
    selected = d['selected'][0]
    yield [name,*selected[2:5],selected[6],*selected[12:14],selected[18],row['car']]
    for phase in ('selected','end'):
        index = next(i for i,f in enumerate(rows) if f[0]==phase)
        history = rows[index+2]
        assert history[0]=='history'
        yield [len(history)-1,*history[1:]]
    yield from plan(directory / name)
    yield [len(d['roll']),*('%d:%d'%(int(hi)-int(lo),int(v)-int(lo)) for lo,hi,v in d['roll'])]
    yield [len(d['delay']),*(f[-1] for f in d['delay'])]
    yield [*d['chase'][0][3:5],*(row[k] for k in ('preview','share','ticks','flags','mood','matt_locks',
            'evidence_minutes','car_owned','car_strike','loot_cash','loot_cigars'))]
    for i,person in enumerate(p for p in d['person'] if p[0]=='police'):
        yield [*d['actor'][i][1:4],*d['trails'][i][1:8],*person[2:5]]
    yield [row['room'] if row['room']!='-' else 0,row['day'],row['minute'],row['unsold_cash'],row['unsold_cigars']]
    answers = [v for k,v in d['answer'] if k == 'DEALER_ANSWER']
    assert len(answers) == len(d['offer'])
    yield [len(answers)]
    for offer,answer in zip(d['offer'],answers):
        yield [*offer,answer]
    yield next(w[1:] for w in d['wallet'] if w[0]=='end')


def vectors(directory, actual, summary):
    trace = defaultdict(list)
    for row in actual:
        name, *fields = row.rstrip('\n').split('\t')
        trace[name].append(fields)
    result = ''.join('\t'.join(map(str, fields)) + '\n'
                     for row in csv.DictReader(summary, delimiter='\t')
                     for fields in encode(directory, trace, row))
    (directory / 'settlement.tsv').write_text(result, encoding='utf8')
    return result
