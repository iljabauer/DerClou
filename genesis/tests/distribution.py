#!/usr/bin/env python3
"""Rebuild the local developer ZIP with the pinned toolchain and compare ROMs."""

import hashlib
from pathlib import Path
import subprocess
import tempfile
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis'
PACKAGES = BUILD / 'packages'


def verify():
    rom = (BUILD / 'DerClou.bin').read_bytes()
    digest = hashlib.sha256(rom).hexdigest()
    with tempfile.TemporaryDirectory(dir=PACKAGES) as directory:
        tree = Path(directory)
        with ZipFile(PACKAGES / 'DerClou-Genesis-developer.zip') as source:
            source.extractall(tree)
        with ZipFile(PACKAGES / 'DerClou-Genesis-binary.zip') as binary:
            if binary.read('DerClou.bin') != rom:
                raise ValueError('binary ZIP differs from the current cartridge')
            for name in binary.namelist():
                if name != 'DerClou.bin' and binary.read(name) != (tree / name).read_bytes():
                    raise ValueError(f'packages disagree on {name}')
        if digest not in (tree / 'INSTALL.txt').read_text(encoding='utf-8'):
            raise ValueError('INSTALL.txt does not identify this build')
        # zipfile extraction does not restore executable bits. Invoke sh directly.
        subprocess.run(['sh', 'build-genesis.sh'], cwd=tree, check=True)
        if (tree / 'build/genesis/DerClou.bin').read_bytes() != rom:
            raise ValueError('developer package did not reproduce the cartridge')
    print(f'Byte-identical developer rebuild and binary ZIP: {digest}')


if __name__ == '__main__':
    verify()
