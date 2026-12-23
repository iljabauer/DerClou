#!/usr/bin/env python3
"""After building the cartridge, compare observation against the original Profi SDL game."""

from itertools import zip_longest
import os
import subprocess

import compare as pc


def compare(lines):
    # CP437 -> MENU.FNT. INVESTID uses uppercase Ü inside some words.
    desktop = str.maketrans({'ß': 'ss', 'Ö': 'Oe', 'Ü': 'ü'})
    hud = str.maketrans({'\177': 'ä', '\200': 'ö', '\201': 'ü'})
    events = draws = cases = 0
    for line in lines:
        if line.startswith(b'case '):
            case = line.decode()
            expected, actual = [], []
        elif line.startswith(b'SDL '):
            expected.append(line[4:].decode('cp437').translate(desktop))
        elif line.startswith(b'HOST '):
            actual.append(line[5:].decode('latin1').translate(hud))
            if line.startswith(b'HOST end '):
                for a, b in zip_longest(expected, actual):
                    if a != b:
                        raise RuntimeError(f'{case}: desktop {a!r}, cartridge {b!r}')
                fields = line.split()
                cases += 1
                events += int(fields[5])
                draws += int(fields[6])
    if (cases != 117 or b'done 26' not in lines or
            sum(row.startswith(b'Planning ') for row in lines) != 4 or
            b'Tower: direct plan, watch and return to Southampton matched' not in lines):
        raise RuntimeError('incomplete desktop observation run')
    print(f'Observation: {cases} cases, {events} events and {draws} strike draws matched')


if __name__ == '__main__':
    pc.BUILD = pc.BUILD / 'observation'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    src = pc.ROOT / 'genesis/src'
    modules = ['observation', 'observation_data', 'campaign', 'residents', 'market', 'narrative']
    pc.build(pc.HERE / 'observation.c', (*(src / f'{m}.c' for m in modules),
                                        pc.HERE.parent / 'portrait.c', '-I', src,
                                        '-I', pc.ROOT / 'build/genesis/project/inc'))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(pc.BUILD),
               XDG_DATA_HOME=str(pc.BUILD), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software')
    log = pc.BUILD / 'desktop.log'
    with log.open('wb') as output:
        subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=output,
                       check=True, timeout=180)
    compare(log.read_bytes().splitlines())
