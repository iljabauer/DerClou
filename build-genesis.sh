#!/bin/sh
set -eu
cd "$(dirname "$0")"

# SGDK generates boot sources and intermediates in its project directory.
project="$PWD/build/genesis/project"
# Drop stale staged modules and objects when upgrading a save-enabled build.
rm -rf "$project/src" "$project/out" "$project/inc"
mkdir -p "$project/src/boot" "$project/inc" "$project/res"
cp genesis/src/*.c genesis/src/*.h genesis/src/*.s80 "$project/src/"
cp genesis/src/boot/rom_head.c "$project/src/boot/"
python3 -B tools/genesis/convert_art.py "$project/inc/art.h"
python3 -B tools/genesis/convert_intro.py "$project/inc"
python3 -B tools/genesis/convert_dialogue.py "$project/inc/dialogue.h"
python3 -B tools/genesis/convert_portraits.py "$project/inc"
python3 -B tools/genesis/convert_cars.py "$project/inc/car_art.h"
python3 -B tools/genesis/convert_garage.py "$project/inc/garage_text.h"
python3 -B tools/genesis/convert_music.py "$project/inc/music.h"
python3 -B tools/genesis/convert_effects.py "$project/inc/effects_data.h"
python3 -B tools/genesis/convert_kiosk.py "$project/inc"
python3 -B tools/genesis/convert_game.py "$project/inc/game_data.h"
python3 -B tools/genesis/convert_london.py "$project/inc"
python3 -B tools/genesis/convert_residents.py "$project/inc"
python3 -B tools/genesis/convert_story.py "$project/inc"
python3 -B tools/genesis/convert_talk.py "$project/inc"
python3 -B tools/genesis/convert_followup.py "$project/inc"
python3 -B tools/genesis/convert_buildings.py "$project/inc"
python3 -B tools/genesis/convert_investigate.py "$project/inc"
python3 -B tools/genesis/convert_observation.py "$project/inc"
python3 -B tools/genesis/convert_market.py "$project/inc"
python3 -B tools/genesis/convert_dealer.py "$project/inc"
python3 -B tools/genesis/convert_tools.py "$project/inc/tool_text.h"
python3 -B tools/genesis/convert_streets.py "$project/inc"
python3 -B tools/genesis/convert_starford.py "$project/inc/starford_data.h"
python3 -B tools/genesis/convert_patrols.py "$project/inc"
python3 -B tools/genesis/convert_ending.py "$project/inc/ending_data.h"

# SGDK 2.11, multi-architecture image for arm64 and amd64.
image=docker.io/ewrogers/sgdk@sha256:1d8dd3f289ef9ed1c7186b68b47a1977bc02b2bcbd72903e7682f6b19ce7d0df
# Use GCC's own stdint.h: the cartridge has no hosted C library.
docker run --rm --user "$(id -u):$(id -g)" -e EXTRA_FLAGS=-ffreestanding -v "$project:/workspace" "$image" build
# Set the inclusive end address and word checksum on the padded cartridge image.
python3 - "$project/out/rom.bin" <<'PY'
from pathlib import Path
import struct
import sys

rom = bytearray(Path(sys.argv[1]).read_bytes())
if len(rom) > 0x400000:
    sys.exit('ROM exceeds the unbanked 4 MiB limit')
if rom[0x1b0:0x1bc] != b'  ' + bytes(10):
    sys.exit('Expected a ROM-only cartridge header')
symbols = Path(sys.argv[1]).with_name('symbol.txt').read_text().splitlines()
linked = sum(int(fields[0], 16) for line in symbols
             if len(fields := line.split()) == 3 and fields[2] in ('_stext', '_sdata'))
if not 512 < linked <= len(rom):
    sys.exit('Unexpected linked ROM size')
print(f'ROM: {linked:,} bytes linked, {len(rom):,} padded, {0x400000-linked:,} free of 4 MiB')
checksum = sum(word for word, in struct.iter_unpack('>H', rom[0x200:])) & 0xffff
struct.pack_into('>H', rom, 0x18e, checksum)
struct.pack_into('>I', rom, 0x1a4, len(rom) - 1)
Path('build/genesis/DerClou.bin').write_bytes(rom)
PY
echo 'ROM: build/genesis/DerClou.bin'
