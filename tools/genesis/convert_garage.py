#!/usr/bin/env python3
"""Extract German garage service choices, prices, colours and progress sheets."""

import argparse
from pathlib import Path

from convert_story import glyphs, literal, sections
from convert_talk import prose, wrapped


def generate(path):
    business = sections('BUSINESD')
    sheets = sections('PRESENTD')
    colours = sections('TCMAINED')['enum_ColorE']
    if len(colours) != 10 or len(business['GARAGE']) != 6:
        raise ValueError('Unexpected garage options')
    with path.open('w', encoding='ascii') as out:
        out.write('// Generated from German Profi BUSINESD, PRESENTD and TCMAINED.\n')

        def table(name, rows):
            out.write(f'static const char *const {name}[] = {{\n')
            for row in rows:
                out.write('    ' + literal(row) + ',\n')
            out.write('};\n')

        for key in ('GARAGE', 'LACKIEREN_ANT', 'GENERAL_OVERHOUL_QUEST'):
            table(key, [wrapped(row.removeprefix('*'), 36) for row in business[key]])
        table('paints', [glyphs(row) for row in colours + [business['NO_CHOICE'][0][1:]]])
        for key in ('TotalRepair', 'BodyRepair', 'TyreRepair', 'MotorRepair'):
            table(key, [glyphs(row) for row in sheets[key]])
        for key in ('GENERAL_OVERHOUL', 'LACKIEREN', 'JAGUAR_COLOR', 'REP_READY',
                    'REPAIR_HERE', 'NO MONEY', 'ES GEHT UM..'):
            # Reserve five columns during reflow for a decimal price.
            value = wrapped(prose(business[key]).replace('%ld', '@@@@@')).replace('@@@@@', '@')
            name = key.rstrip('.').replace(' ', '_')
            out.write(f'static const char {name}[] = {literal(value)};\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    generate(parser.parse_args().path)
