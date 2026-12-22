#!/usr/bin/env python3
"""Compare Profi tool sheets and Mary's explanations with the generated cartridge tables."""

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
        elif line.startswith(b'HOST '):
            table = actual
            row = line[5:].decode('latin1').translate(hud)
        else:
            continue
        key, data = row.split('\t', 1)
        if key in table:
            raise RuntimeError(f'duplicate tool: {key}')
        if key.startswith('info '):
            # Desktop enum labels are indented. Preserve the order of every row.
            fields = data.split('\t')
            table[key] = [field.lstrip() for field in fields] if table is expected else fields
        else:
            name, text = data.split('\t', 1)
            # Tabs preserve original line breaks. Join split words but keep
            # compound hyphens before capitals (e.g. 15-Watt-Lötkolben).
            if table is expected:
                text = re.sub(r'- *\t(?=[a-z])', '', text)
            table[key] = name, ' '.join(re.sub(r'- *\t', '-', text).split())
    if b'speaker 136 Mary Bolton' not in lines or b'done 26' not in lines:
        raise RuntimeError('incomplete desktop tool comparison')
    tools = range(9501, 9529)
    sheets = {f'info {tool}' for tool in tools}
    descriptions = {f'text {tool}' for tool in tools if tool not in (9501, 9525)}
    for source, table in [('desktop', expected), ('cartridge', actual)]:
        difference = table.keys() ^ (sheets | descriptions)
        if difference:
            raise RuntimeError(f'{source}: missing or unexpected entries: {sorted(difference)}')
    for tool, entry in expected.items():
        if entry != actual[tool]:
            raise RuntimeError(f'{tool}: desktop {entry!r}, cartridge {actual[tool]!r}')
    rows = [field for key in sheets for field in expected[key]]
    required = sum(field.startswith(('needs=', 'or=')) for field in rows)
    targets = sum(':' in field for field in rows)
    print(f"Tools: {len(sheets)} InitToolPresent sheets ({required} equipment requirements, "
          f"{rows.count('skill=')} skills, {targets} target times), Mary Bolton and "
          f"{len(descriptions)} TOOLSD explanations matched")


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
