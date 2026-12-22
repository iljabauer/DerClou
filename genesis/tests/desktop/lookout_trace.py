#!/usr/bin/env python3
"""Verify the seed-1 SDL Tower lookout fixture (glibc, SDL2 + SDL2_image).

Run python3 -B genesis/tests/desktop/lookout_trace.py from the repository root.
Uses compare.py's CC, CFLAGS and LDFLAGS. The full draw
stream for injection goes to build/genesis/lookout-reference/lookout.json.
All indices are zero-based. Scene draws start at srand; lookout draws include
the warning divisor and exclude exhaustion, patrols and other unrelated RNG.

With the local arm64 SDL2_image packages:
    local=$PWD/build/genesis/desktop/local/usr
    lib=$local/lib/aarch64-linux-gnu
    CFLAGS="-I$local/include/SDL2" LDFLAGS="-L$lib -Wl,-rpath-link,$lib" \
        LD_LIBRARY_PATH="$lib" python3 -B genesis/tests/desktop/lookout_trace.py
"""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess

import compare as pc


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / 'build/genesis/lookout-reference'
FIXTURE = ROOT / 'genesis/tests/reference/tower_lookout.json'

# Include random.c via play.c so the builder omits its separate object.
# Record both the raw rand() result and the original CalcRandomNr return value.
TRACE = r'''
#undef tcWrongWatchDogWarning
static unsigned sceneDraws;
static int raw;
#define rand() (raw = rand())
#define CalcRandomNr originalDraw
#include "random/random.c"
#undef CalcRandomNr
#undef rand

uint32_t CalcRandomNr(uint32_t lo, uint32_t hi)
{
    uint32_t value = originalDraw(lo, hi);
    printf("draw %u %u %u %u %u %d\n", PD.timer, sceneDraws++, lo, hi, value, raw);
    return value;
}

static int32_t traceLookout(uint32_t id)
{
    unsigned first = sceneDraws;
    int32_t warning = tcWrongWatchDogWarning(id);
    printf("check %u %u %u %u %d\n", PD.timer, id, first, sceneDraws, warning);
    return warning;
}

static void checkpoint(void)
{
    printf("state %u %u %u %u\n", PD.timer, Search.WarningCount, Search.DeriTime, PD.mood);
}
'''


def replay():
    BUILD.mkdir(parents=True, exist_ok=True)
    jobs = json.loads(pc.REFERENCE.read_text())['jobs']
    tower = next(j for j in jobs if j['building'] == pc.TOWER)
    harness = BUILD / 'play.c'
    harness.write_text(Path(__file__).with_name('play.c').read_text())
    pc.HERE = pc.BUILD = BUILD
    pc.build()
    baseline = pc.run(tower, 1)
    log = BUILD / str(pc.TOWER) / 'desktop.log'
    log.replace(BUILD / 'baseline.log')
    differences = pc.compare(tower, baseline)
    if differences:
        raise ValueError(differences)

    text = harness.read_text().replace('#include "planing/player.c"', '''
static int32_t traceLookout(uint32_t id);
#define tcWrongWatchDogWarning traceLookout
#include "planing/player.c"
''' + TRACE)
    text = text.replace('srand(strtoul', 'sceneDraws = 0;\n    srand(strtoul')
    text = text.replace('positions("start");', r'''positions("start");
    for (unsigned i = 0; i < BurglarsNr; i++)
    {
        uint32_t id = OL_NR(GetNthNode(PersonsList, i));
        printf("crew %u %u %u\n", id, tcGetPersMood(dbGetObject(id)), hasGet(id, Ability_Aufpassen));
    }
    checkpoint();''')
    harness.write_text(text.replace('plPlayerAction();', 'plPlayerAction();\n        checkpoint();'))
    pc.build()
    observed = pc.run(tower, 1)
    if pc.compare(tower, observed) or observed != baseline:
        raise ValueError('instrumentation changed desktop playback')
    return log.read_text(errors='replace').splitlines()


def extract(lines):
    draws, checks, states, crew, messages = [], [], [], [], []
    for line in lines:
        if line.startswith('ticks '):  # stop before the Mafia briefing
            break
        if line.startswith('message '):
            messages.append(line.split(maxsplit=1)[1])
        elif line.startswith('draw '):
            tick, index, lo, hi, value, raw = map(int, line.split()[1:])
            if index == 0:  # discard startup before the scene's srand
                draws.clear()
            if index != len(draws):
                raise ValueError('incomplete scene draw trace')
            draws.append([tick, index, lo, hi, value, raw])
        elif line.startswith('check '):
            checks.append(list(map(int, line.split()[1:])))
        elif line.startswith('state '):
            states.append(list(map(int, line.split()[1:])))
        elif line.startswith('crew '):
            person, mood, ability = map(int, line.split()[1:])
            crew.append([person, mood, None if ability == 0xffffffff else ability])

    stream, warnings, spans = [], [], []
    for check, (tick, person, start, end, warned) in enumerate(checks):
        if spans and spans[-1][0] == person and spans[-1][2] + 1 == tick:
            spans[-1][2] = tick
        else:
            spans.append([person, tick, tick, len(stream)])
        if warned:
            # CheckSurrounding draws PLANING_DERI_WATCHDOG immediately after plSay.
            if draws[end][2:4] != [6, 10]:
                raise ValueError('missing watchdog divisor')
            end += 1
            warnings.append(dict(tick=tick, person=person, check_index=check, lookout_index=len(stream),
                                 draws=draws[start:end]))
        stream.extend(draws[start:end])

    if [row[0] for row in states] != list(range(2121)):
        raise ValueError('incomplete Tower playback')
    samples = {0, 2120}
    for tick, (before, after) in enumerate(zip(states, states[1:]), 1):
        if before[1:] != after[1:]:
            samples.update([tick - 1, tick])
    fields = ['tick', 'scene_index', 'lo', 'hi_exclusive', 'value', 'rand']
    state_fields = ['tick', 'WarningCount', 'DeriTime', 'mood']
    capture = dict(fields=fields, draws=stream, state_fields=state_fields, states=states)
    (BUILD / 'lookout.json').write_text(json.dumps(capture) + '\n')
    digest = hashlib.sha256(json.dumps(stream, separators=(',', ':')).encode()).hexdigest()
    return dict(seed=1, crew_fields=['id', 'mood', 'lookout'], crew=crew,
                span_fields=['person', 'first_tick', 'last_tick', 'lookout_index'], spans=spans,
                checks=len(checks), lookout_draws=len(stream), draw_fields=fields,
                draws_sha256=digest, messages=messages, warnings=warnings, state_fields=state_fields,
                checkpoints=[states[t] for t in sorted(samples)])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--verify-port', action='store_true',
                        help='feed the captured draws to check-tower from genesis/tests/check.py')
    args = parser.parse_args()
    result = extract(replay())
    if result != json.loads(FIXTURE.read_text()):
        print(json.dumps(result, indent=2))
        raise SystemExit(f'SDL trace differs from {FIXTURE}')
    print(f"SDL Tower matched: {result['checks']} checks, {result['lookout_draws']} draws, "
          f"{result['messages']}, final mood {result['checkpoints'][-1][-1]}")
    if args.verify_port:
        draws = json.loads((BUILD / 'lookout.json').read_text())['draws']
        stream = ''.join(f'{tick} {hi-lo} {value-lo}\n' for tick, _, lo, hi, value, _ in draws)
        # check-tower consumes the same draws at 50 Hz and then 60 Hz.
        subprocess.run([BUILD.parent / 'check-tower', '--inject'], input=stream * 2, text=True, check=True)
