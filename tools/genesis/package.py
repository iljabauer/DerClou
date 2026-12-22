#!/usr/bin/env python3
"""Prepare local review ZIPs from the final cartridge and the Git index."""

import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from zipfile import BadZipFile, ZipFile, ZipInfo


ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis'
CONTRACT = 'PublicLicenceContract.doc'
CONTRACT_SHA256 = '7d57fbba6b46cea4e371160c17aa4561013324f57f29e800338a9e90c6ec1028'
NOTICES = (CONTRACT, 'PublicLicenceContract.txt', 'cosp-0.8.txt', 'mame.txt',
           'genesis/licenses/README.md', 'genesis/licenses/SGDK.txt',
           'genesis/licenses/MD-Debugger.txt', 'genesis/licenses/Sozobon.txt',
           'genesis/licenses/COPYING3', 'genesis/licenses/COPYING.RUNTIME')
LAUNCHER = ('Play Genesis.command', 'tools/genesis/macos/player.m', 'tools/genesis/macos/Info.plist')
SOURCES = (*NOTICES, *LAUNCHER, 'README.md', 'build-genesis.sh', 'genesis/', 'tools/genesis/*.py',
           'gamedata/', 'src/', 'CMakeLists.txt', 'build-pc.sh', 'build-web.sh',
           'conanfile.txt', 'conan-*.profile')
INSTALL = """Der Clou! - Genesis / Mega Drive Edition
basierend auf der Originalversion von neo Software
Details darüber finden Sie unter www.neo.at

Original: neo Software Produktions GmbH. Credits: cosp-0.8.txt.
LOCAL REVIEW ONLY. Free, noncommercial use. Do not publish these drafts.
Read PublicLicenceContract.doc (original) and PublicLicenceContract.txt
(text copy). See genesis/licenses/README.md and mame.txt for third-party terms.

Installation: extract the binary ZIP, then load DerClou.bin in a compatible
Genesis / Mega Drive emulator or copy it to a compatible flash cartridge.
Use a three-button pad in port 1. Start skips the intro; use the D-pad to
select, A to confirm and B to go back. Press C in the campaign hotel or
final mission menu to view your password. Press C at the title to enter it.
Use A to type, B to erase, C to cancel and Start to continue.
Burglary plans last only for the current mission. No battery is required.
No emulator is supplied.

Developer ZIP: extract separately into an empty directory. To rebuild, use
Python 3.9+, Docker with the pinned SGDK image and ./build-genesis.sh.
Without a cached image Docker may download it. The optional Apple Silicon
launcher is source only. Play Genesis.command may download Genesis Plus GX
for local use; do not redistribute the resulting app. Compare the SHA-256 of
build/genesis/DerClou.bin with this review build:
"""


def validate_rom(rom):
    if not 0x200 < len(rom) <= 0x400000 or len(rom) % 2:
        raise ValueError('invalid unbanked cartridge size')
    if (not rom.startswith(b'SEGA MEGA DRIVE (C)NEO', 0x100)
            or any(not rom.startswith(b'DER CLOU!', p) for p in (0x120, 0x150))):
        raise ValueError('expected a Der Clou! cartridge with neo attribution')
    reset, = struct.unpack_from('>I', rom, 4)
    if reset % 2 or not 0x200 <= reset < len(rom):
        raise ValueError('invalid 68000 reset vector')
    if struct.unpack_from('>II', rom, 0x1A0) != (0, len(rom) - 1):
        raise ValueError('wrong ROM range; use the final, patched DerClou.bin')
    if rom[0x1B0:0x1BC] != b'  ' + bytes(10):
        raise ValueError('expected a ROM-only cartridge header')
    checksum = sum(word for word, in struct.iter_unpack('>H', rom[0x200:])) & 0xFFFF
    if checksum != struct.unpack_from('>H', rom, 0x18E)[0]:
        raise ValueError('cartridge checksum mismatch')


