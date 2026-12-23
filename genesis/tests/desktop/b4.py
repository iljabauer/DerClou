#!/usr/bin/env python3
"""Reproduce the German SDL B4 trace. Run with python3 -B from the repository."""
import argparse
import json
import os
from pathlib import Path
import subprocess

import compare as pc

HERE = Path(__file__).resolve().parent

JOB = dict(building=509006, knowledge=255, actors=[
    dict(id=9801, actions=[
        [1,108,2], [1,2,4], [5,45,140046,9510], [1,33,4], [1,57,2],
        [1,30,4], [1,126,1], [1,1,4], [5,195,140071,9510], [6,9,140071,9618],
        [2,117], [1,3,1], [5,66,508500,9501], [1,3,2], [1,1,8],
        [1,126,2], [1,30,8], [1,57,1], [1,35,8], [1,80,1]]),
    dict(id=9840, actions=[[1,18,2]])])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--reuse', action='store_true')
    parser.add_argument('--build', type=Path, default=pc.BUILD / 'conversation')
    args = parser.parse_args()
    pc.BUILD = args.build.resolve()
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    if not args.reuse:
        pc.build(HERE / 'b4.c')
    result = {'job': JOB}
    for mode in ('before', 'after', 'business'):
        work = pc.BUILD / mode
        work.mkdir(exist_ok=True)
        (work / 'job.pln').write_text(pc.plan(JOB))
        env = dict(os.environ, HOME=str(work), XDG_DATA_HOME=str(work), TMPDIR=str(work),
                   DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', B4=mode)
        log = work / 'desktop.log'
        with log.open('wb') as out:
            run = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                                 stderr=subprocess.STDOUT, timeout=60)
        rows = [s.decode('cp437')[3:].split('\t') for s in log.read_bytes().split(b'\n')
                if s.startswith(b'B4\t')]
        if run.returncode or not rows or rows[-1] != ['pass']:
            raise RuntimeError(log.read_bytes()[-2000:].decode('cp437'))
        result[mode] = rows
        print(mode, len(rows), 'rows')
    reference = HERE / 'b4.json'
    if args.record:
        # One record per line for readable diffs of individual questions and choices.
        sections = ['  "job": ' + json.dumps(JOB)]
        for mode, rows in result.items():
            if mode != 'job':
                contents = ',\n'.join('    ' + json.dumps(row, ensure_ascii=False) for row in rows)
                sections.append(f'  "{mode}": [\n{contents}\n  ]')
        reference.write_text('{\n' + ',\n'.join(sections) + '\n}\n', encoding='utf8')
    else:
        expected = json.loads(reference.read_text(encoding='utf8'))
        for mode, rows in result.items():
            if rows != expected[mode]:
                raise ValueError(f'B4 {mode} differs; inspect {pc.BUILD / mode}')
        print('B4 German Profi SDL matches: Look, Talk, offers, grave replay, hotel sale')


if __name__ == '__main__':
    main()
