#!/usr/bin/env python3
"""Validate both local ZIPs, then rebuild the cartridge with the pinned toolchain."""

import argparse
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
BINARY = PACKAGES / 'DerClou-Genesis-binary.zip'
DEVELOPER = PACKAGES / 'DerClou-Genesis-developer.zip'
SUMS = PACKAGES / 'SHA256SUMS'


def file_digest(path):
    checksum = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            checksum.update(block)
    return checksum.hexdigest()


def verify(*, rebuild=True):
    rom = (BUILD / 'DerClou.bin').read_bytes()
    digest = hashlib.sha256(rom).hexdigest()
    package.validate_rom(rom)
    manifest = ''
    for path in (BINARY, DEVELOPER):
        package.validate_notices(path)
        manifest += f'{file_digest(path)}  {path.name}\n'
    if SUMS.read_text('ascii') != manifest:
        raise ValueError('package hashes do not match SHA256SUMS')
    with ZipFile(DEVELOPER) as source, ZipFile(BINARY) as binary:
        expected = {'INSTALL.txt'}
        for name, data, mode in package.sources():
            expected.add(name)
            if source.read(name) != data or source.getinfo(name).external_attr >> 16 != mode:
                raise ValueError(f'developer ZIP differs from the index: {name}')
        if sorted(source.namelist()) != sorted(expected):
            raise ValueError('unexpected or duplicate developer ZIP entries')
        if sorted(binary.namelist()) != sorted((*package.NOTICES, 'INSTALL.txt', 'DerClou.bin')):
            raise ValueError('unexpected or duplicate binary ZIP entries')
        if binary.read('DerClou.bin') != rom:
            raise ValueError('binary ZIP differs from the current cartridge')
        for name in (*package.NOTICES, 'INSTALL.txt'):
            if binary.read(name) != source.read(name):
                raise ValueError(f'packages disagree on {name}')
        install = source.read('INSTALL.txt').decode('utf-8')
        if install.splitlines()[1:3] != ['basierend auf der Originalversion von neo Software',
                                        'Details darüber finden Sie unter www.neo.at']:
            raise ValueError('installation notices missing or changed')
        if install != package.INSTALL + digest + '\n':
            raise ValueError('INSTALL.txt differs from the instructions or ROM digest for this build')
        if not rebuild:
            print(f'Archive checks passed; rebuild skipped: {digest}')
            return
        with tempfile.TemporaryDirectory(dir=PACKAGES) as directory:
            tree = Path(directory)
            source.extractall(tree)
            # zipfile extraction does not restore executable bits. Invoke sh directly.
            subprocess.run(['sh', 'build-genesis.sh'], cwd=tree, check=True)
            if (tree / 'build/genesis/DerClou.bin').read_bytes() != rom:
                raise ValueError('developer package did not reproduce the cartridge')
    print(f'Byte-identical developer rebuild and binary ZIP: {digest}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archives-only', action='store_true',
                        help='check archives offline without extracting or executing the developer ZIP')
    verify(rebuild=not parser.parse_args().archives_only)