def sources():
    # Read indexed blobs, never working files (including local saves and symlinks).
    env = dict(os.environ, GIT_NO_LAZY_FETCH='1', GIT_ALLOW_PROTOCOL='')
    index = subprocess.check_output(['git', 'ls-files', '-sz', '--', *SOURCES],
                                    cwd=ROOT, env=env)
    files = {}
    for record in index.rstrip(b'\0').split(b'\0'):
        meta, path = record.split(b'\t', 1)
        mode, oid, stage = meta.split()
        name = path.decode('utf-8')
        if stage != b'0' or mode not in (b'100644', b'100755'):
            raise ValueError(f'not a resolved regular file: {name}')
        if Path(name).suffix.lower() in ('.bin', '.so', '.dylib', '.dll', '.exe', '.zip', '.srm'):
            raise ValueError(f'unexpected binary in source set: {name}')
        files[name] = (int(mode, 8), oid)
    required = (*NOTICES, *LAUNCHER, 'build-genesis.sh', 'genesis/src/main.c', 'genesis/src/boot/rom_head.c',
                'genesis/src/password.c', 'genesis/src/password.h', 'genesis/src/password_ui.c',
                'tools/genesis/convert_dialogue.py', 'gamedata/PICTURES/MENU.FNT', 'gamedata/SOUNDS/TITLE.BK')
    for name in required:
        if name not in files:
            raise ValueError(f'missing indexed file: {name}')

    with subprocess.Popen(['git', 'cat-file', '--batch'], cwd=ROOT, env=env,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as git:
        for name, (mode, oid) in sorted(files.items()):
            git.stdin.write(oid + b'\n')
            git.stdin.flush()
            header = git.stdout.readline().split()
            if header[:2] != [oid, b'blob']:
                raise ValueError(f'missing local blob: {name}')
            data = git.stdout.read(int(header[2]))
            if git.stdout.read(1) != b'\n' or data.startswith(b'version https://git-lfs.github.com/spec/'):
                raise ValueError(f'incomplete source data: {name}')
            if not data and name in required:
                raise ValueError(f'empty indexed file: {name}')
            yield name, data, mode
        git.stdin.close()
        if git.wait():
            raise ValueError('failed to read Git index contents')


def add(archive, name, data, mode=0o100644):
    # ZipInfo defaults to 1980-01-01 and ZIP_STORED (no zlib version dependency).
    entry = ZipInfo(name)
    entry.create_system = 3
    entry.external_attr = mode << 16
    archive.writestr(entry, data)


def validate_notices(path):
    # Check the completed archive, not an unstaged working-tree copy.
    with ZipFile(path) as archive:
        names = archive.namelist()
        for name in NOTICES:
            if names.count(name) != 1 or not archive.getinfo(name).file_size:
                raise ValueError(f'{path.name}: missing, empty or duplicate notice: {name}')
        if hashlib.sha256(archive.read(CONTRACT)).hexdigest() != CONTRACT_SHA256:
            raise ValueError(f'{path.name}: {CONTRACT} does not match the original DOC (SHA-256)')


def package():
    rom = (BUILD / 'DerClou.bin').read_bytes()
    validate_rom(rom)
    install = (INSTALL + hashlib.sha256(rom).hexdigest() + '\n').encode('utf-8')
    output = BUILD / 'packages'
    output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        binary = Path(temp) / 'DerClou-Genesis-binary.zip'
        developer = Path(temp) / 'DerClou-Genesis-developer.zip'
        with ZipFile(binary, 'w') as player, ZipFile(developer, 'w') as dev:
            add(player, 'INSTALL.txt', install)
            add(dev, 'INSTALL.txt', install)
            add(player, 'DerClou.bin', rom)
            for name, data, mode in sources():
                add(dev, name, data, mode)
                if name in NOTICES:
                    add(player, name, data, mode)

        sums = Path(temp) / 'SHA256SUMS'
        with sums.open('wb') as manifest:
            for path in (binary, developer):
                validate_notices(path)
                digest = hashlib.sha256()
                with path.open('rb') as stream:
                    for block in iter(lambda: stream.read(1024 * 1024), b''):
                        digest.update(block)
                manifest.write(f'{digest.hexdigest()}  {path.name}\n'.encode('ascii'))
        for path in (binary, developer, sums):
            path.replace(output / path.name)
    print(f'Local review only: {output} (original DOC verified in both ZIPs; do not publish)')
    print('Developer sources from Git index only. Verify a clean rebuild against the ROM hash.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.parse_args()
    try:
        package()
    except (OSError, ValueError, BadZipFile, subprocess.CalledProcessError) as error:
        parser.exit(1, f'Packaging failed: {error}\n')
