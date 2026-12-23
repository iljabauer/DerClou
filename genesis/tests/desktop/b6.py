#!/usr/bin/env python3
"""Replay B6 business scenes against German Profi SDL and compare with frozen observations."""

import argparse
import csv
import difflib
import os
from pathlib import Path
import subprocess
import sys

import compare as pc

HERE = Path(__file__).resolve().parent
ROOT = pc.ROOT


def summarize(rows, dest):
    """Make the fixture convenient for host or emulator result checks."""
    with dest.open('w', encoding='utf8', newline='') as f:
        writer = csv.writer(f, delimiter='\t', lineterminator='\n')
        writer.writerow(('case', 'loc', 'id', 'funds', 'keys', 'flags', 'ticks', 'money', 'day', 'minute',
                         'elapsed', 'polls', 'resident_draws', 'trade_draws', 'matt', 'vendor', 'met',
                         'state', 'motor', 'body', 'tyres', 'color', 'strike', 'buy', 'marc_known', 'sell',
                         'dealer', 'gross', 'share_paid', 'maloya', 'pooly', 'parker', 'unsold'))
        for line in rows:
            tag, *fields = line.split('\t')
            if tag == 'case':
                case, owned, car, dealer = fields, [''] * 3, [''] * 9, [''] * 7
            elif tag == 'ownership':
                owned = fields[1:]
            elif tag == 'car':
                car = fields[2:11]
            elif tag == 'dealer':
                dealer = [*fields[:6], ','.join(fields[6:])]
            elif tag == 'result':
                writer.writerow(case + fields + owned + car + dealer)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true', help='replace b6.tsv after review')
    parser.add_argument('--reuse', action='store_true', help='skip the build for local iteration')
    args = parser.parse_args()
    pc.BUILD = pc.BUILD / 'b6'
    path = pc.BUILD
    path.mkdir(parents=True, exist_ok=True)
    if not args.reuse:
        subprocess.run([sys.executable, '-B', ROOT / 'tools/genesis/convert_market.py',
                        path / 'market_data.h'], cwd=path, check=True)
        game = ROOT / 'genesis/src'
        pc.build(HERE / 'b6.c', (game / 'market.c', '-I', game, '-I', path))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(ROOT / 'gamedata'), HOME=str(path),
               XDG_DATA_HOME=str(path), TMPDIR=str(path), SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software')
    log = path / 'desktop.log'
    with log.open('wb') as out:
        subprocess.run([path / 'play'], cwd=path, env=env, stdout=out, check=True, timeout=90)
    rows = [s[3:] for s in log.read_bytes().decode('cp437').splitlines() if s.startswith('B6\t')]
    if not rows or not rows[-1].startswith('done\t'):
        raise RuntimeError(f'incomplete run; see {log}')
    observed = '\n'.join(rows) + '\n'
    (path / 'actual.tsv').write_text(observed, encoding='utf8')
    summarize(rows, path / 'cases.tsv')
    fixture = HERE / 'b6.tsv'
    if args.record:
        fixture.write_text(observed, encoding='utf8')
        print(f'Recorded {fixture}')
    else:
        expected = fixture.read_text(encoding='utf8')
        if expected != observed:
            print(''.join(difflib.unified_diff(expected.splitlines(True), observed.splitlines(True),
                                                'b6.tsv', 'actual.tsv', n=2)))
            return 1
    print('B6 Profi SDL:', rows[-1].split('\t', 1)[1])


if __name__ == '__main__':
    raise SystemExit(main())
