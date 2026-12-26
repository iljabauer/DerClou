#!/usr/bin/env python3
"""Reproduce the German Profi story branches with controlled SDL inputs."""
import argparse
import os
from pathlib import Path
import subprocess
import compare as pc
from difflib import unified_diff

HERE = Path(__file__).resolve().parent


def portable(executable, fixture):
    # BuckinghamPlansFound is an INVESTIGATIONS cue, displayed separately
    # by chapters.c along with its dossier. Compare all STORY_0/1 cues.
    expected, guests = [], []
    for line in fixture.read_text().splitlines():
        mode, kind, *fields = line.split('\t')
        if kind == 'say' and fields[3] != 'BuckinghamPlansFound':
            expected.append(' '.join([mode, kind, *fields[2:]]))
        if kind == 'guest':
            guests.append(int(fields[0]))
    lines = subprocess.check_output([executable], text=True).splitlines()
    actual = [line for line in lines if ' say ' in line]
    moved = [int(line.split()[-1]) for line in lines if ' guest ' in line]
    assert sorted(guests) == sorted(moved) and moved == [9840, 9825, 9844]
    if expected != actual:
        raise ValueError('\n'.join(unified_diff(expected, actual, 'SDL', 'host', lineterm='')))
    print(f'E1: {len(actual)} German speech keys, portraits and story files match; guests {moved}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--portable', type=Path)
    args = parser.parse_args()
    fixture = HERE / 'e1.tsv'
    if args.portable:
        return portable(args.portable, fixture)
    pc.BUILD /= 'story'
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    pc.build(HERE / 'e1.c')
    rows = []
    for mode in ('solo', 'love', 'family', 'fail', 'special'):
        work = pc.BUILD / mode
        work.mkdir(exist_ok=True)
        env = dict(os.environ, HOME=str(work), XDG_DATA_HOME=str(work), TMPDIR=str(work),
                   DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', E1=mode)
        log = work / 'desktop.log'
        with log.open('wb') as out:
            p = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                               stderr=subprocess.STDOUT, timeout=30)
        lines = [mode + s[2:] for s in log.read_text('cp437').splitlines() if s.startswith('E1\t')]
        if p.returncode or not lines or lines[-1] != mode + '\tpass':
            raise RuntimeError(log.read_bytes()[-1600:].decode('cp437'))
        rows.extend(lines)
    actual = '\n'.join(rows) + '\n'
    if args.record:
        fixture.write_text(actual)
    elif actual != fixture.read_text():
        raise ValueError(f'SDL story trace changed; inspect {pc.BUILD}')
    print(f'E1 German Profi SDL: {len(rows)} rows')


if __name__ == '__main__':
    main()
