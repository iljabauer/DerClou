#!/usr/bin/env python3
"""Compare Mary's original Profi tool explanations with the generated cartridge tables."""

import os
import re
import subprocess
import sys

import compare as pc


def compare(lines):
    desktop = str.maketrans({'ß': 'ss', 'Ä': 'Ae', 'Ö': 'Oe', 'Ü': 'Ue'})
    hud = str.maketrans({'\177': 'ä', '\200': 'ö', '\201': 'ü'})
    expected, actual = {}, {}
    for line in lines:
        if line.startswith(b'SDL '):
            table = expected
            row = line[4:].decode('cp437').translate(desktop)
            # Tabs preserve original line breaks. Join split words but keep
            # compound hyphens before capitals (e.g. 15-Watt-Lötkolben).
            row = re.sub(r'- *\t(?=[a-z])', '', row)
        elif line.startswith(b'HOST '):
            table = actual
            row = line[5:].decode('latin1').translate(hud)
        else:
            continue
        key, text = row.split('\t', 1)
        number, name = key.split(' ', 1)
        tool = int(number)
        if tool in table:
            raise RuntimeError(f'duplicate tool: {key}')
        table[tool] = name, ' '.join(re.sub(r'- *\t', '-', text).split())
    if b'speaker 136 Mary Bolton' not in lines or b'done 26' not in lines:
        raise RuntimeError('incomplete desktop tool comparison')
    if expected.keys() != actual.keys() or expected.keys() != set(range(9502, 9529)) - {9525}:
        raise RuntimeError(f'unexpected stock: desktop {sorted(expected)}, cartridge {sorted(actual)}')
    for tool, entry in expected.items():
        if entry != actual[tool]:
            raise RuntimeError(f'{tool}: desktop {entry!r}, cartridge {actual[tool]!r}')
    print(f'Tools: Mary Bolton and {len(expected)} TOOLSD explanations matched')


if __name__ == '__main__':
    pc.BUILD = pc.BUILD / 'tools'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    for table, header in [('market', 'market_data.h'), ('tools', 'tool_text.h')]:
        subprocess.run([sys.executable, '-B', pc.ROOT / f'tools/genesis/convert_{table}.py',
                        pc.BUILD / header], cwd=pc.BUILD, check=True)
    pc.build(pc.HERE / 'tools.c', (pc.ROOT / 'genesis/src/market.c', '-I', pc.BUILD))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(pc.BUILD),
               XDG_DATA_HOME=str(pc.BUILD), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software')
    log = pc.BUILD / 'desktop.log'
    with log.open('wb') as output:
        subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=output,
                       check=True, timeout=60)
    compare(log.read_bytes().splitlines())
