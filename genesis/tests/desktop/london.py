#!/usr/bin/env python3
"""After building the cartridge, check London exits against the original Profi GO handler."""

import os
import subprocess

import compare as pc


if __name__ == '__main__':
    pc.BUILD = pc.BUILD / 'london'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    pc.build(pc.HERE / 'london.c', (pc.ROOT / 'genesis/src/london.c',
                                  '-I', pc.ROOT / 'build/genesis/project/inc'))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(pc.BUILD),
               XDG_DATA_HOME=str(pc.BUILD), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software')
    result = subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=subprocess.PIPE,
                            check=True, timeout=60)
    line = next((s for s in result.stdout.splitlines() if s.startswith(b'London: ')), None)
    if not line:
        raise RuntimeError('desktop game did not complete the London comparison')
    print(line.decode())
