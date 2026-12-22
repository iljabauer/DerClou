#!/usr/bin/env python3
"""Compare a built cartridge with the runtime reviewed in DISTRIBUTION.md.

From the repository root, using the cached build image (no pull or build):
    python3 -B genesis/tests/runtime.py
With the same .o members extracted into one directory, without Docker:
    python3 -B genesis/tests/runtime.py --objects DIR --rom DerClou.bin --symbols symbol.txt

The object digest pins the Linux arm64 SGDK 2.11 / GCC 16.2.0 review.
Source provenance and license eligibility require separate review.
"""

import argparse
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import struct
import subprocess
import tarfile
from typing import NamedTuple


BUILD = Path(__file__).resolve().parents[2] / 'build/genesis'
IMAGE = 'docker.io/ewrogers/sgdk@sha256:1d8dd3f289ef9ed1c7186b68b47a1977bc02b2bcbd72903e7682f6b19ce7d0df'
LIBMD = ('tools_a.o error_a.o task.o libres.o minimus_drv.o smp_null.o smp_null_dpcm.o '
         'drv_null.o drv_pcm.o drv_pcm4.o drv_dpcm2.o drv_xgm.o drv_xgm2.o')
LIBGCC = '_mulsi3.o _divsi3.o _udivsi3.o _modsi3.o _umodsi3.o'
OBJECTS_SHA256 = '6d8467d2a611492ab8ffb47525a298bfefb6b55996ac85404d89e94759689f7d'
LOCAL = {'MDDBG__Art1bpp_Font', 'sgdk_logo_palette', 'sgdk_logo_palette_data',
         'sgdk_logo_data', 'font_default_data'}


def objects(directory):
    names = sorted(LIBMD.split() + LIBGCC.split())
    if directory:
        files = {name: (directory / name).read_bytes() for name in names}
    else:
        script = f'''cd /tmp
            m68k-elf-ar x /opt/sgdk/lib/libmd.a {LIBMD}
            m68k-elf-ar x "$(m68k-elf-gcc -print-libgcc-file-name)" {LIBGCC}
            tar cf - {LIBMD} {LIBGCC}'''
        data = subprocess.check_output(['docker', 'run', '--rm', '--pull=never', '--network=none',
                                        '--entrypoint', 'sh', IMAGE, '-ec', script])
        with tarfile.open(fileobj=BytesIO(data)) as archive:
            files = {name: archive.extractfile(name).read() for name in names}
    if sha256(b''.join(files.values())).hexdigest() != OBJECTS_SHA256:
        raise ValueError('runtime objects differ from the pinned arm64 review')
    return files


class Section(NamedTuple):
    kind: int
    offset: int
    size: int
    link: int
    info: int


def compare(name, obj, rom, linked):
    # Only the pinned big-endian ELF32 objects reach this reader.
    table, stride, count = struct.unpack_from('>I10xHH', obj, 32)
    sections = [Section(*struct.unpack_from('>4xI8xIIII', obj, table + i * stride))
                for i in range(count)]

    def contents(section):
        return obj[section.offset:section.offset + section.size]

    symtab, = (s for s in sections if s.kind == 2)  # SHT_SYMTAB
    strings = contents(sections[symtab.link])
    symbols = []
    bases = {}
    labels = {}
    for pos, value, info, index in struct.iter_unpack('>II4xBxH', contents(symtab)):
        symbol = strings[pos:strings.index(b'\0', pos)].decode()
        symbols.append((symbol, value, index))
        # Locate whole sections from exports and the reviewed local resource labels.
        if not 0 < index < count or (info >> 4 == 0 and symbol not in LOCAL):
            continue
        if symbol in ('qsort', 'minimus_drv'):  # neither section has relocations
            if symbol in linked or contents(sections[index]) in rom:
                raise ValueError(f'unexpected {symbol} in cartridge')
            continue
        if symbol in ('TSK_userSet', 'TSK_stop', 'TSK_superPend') and symbol not in linked:
            continue
        base = linked[symbol] - value
        if bases.setdefault(index, base) != base:
            raise ValueError(f'inconsistent address for {name}: {symbol}')
        if value == 0:
            labels.setdefault(index, symbol)

    for index, base in bases.items():
        expected = bytearray(contents(sections[index]))
        for section in sections:
            if section.kind != 4 or section.info != index:  # SHT_RELA for this section
                continue
            for offset, info, addend in struct.iter_unpack('>IIi', contents(section)):
                symbol, value, target = symbols[info >> 8]
                address = bases[target] + value if target else linked[symbol]
                kind = info & 255
                if kind == 1:  # R_68K_32: S + A
                    struct.pack_into('>I', expected, offset, address + addend)
                elif kind == 6:  # R_68K_PC8: S + A - P (task.o short branches)
                    struct.pack_into('>b', expected, offset, address + addend - (base + offset))
                else:
                    raise ValueError(f'{name}: unsupported relocation {kind}')
        # Initialized RAM follows the linked text in the cartridge.
        if labels[index] == 'task_sr':
            base = linked['_stext'] + base - (linked['_edata'] - linked['_sdata'])
        if not 0 <= base <= len(rom) - len(expected):
            raise ValueError(f'{name}: {labels[index]} outside ROM at {base:#x}')
        for i, byte in enumerate(expected):
            if rom[base + i] != byte:
                raise ValueError(f'{name}: {labels[index]} section mismatch at ROM {base + i:#x}')
        print(f'{base:06x}  {len(expected):5} bytes  {name}: {labels[index]}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--objects', type=Path, help='directory of extracted library members')
    parser.add_argument('--rom', type=Path, default=BUILD / 'DerClou.bin')
    parser.add_argument('--symbols', type=Path, default=BUILD / 'project/out/symbol.txt')
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    linked = {}
    for line in args.symbols.read_text().splitlines():
        address, _, symbol, *_ = line.split()  # GCC helpers also have source locations
        linked[symbol] = int(address, 16)
    for name, obj in objects(args.objects).items():
        compare(name, obj, rom, linked)
    for symbol in ('font_default', 'sgdk_logo'):
        if rom[linked[symbol]:linked[symbol] + 2] != b'\0\1':
            raise ValueError(f'{symbol}: expected COMPRESSION_APLIB')
    # sega.o is assembled per project. Pin its relocation-free Sozobon tail
    # (.text.keepboot from ldiv through the end, including lmul) separately.
    start = linked['ldiv']
    if linked['lmul'] != start + 42 or sha256(rom[start:start + 368]).hexdigest() != (
            '01fc7226124846f29943fb0d9a7e66678d5a405652a2fff77e2cc02d14a02bf5'):
        raise ValueError('sega.o: Sozobon arithmetic mismatch')
    print(f'Runtime matches; qsort and MiniMusic absent. ROM SHA-256: {sha256(rom).hexdigest()}')


if __name__ == '__main__':
    try:
        main()
    except KeyError as exc:
        raise SystemExit(f'Missing runtime symbol or object: {exc}')
    except (OSError, ValueError, struct.error, subprocess.CalledProcessError) as exc:
        raise SystemExit(str(exc))
