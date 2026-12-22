#!/usr/bin/env python3
"""Rebuild the local developer ZIP with the pinned toolchain and compare ROMs."""

import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/genesis'))
import package

BUILD = ROOT / 'build/genesis'
PACKAGES = BUILD / 'packages'


def verify():
    rom = (BUILD / 'DerClou.bin').read_bytes()
    digest = hashlib.sha256(rom).hexdigest()
    package.validate_rom(rom)
    binary_path = PACKAGES / 'DerClou-Genesis-binary.zip'
    source_path = PACKAGES / 'DerClou-Genesis-developer.zip'
    manifest = ''
    for path in (binary_path, source_path):
        package.validate_notices(path)
        with path.open('rb') as stream:
            checksum = hashlib.sha256()
            for block in iter(lambda: stream.read(1024 * 1024), b''):
                checksum.update(block)
        manifest += f'{checksum.hexdigest()}  {path.name}\n'
    if (PACKAGES / 'SHA256SUMS').read_text('ascii') != manifest:
        raise ValueError('package hashes do not match SHA256SUMS')
    with tempfile.TemporaryDirectory(dir=PACKAGES) as directory:
        tree = Path(directory)
        with ZipFile(source_path) as source:
            expected = {'INSTALL.txt'}
            for name, data, mode in package.sources():
                expected.add(name)
                if source.read(name) != data or source.getinfo(name).external_attr >> 16 != mode:
                    raise ValueError(f'developer ZIP differs from the index: {name}')
            if sorted(source.namelist()) != sorted(expected):
                raise ValueError('unexpected or duplicate developer ZIP entries')
            source.extractall(tree)
        with ZipFile(binary_path) as binary:
            if sorted(binary.namelist()) != sorted((*package.NOTICES, 'INSTALL.txt', 'DerClou.bin')):
                raise ValueError('unexpected or duplicate binary ZIP entries')
            if binary.read('DerClou.bin') != rom:
                raise ValueError('binary ZIP differs from the current cartridge')
            for name in binary.namelist():
                if name != 'DerClou.bin' and binary.read(name) != (tree / name).read_bytes():
                    raise ValueError(f'packages disagree on {name}')
        install = (tree / 'INSTALL.txt').read_text(encoding='utf-8').splitlines()
        if install[1:3] != ['basierend auf der Originalversion von neo Software',
                           'Details darüber finden Sie unter www.neo.at']:
            raise ValueError('installation notices missing or changed')
        if digest != install[-1]:
            raise ValueError('INSTALL.txt does not identify this build')
        # zipfile extraction does not restore executable bits. Invoke sh directly.
        subprocess.run(['sh', 'build-genesis.sh'], cwd=tree, check=True)
        if (tree / 'build/genesis/DerClou.bin').read_bytes() != rom:
            raise ValueError('developer package did not reproduce the cartridge')
    print(f'Byte-identical developer rebuild and binary ZIP: {digest}')


if __name__ == '__main__':
    verify()
