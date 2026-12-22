# Der Clou! – Genesis / Mega Drive Edition: third-party notices

These terms apply to their respective components. The game has its own
`PublicLicenceContract.doc` at the archive root. Credits alone do not
establish redistribution rights.

## Code and resources in the cartridge

- **SGDK 2.11** — [MIT notice](SGDK.txt), Copyright (c) 2025 Stephane Dallongeville.
  The [SGDK readme](https://github.com/Stephane-D/SGDK/blob/v2.11/readme.md)
  identifies its library and custom tools as MIT. [Original license](https://github.com/Stephane-D/SGDK/blob/v2.11/license.txt).
  The linked runtime includes controller support (Chilly Willy) and the
  multitasking engine (Doragasu, based on Sik's implementation).
- **Startup and arithmetic** — [SGDK's translated and modified startup](https://github.com/Stephane-D/SGDK/blob/v2.11/src/boot/sega.s)
  credits Paul W. Lee, modified by Charles Coty and Stephane Dallongeville.
  The `ldiv`, `lmul` and related routines carry the separate
  [Sozobon notice](Sozobon.txt) from lines 165–173. This build uses SGDK's
  version unchanged, with the game's own cartridge header. Retain the
  restrictions on charges and mark any modifications.
- **MD Debugger and Error Handler v.2.6** — [SGDK's embedded handler](https://github.com/Stephane-D/SGDK/blob/v2.11/src/error_a.s#L48-L52)
  is marked `(c) 2016-2024, Vladikcomper`. Its [1bpp debugger font](https://github.com/vladikcomper/md-modules/blob/d0374af139381dc132ac63be711c4935fdda9943/modules/errorhandler-core/Font.asm)
  is marked `(c) 2016-2023, Vladikcomper`. [MIT notice](MD-Debugger.txt),
  Copyright (c) 2018 vladikcomper, from [md-modules v.2.6](https://github.com/vladikcomper/md-modules/blob/d0374af139381dc132ac63be711c4935fdda9943/LICENSE).
- **libgcc** — [68000 arithmetic helpers](https://github.com/gcc-mirror/gcc/blob/releases/gcc-16.2.0/libgcc/config/m68k/lb1sf68.S),
  Copyright (C) 1994-2026 Free Software Foundation, Inc. [GPL version 3](COPYING3)
  or later with the [GCC Runtime Library Exception 3.1](COPYING.RUNTIME).
  The exception permits distribution of combinations with independent
  modules under their own terms subject to its eligible-compilation conditions.
  Original texts: [GCC 16.2.0 COPYING3](https://github.com/gcc-mirror/gcc/blob/releases/gcc-16.2.0/COPYING3)
  and [COPYING.RUNTIME](https://github.com/gcc-mirror/gcc/blob/releases/gcc-16.2.0/COPYING.RUNTIME).

### Additional SGDK credits and scope to verify

- [aPLib MC68000 unpacker](https://github.com/Stephane-D/SGDK/blob/v2.11/src/tools_a.s#L118-L249):
  MML 2010, size optimized by Franck "hitchhikr" Charlet, further
  optimizations by r57shell. SGDK's [APJ documentation](https://github.com/Stephane-D/SGDK/blob/v2.11/bin/apj.txt)
  credits Jorgen Ibsen for the compression algorithm. Its license statement
  refers to the Java tool. The cartridge contains the assembly routine.
- [LZ4W MC68000 unpacker](https://github.com/Stephane-D/SGDK/blob/v2.11/src/tools_a.s#L252-L259):
  Stephane Dallongeville @2017, tweaked by HpMan and further optimized by
  Malachi. SGDK describes [LZ4W](https://github.com/Stephane-D/SGDK/blob/v2.11/bin/lz4w.txt)
  as its own word-oriented variant of the LZ4 compression scheme.
- [Z80 sound drivers](https://github.com/Stephane-D/SGDK/tree/v2.11/src/snd):
  PCM, DPCM2 and PCM4 — Stéphane Dallongeville @2011; XGM — Stephane
  Dallongeville @2014-2016; XGM2 — Stephane Dallongeville @2023. The ROM
  also includes the null driver and silence samples `smp_null` and `smp_null_dpcm`.
- [Library resources](https://github.com/Stephane-D/SGDK/blob/v2.11/res/libres.res):
  default font, SGDK logo and XGM stop data. The embedded `sgdk_logo.png`
  is [Gunpog's design](https://github.com/Stephane-D/SGDK/commit/d4ab5c8f223b2ed2ee2072ef9a0551fb2e8b64c1),
  [converted to 4bpp](https://github.com/Stephane-D/SGDK/commit/8dba75d5b53c14afb816e7444f17c87185cb2acf)
  and [renamed](https://github.com/Stephane-D/SGDK/commit/83454950742195dcbbe353e847c620d972d624a6).
  SGDK also credits Adrian Spoz for a separate logo design.

These are component credits from SGDK, not separate license grants. Confirm
coverage of contributed code and bundled resources, particularly the aPLib
implementation and artwork, before redistribution.

## Desktop reference in the developer ZIP

`cosp-0.8.txt` credits the game and port contributors, including Markus Wolf
for the IFF ANIM decoder adapted by Oliver Gantert. `src/sound/newsound.*`
and `src/sound/fx.*` credit portions copyright (c) 2005 Vasco Alexandre da
Silva Costa; `fx.c` also credits (c) 2005 Jens Granseuer. `src/sound/fmopl.c`
credits Tatsuyuki Satoh, MultiArcadeMachineEmulator development (1999, 2000)
and Jarek Burczynski (2002). See `mame.txt`, especially sections VI–VII:
noncommercial reuse and freely available full source. Keep the MXR notice
`Copyright (c) 2017 by Oliver Gantert` unchanged in `src/sound/mxr*`.
These desktop components are not part of the cartridge runtime.
