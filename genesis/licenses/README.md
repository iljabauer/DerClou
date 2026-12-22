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
  is marked `(c) 2016-2024, Vladikcomper`. [MIT notice](MD-Debugger.txt),
  Copyright (c) 2018 vladikcomper, from [md-modules v.2.6](https://github.com/vladikcomper/md-modules/blob/d0374af139381dc132ac63be711c4935fdda9943/LICENSE).
- **libgcc** — [68000 arithmetic helpers](https://github.com/gcc-mirror/gcc/blob/releases/gcc-16.2.0/libgcc/config/m68k/lb1sf68.S),
  Copyright (C) 1994-2026 Free Software Foundation, Inc. [GPL version 3](COPYING3)
  or later with the [GCC Runtime Library Exception 3.1](COPYING.RUNTIME).
  The exception permits distribution of combinations with independent
  modules under their own terms subject to its eligible-compilation conditions.
  Original texts: [GCC 16.2.0 COPYING3](https://github.com/gcc-mirror/gcc/blob/releases/gcc-16.2.0/COPYING3)
  and [COPYING.RUNTIME](https://github.com/gcc-mirror/gcc/blob/releases/gcc-16.2.0/COPYING.RUNTIME).

### Additional SGDK credits and scope to verify

- [MC68000 unpackers](https://github.com/Stephane-D/SGDK/blob/v2.11/src/tools_a.s):
  Aplib by MML 2010, size optimized by Franck "hitchhikr" Charlet, further
  optimizations by r57shell. LZ4W by Stephane Dallongeville @2017, tweaked
  by HpMan and further optimized by Malachi.
- [Z80 sound drivers](https://github.com/Stephane-D/SGDK/tree/v2.11/src/snd):
  PCM, DPCM2 and PCM4 — Stéphane Dallongeville @2011; XGM — Stephane
  Dallongeville @2014-2016; XGM2 — Stephane Dallongeville @2023. The ROM
  also includes the null driver and [library resources](https://github.com/Stephane-D/SGDK/blob/v2.11/res/libres.res):
  default font, SGDK logo and XGM stop data. SGDK credits Gunpog and Adrian
  Spoz for its two logo designs.

These are component credits from SGDK, not separate license grants. Confirm
coverage of contributed code and bundled resources, particularly the Aplib
implementation and artwork, before redistribution.

## Desktop reference in the developer ZIP

`cosp-0.8.txt` credits the game and port contributors. `src/sound/fmopl.c`
credits Tatsuyuki Satoh, MultiArcadeMachineEmulator development (1999, 2000)
and Jarek Burczynski (2002). See `mame.txt`, especially sections VI–VII:
noncommercial reuse and freely available full source. Keep the MXR notice
`Copyright (c) 2017 by Oliver Gantert` unchanged in `src/sound/mxr*`.
These desktop components are not part of the cartridge runtime.
