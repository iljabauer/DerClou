#!/usr/bin/env python3
"""Record kiosk plans in the original Profi editor, then play the saved tracks."""

import os
import subprocess

import compare as pc


if __name__ == '__main__':
    pc.BUILD = pc.ROOT / 'build/genesis/kiosk-reference'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    pc.build(pc.HERE / 'kiosk.c')
    for route in ('register', 'safe', 'both', 'handoff', 'axe', 'cigars', 'empty'):
        directory = pc.BUILD / route
        directory.mkdir(exist_ok=True)
        env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(directory),
                   XDG_DATA_HOME=str(directory), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                   SDL_RENDER_DRIVER='software', ROUTE=route)
        log = directory / 'desktop.log'
        with log.open('wb') as f:
            result = subprocess.run([pc.BUILD / 'play'], cwd=directory, env=env, stdout=f,
                                    stderr=subprocess.STDOUT, timeout=60)
        lines = log.read_text(errors='replace').splitlines()
        summary = [line for line in lines if line.startswith('Kiosk: ')]
        if result.returncode or len(summary) != 1:
            raise RuntimeError(f'{route}: see {log}\n' + '\n'.join(lines[-10:]))
        print(summary[0])
