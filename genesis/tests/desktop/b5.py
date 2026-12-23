#!/usr/bin/env python3
"""Compare German Profi SDL phone calls, recruitment and share calculations."""
import argparse
import json
import os
from pathlib import Path
import subprocess

import compare as pc

HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true', help='overwrite reference trace')
    parser.add_argument('--reuse', action='store_true', help='reuse executable')
    args = parser.parse_args()
    pc.BUILD = pc.BUILD / 'phone'
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    src = pc.ROOT / 'genesis/src'
    if not args.reuse:
        pc.build(HERE / 'b5.c', extra=['-I', pc.ROOT / 'build/genesis/project/inc',
                                      '-I', src, src / 'market.c'])
    result = {}
    for mode in ('access', 'offers', 'marc', 'edges'):
        work = pc.BUILD / mode
        work.mkdir(exist_ok=True)
        env = dict(os.environ, HOME=str(work), XDG_DATA_HOME=str(work), TMPDIR=str(work),
                   DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', B5=mode)
        log = work / 'desktop.log'
        with log.open('wb') as out:
            run = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                                 stderr=subprocess.STDOUT, timeout=60)
        rows = [s.decode('cp437')[3:].split('\t') for s in log.read_bytes().split(b'\n')
                if s.startswith(b'B5\t')]
        if run.returncode or not rows or rows[-1] != ['pass']:
            raise RuntimeError(log.read_bytes()[-2000:].decode('cp437'))
        result[mode] = rows
        print(mode, len(rows), 'rows')
    reference = HERE / 'b5.json'
    if args.record:
        sections = []
        for mode, rows in result.items():
            contents = ',\n'.join('    ' + json.dumps(row, ensure_ascii=False) for row in rows)
            sections.append(f'  "{mode}": [\n{contents}\n  ]')
        reference.write_text('{\n' + ',\n'.join(sections) + '\n}\n', encoding='utf8')
    else:
        expected = json.loads(reference.read_text(encoding='utf8'))
        for mode, rows in result.items():
            if rows != expected[mode]:
                raise ValueError(f'B5 {mode} differs; inspect {pc.BUILD / mode}')
        print('B5: German Profi calls, offers, sympathy, organization and market checks matched')


if __name__ == '__main__':
    main()
