#!/usr/bin/env python3
"""Compare German Profi SDL and cartridge cue selection with controlled draws."""
import os
from pathlib import Path
import struct
import subprocess

import compare as pc


def check_samples():
    # Compare mapped ROM samples with the duration in each source VOC header.
    # The bells are streamed separately by intro.c.
    folder = pc.ROOT / 'gamedata/SAMPLES'
    build = pc.ROOT / 'build/genesis'
    rom = (build / 'DerClou.bin').read_bytes()
    aliases = {'KNOCK': 'KLOPFEN', 'ALARM': 'SIRENE', 'POLICE': 'MARTHORN',
               'CAR': 'FLUCHT', 'BLAST': 'EXPLOSIO'}
    linked = {}
    for row in (build / 'project/out/symbol.txt').read_text().splitlines():
        fields = row.split()
        if len(fields) == 3 and fields[2].startswith('pcm_'):
            cue = fields[2].split('.')[0][4:]
            linked[aliases.get(cue, cue)] = int(fields[0], 16)
    if set(linked) != {p.stem for p in folder.glob('*.VOC')} - {'CHURCH'}:
        raise ValueError('incomplete VOC inventory')
    sizes = {}
    for name, pos in linked.items():
        voc = (folder / (name + '.VOC')).read_bytes()
        count = (len(voc) - 33) * (256 - voc[30]) * 6000 // 1000000
        data = rom[pos:pos + count]
        if not (len(data) == count <= 65535 and data[0] == data[-1] == 128 and len(set(data)) > 50):
            raise ValueError(f'{name}: bad ROM data or truncated effect')
        sizes[name] = count
    # Actual 68000 Sample table, in effects.h order, including unaligned byte data.
    order = ('KLOPFEN', 'SIRENE', 'MARTHORN', 'FLUCHT', 'TAXI', 'RING', 'EXPLOSIO',
             'BRILLE', 'STREICH', 'DARTH', 'BIRTHD1', 'BIRTHD2', 'WC')
    table = b''.join(struct.pack('>IH', linked[key], sizes[key]) for key in order)
    if table not in rom:
        raise ValueError('wrong playback order or length in ROM sample table')
    print(f'E4: {len(linked)} original VOCs, {sum(sizes.values())} bytes at 6000 Hz')


if __name__ == '__main__':
    check_samples()
    pc.BUILD = pc.BUILD / 'e4'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    src = pc.ROOT / 'genesis/src'
    (pc.BUILD / 'genesis.h').write_text('/* Cue selection uses no SGDK devices. */\n')
    pc.build(Path(__file__).with_suffix('.c').resolve(),
             (src / 'london.c', '-I', src, '-I', pc.ROOT / 'build/genesis/project/inc', '-I', pc.BUILD))
    env = dict(os.environ, HOME=str(pc.BUILD), XDG_DATA_HOME=str(pc.BUILD),
               DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software')
    for hz in (60, 50):
        env.pop('PAL_CUES', None)
        if hz == 50:
            env['PAL_CUES'] = '1'
        output = subprocess.check_output([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, timeout=60)
        result, = [s for s in output.splitlines() if s.startswith(b'E4:')]
        if not result.startswith(f'E4: {hz} Hz,'.encode()):
            raise RuntimeError('wrong refresh rate')
        print(result.decode())
