#!/bin/sh
set -eu
cd "$(dirname "$0")"

# SGDK generates boot sources and intermediates in its project directory.
project="$PWD/build/genesis/project"
mkdir -p "$project/src/boot" "$project/inc" "$project/res"
cp genesis/src/*.c genesis/src/*.h "$project/src/"
cp genesis/src/boot/rom_head.c "$project/src/boot/"
python3 -B tools/genesis/convert_art.py "$project/inc/art.h"
python3 -B tools/genesis/convert_intro.py "$project/inc"
python3 -B tools/genesis/convert_dialogue.py "$project/inc/dialogue.h"
python3 -B tools/genesis/convert_portraits.py "$project/inc"
python3 -B tools/genesis/convert_music.py "$project/inc/music.h"
python3 -B tools/genesis/convert_effects.py "$project/inc/effects_data.h"
python3 -B tools/genesis/convert_kiosk.py "$project/inc"
python3 -B tools/genesis/convert_game.py "$project/inc/game_data.h"
python3 -B tools/genesis/convert_london.py "$project/inc"
python3 -B tools/genesis/convert_story.py "$project/inc"
python3 -B tools/genesis/convert_followup.py "$project/inc"
python3 -B tools/genesis/convert_buildings.py "$project/inc"
python3 -B tools/genesis/convert_investigate.py "$project/inc"
python3 -B tools/genesis/convert_market.py "$project/inc"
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
if len(rom) > 0x200000:
    sys.exit('ROM overlaps SRAM: add mapper support before exceeding 2 MiB')
if struct.unpack_from('>2sHII', rom, 0x1b0) != (b'RA', 0xf820, 0x200001, 0x20ffff):
    sys.exit('Missing or incorrect cartridge SRAM header')
checksum = sum(word for word, in struct.iter_unpack('>H', rom[0x200:])) & 0xffff
struct.pack_into('>H', rom, 0x18e, checksum)
struct.pack_into('>I', rom, 0x1a4, len(rom) - 1)
Path('build/genesis/DerClou.bin').write_bytes(rom)
PY
echo 'ROM: build/genesis/DerClou.bin'
