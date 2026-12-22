#!/usr/bin/env python3
"""Compare all generated car overlays with the Profi SDL parking-lot pictures."""

import os
import subprocess
import sys

import compare as pc


if __name__ == '__main__':
    pc.BUILD = pc.BUILD / 'cars'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, '-B', pc.ROOT / 'tools/genesis/convert_cars.py',
                    pc.BUILD / 'car_art.h'], cwd=pc.BUILD, check=True)
    pc.build(pc.HERE / 'cars.c', ('-I', pc.BUILD))
    env = dict(os.environ, DERCLOU_ROOTDIR=str(pc.ROOT / 'gamedata'), HOME=str(pc.BUILD),
               XDG_DATA_HOME=str(pc.BUILD), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               SDL_RENDER_DRIVER='software')
    result = subprocess.run([pc.BUILD / 'play'], cwd=pc.BUILD, env=env, stdout=subprocess.PIPE,
                            check=True, timeout=60)
    line = next((s for s in result.stdout.splitlines() if s.startswith(b'Cars: ')), None)
    if not line:
        raise RuntimeError('desktop game did not complete the car overlay comparison')
    print(line.decode())
