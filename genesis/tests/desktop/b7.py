#!/usr/bin/env python3
"""Reproduce the German Profi SDL Information trace. Run with python3 -B."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import compare as pc

HERE = Path(__file__).resolve().parent


def compare_panels(ref, executable):
    def decode(text):
        return ' '.join(text.translate(str.maketrans({'ß': 'ss', 'Ü': 'Ue'})).split())

    raw = subprocess.check_output([executable, '--trace']).decode('latin1')
    panels = {}
    for line in raw.translate(str.maketrans({'\x7f': 'ä', '\x80': 'ö', '\x81': 'ü'})).splitlines():
        kind, number, *rows = line.split('\t')
        panels[kind, number] = [row.strip() for row in rows]
    people = looks = items = skills = 0
    for entry in ref['people']:
        if entry[0] == 'synthetic':
            break
        kind, number, *rows = entry
        shown = panels.pop((kind, number))
        if kind == 'look':
            expected = decode(re.sub(r'(\w)-\n(\w)', r'\1\2', '\n'.join(rows)))
            text = decode(' '.join(s for i, s in enumerate(shown) if i % 7))
            assert text == expected, (number, expected, text)
            looks += 1
            continue
        expected = {}
        for row in rows:
            title, value = row.split('=')
            if title != 'Fähigkeiten':
                skills += title.startswith(' ')
                expected[title.strip().lower()] = decode(value)
        fields = {}
        for i, row in enumerate(shown):
            if not i % 7:
                assert row == expected['name'], (number, row)
                fields['name'] = row
            elif row and row != 'Keine besonderen Fähigkeiten.':
                title, value = re.split(r'  +', row)
                fields[title.lower()] = value
        assert fields == expected, (number, fields, expected)
        people += 1
    for entry in ref['loot']:
        if entry[0] != 'RasterObject':
            continue
        kind, number, *rows = entry
        shown = panels.pop((kind, number))
        expected = [decode(s.split('=')[1]) for s in rows]
        fields = [shown[0]] + [r.split()[-1].strip('$') for r in shown[1:4]]
        assert fields == expected, (number, fields, expected)
        items += 1
    assert not panels and (people, looks, items, skills) == (58, 57, 49, 113)
    print(f'Portable panels match {people} sheets, {skills} skills, {looks} descriptions and {items} items.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--reuse', action='store_true')
    parser.add_argument('--panels', type=Path, help='compare the check-information host executable')
    parser.add_argument('--build', type=Path, default=pc.BUILD / 'information')
    args = parser.parse_args()
    pc.BUILD = args.build.resolve()
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    if not args.reuse:
        pc.build(HERE / 'b7.c')
    result = {}
    for mode in ('menu', 'tower', 'people', 'loot', 'buildings'):
        work = pc.BUILD / mode
        work.mkdir(exist_ok=True)
        env = dict(os.environ, HOME=str(work), XDG_DATA_HOME=str(work), TMPDIR=str(work),
                   DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', B7=mode)
        log = work / 'desktop.log'
        with log.open('wb') as out:
            run = subprocess.run([pc.BUILD / 'play'], cwd=work, env=env, stdout=out,
                                 stderr=subprocess.STDOUT, timeout=60)
        rows = [s.decode('cp437')[3:].split('\t') for s in log.read_bytes().split(b'\n')
                if s.startswith(b'B7\t')]
        if run.returncode or not rows or rows[-1] != ['pass']:
            raise RuntimeError(log.read_bytes()[-2000:].decode('cp437'))
        result[mode] = rows
        print(mode, len(rows), 'rows')
    reference = HERE / 'b7.json'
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
                raise ValueError(f'B7 {mode} differs; inspect {pc.BUILD / mode}')
        print('B7 German Profi SDL matches: access, people, abilities, loot and building estimates')
        if args.panels:
            compare_panels(result, args.panels)


if __name__ == '__main__':
    main()
