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
# Reviewed copies, including original line endings. Recheck provenance before
# updating a digest. The project's own explanatory README can change separately.
NOTICE_SHA256 = {
    'PublicLicenceContract.doc': '7d57fbba6b46cea4e371160c17aa4561013324f57f29e800338a9e90c6ec1028',
    'PublicLicenceContract.txt': 'ed7d2e12c631649826af5cf1ecd589f6f6d82a210c83fc10edb55fe123ef12af',
    'cosp-0.8.txt': '6ee6a6dd6c7edecb53cc47c92e90e4adb6e3b5e85d21687cd4db7175ff6802ae',
    'mame.txt': '7f496e419e20eec2434f15e53d079a123f9a971c8e5c6784aec3b1097b052aae',
    'genesis/licenses/SGDK.txt': '991fa8411c28f7aa81d522dc44ad5dec40a5d84ee158f3455d5f09e33c04a8d6',
    'genesis/licenses/MD-Debugger.txt': '0ba819d3d65f9173d9fb9b6814f14afc56fc81989f0c549ecc8a24d1e0d54425',
    'genesis/licenses/Sozobon.txt': '1729208ff2be712af7d081d10bc3dca7e5cb2ae3151ed154876703347710bb00',
    'genesis/licenses/COPYING3': '8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903',
    'genesis/licenses/COPYING.RUNTIME': '9d6b43ce4d8de0c878bf16b54d8e7a10d9bd42b75178153e3af6a815bdc90f74',
}
NOTICES = (*NOTICE_SHA256, 'genesis/licenses/README.md')
MXR = ('src/sound/mxr.c', 'src/sound/mxr.h', 'src/sound/mxr_hsc.c',
       'src/sound/mxr_voc.c', 'src/sound/mxr_wav.c')
MXR_NOTICE = b"""** Copyright (c) 2017 by Oliver Gantert.
**
** Permission is given by the author to use this version of MXR freely,
** provided that the message "Copyright (c) 2017 by Oliver Gantert" in this
** and associated files is not changed or removed."""
LAUNCHER = ('Play Genesis.command', 'tools/genesis/macos/player.m', 'tools/genesis/macos/Info.plist',
            'tools/genesis/macos/README.md')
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
Use a six-button pad in port 1. Start skips the intro; use the D-pad to
select, A to confirm and B to go back. In the hotel room C waits an hour.
Press B to open the hotel menu. There or on a final mission menu, press C
to view your password. Copy every page with Left/Right and close with A.
Press C at the title to enter it. Use A to type, B to erase, C to cancel
and Start to submit.

From Victoria Station walk to Holland Street and the Ugley Dog Hotel.
Claim Mark Goldberg's reservation. After the call home, return to Holland
Street and enter Fat Man's. Accept Briggs's offer and return to your room.
After the letter and credits, press B and choose London erkunden. Walk
back to Fat Man's, press Y and offer Justin White a Job for two. Accept
her share. Take a taxi from Holland Street to Watling Street and buy a
Brecheisen (crowbar) from Mary for £6. Return to your room
via Holland Street and press B. Choose Objekt planen, the kiosk and
Fahrer, then confirm Justin. Start opens the planner. For later London
jobs, rehire a driver and select a car under Fluchtwagen.
When buying tools or cars, Start previews the item. Press A to finish
Mary's explanation and see tool requirements. Left/Right changes detail
pages. B goes back. Press A on the purchase list to buy.
In the planner, the D-pad records steps. X/Y cycle nearby targets.
A records the suggested action. Z lists actions, tools and loot. Use the
D-pad to browse, A to confirm and B to cancel. C opens crew commands,
B undoes. Choose Warten, then Z to adjust a wait by seconds (Up/Down)
or ticks (Right/Left). Face up at X 90, Y 86 to open the kiosk safe.
Start opens review. A switches tracks, X/Y jump between actions, C and Z
go to the beginning and end. Left/Right move one tick, Up/Down one second.
B returns to editing. Start asks to begin. B or C cancels. A commits
even an empty plan. In London this costs 18 days, 20 hours and 33 minutes.
Leaving organization without a job costs 7 hours and 23 minutes.
During a job, Start pauses to offer emergency flight.
A confirms flight, B resumes. You cannot undo the burglary.
At Fahndung, press C for details. Left/Right changes pages, B returns
to the summary and A there continues. After the first job, Start skips
the speech and a second Start skips the call. Press C at the hotel menu
to copy your password before meeting the sailor.
Passwords save police recognition for each burglar and suspicion for
each vehicle.
Take cash and cigars to dealers in London.
On the street, use A or Start to take the selected exit. Where Taxi rufen
appears, A walks to the taxi and Start calls it. Press X to look around
or Y to talk. In your room press Z to phone a contact.
Where the street menu allows waiting, tap C for one hour or hold for up
to 16 hours. Release C to stop.
Outside a target, choose Beobachten to follow events. A advances, B requests
a stop, C finishes the day. Inside, Umsehen shows known objects. Z shows
contents, X cycles power and alarm networks, Y toggles patrols and C
changes floors. Choose Information at the hotel or press Left/Right
where the street menu shows Info to check records, contacts and possessions.
During crew playback, hold C for 32x. An alarm, injury, lookout warning
or forced rest returns playback to normal speed. Release C and hold it again to
accelerate. X pauses for the last 32 reports. Scroll with Up/Down and
press X or B to resume. With a radio, Up pauses. Left/Right selects who to
call, Up/Down selects a message, A sends and B cancels.

Where prompted, C skips dialogue up to the next choice. A, B or Start
advances timed story pictures. Escape pictures finish automatically.
After job nine, choose your route and wait as needed. In the room press B,
then C for the password or A on Reise fortsetzen to resume the journey.
In Southampton, Nachdenken (Information) opens your records without
advancing time.
In a campaign mission, C then X keeps one plan until power-off. Return
with the same building, crew, driver, car and equipment to continue.
C then Y asks to discard. A confirms replacement or discard; B cancels.
Passwords exclude the draft. No battery is required.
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
    required = (*NOTICES, *LAUNCHER, *MXR, 'src/sound/fmopl.c', 'src/sound/fmopl.h',
                'build-genesis.sh', 'genesis/src/main.c', 'genesis/src/boot/rom_head.c',
                'genesis/src/cues.c', 'genesis/src/cues.h', 'genesis/tests/launcher.m',
                'genesis/tests/launcher_gx.c', 'genesis/tests/launcher_gx.py',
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
            if name in MXR and MXR_NOTICE not in data.replace(b'\r\n', b'\n'):
                raise ValueError(f'missing or changed MXR notice: {name}')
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
        for name, digest in NOTICE_SHA256.items():
            if hashlib.sha256(archive.read(name)).hexdigest() != digest:
                raise ValueError(f'{path.name}: {name} differs from the reviewed copy (SHA-256)')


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
