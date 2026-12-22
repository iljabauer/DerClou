# Desktop burglary playback

From the repository root, with Python 3.9+, `cc`, `pkg-config`, SDL2 and
SDL2_image development files:

```sh
python3 -B genesis/tests/desktop/compare.py
```

This compiles the **desktop Profi game** from `src/CMakeLists.txt`'s source
list, using `play.c` to drive the scene and menu calls. The default input is
the [recorded GX route](../reference/longplay_gx.json). It needs no emulator
or generated Genesis headers. The SDL dummy video and audio drivers still
load the game assets, landscape and collision data. No `genesis/src` code
or SDL panel driver is linked. The executable, per-building `job.pln` and
`desktop.log`, and combined `desktop.json` are in `build/genesis/desktop/`.
`CC`, `CFLAGS` and `LDFLAGS` can specify a local compiler or library paths.

To compare a fresh cartridge, first obtain a matching patched ROM, `symbol.txt`
and Genesis Plus GX libretro core as for [longplay.py](../longplay.py). Then run:

```sh
python3 -B genesis/tests/desktop/capture.py --hz 60
python3 -B genesis/tests/desktop/compare.py --gx build/genesis/desktop/gx-60.json
```

Use `50` in both commands for PAL. `capture.py` also accepts `--core`, `--rom`
and `--symbols`. It runs longplay unchanged with a console subclass that reads
RAM after frame batches. Its offsets depend on the 68000 layouts in `crew.h`,
`job.h`, `police.h` and `campaign.h`. It records the player tracks, starting
and final positions including guards, burglar walk/wait/work ticks, escape
report, and increase in unsold loot. Actions are `[type, ticks, target?, param?]`
in `crew.h` order. The desktop `.PLN` writer reverses the two object arguments
as in `SaveHandler`. The tool list includes tools used by the recorded tracks.

## What this checks

Each desktop process starts a new game, skips the story up to one burglary,
sets the captured date, time and building knowledge and supplies access.
London gets Matt, Justin, a crowbar and Fiat 15 (Jaguar 10 for Old Curiosity).
The Tower calls `tcDoTowerBurglary`, including `tcInitTowerBurglary`'s real
crew, skills and tools. `plPlayer` reads the supplied file and original `.GUA`
patrols. Its menu callback runs `plPlayerAction` directly until completion;
alarm, injury, mood and escape logic remain enabled. The harness acknowledges
dialogue and skips the delays during flight and briefing. It checks which
dialogue keys the story requested. It does not exercise planner menus, the
preceding campaign's skill or inventory history, or subsequent investigation.

`compare.py` reports differences and exits nonzero on comparison or execution
failure. `work` rows give start tick, type, target, expected desktop duration
and `plObjectInReach`. The duration uses `tcGuyUsesTool` or `opensGet` for
tools and lids; take and stairs use the fixed 3 and 8 seconds from `planer.c`.
`result` rows are escape code, escape bits, elapsed seconds, alarm second
and radio calls. `--seed` changes the per-scene `srand` seed. The C library
random sequence can differ across platforms. Desktop-only messages are
printed separately and do not by themselves fail the comparison.

## Measured route

Linux arm64, glibc 2.41, SDL2 2.32.4, SDL2_image 2.8.8, seed 1. GX `51348f6`
with ROM `885340a7…` and the matching longplay at `3f8d604` gave identical
job records at 50 and 60 Hz. All 24 desktop object checks were in reach and
matched the recorded timings. All nine scenes returned `2`, `0x80` (standard
escape), zero alarm time and zero calls. Start/end positions, burglar time
breakdowns and per-job loot matched. The Seniorenheim's 200-second
`tcKarateOpa` callback was registered; the job ended after 128 seconds.

| Job | Terminal tick | Loot |
|---|---:|---:|
| Tante Emma | 173 | £128 |
| Pink Villa | 244 | £20 |
| Seniorenheim | 384 | £311 |
| Baker Street | 154 | £10 |
| Madame Tussaud | 81 | £1 |
| Downing Street | 157 | £50 |
| Victoria & Albert | 176 | £1,000 |
| Old Curiosity Shop | 359 | £150 |
| Tower without Crown | 2120 | £0 |

Desktop Tower: upstairs at 756, X3 opened at 848, switched off at 1022,
closed at 1037, downstairs at 1844. Matt ended at (104,232), guards at
(97,186) and (71,184). The story requested `I_ESCAPED`, `ST_25O_OLD_0`
and the Mafia briefing including `KEN_PLAN`.

**Difference:** at tick 1718, `CheckSurrounding` issued a false
`PLAYER_WATCHDOG` warning for Matt. `Search.WarningCount` reached 1 and
`Search.DeriTime` reached 63. The cartridge scheduler omits this warning
and mood adjustment. No alarm or delay resulted in this run.
