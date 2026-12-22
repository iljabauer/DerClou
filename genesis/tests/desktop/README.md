# Desktop comparisons

## London navigation

After building the cartridge, run `python3 -B genesis/tests/desktop/london.py`
with the SDL dependencies below. It links the portable London module and
its generated ROM tables into a separate Profi executable. After `InitStory`
and `InitData`, it selects every GO exit using the desktop menu index,
acknowledging the closed-door message automatically. It checks scene IDs,
durations, actions, successor order and entry at midnight, 23:59 and both
sides of each opening and closing boundary within the day. Repeated boundary
times count separately. This isolates `StdHandle(GO)` from taxi destination
selection, story interrupts and the cartridge interface.

## Building observation

After building the cartridge, run `python3 -B genesis/tests/desktop/observation.py`
with the same SDL dependencies. The test scripts timeouts and clicks in the
original Profi `StdHandle(INVESTIGATE)` and `Bubble`, bypasses story unlocks
and feeds identical strike draws to `invest.c` and the host-compiled
`observeBuilding`. It checks all 26 schedules and the Buckingham refusal:
112 cases, 5,688 events and 116,231 draws. Each event in
`build/genesis/desktop/observation/desktop.log` records draws so far, day,
clock minute, knowledge, strike, displayed minute and German text. Comparison
allows the HUD glyph substitutions and reflow of the two untimed notices.
At Tante Emma from 14:52, the 15:15 patrol displays 15:14; clicking it ends
the search at 15:50. At the Tower later patrols can overwrite that first
click. This checks simulation and text, excluding pad input and retail RNG.

## Desktop burglary playback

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
failure. `work` rows give start tick, actor ID, type, target, expected desktop duration
and `plObjectInReach`. The duration uses `tcGuyUsesTool` or `opensGet` for
tools and lids; take and stairs use the fixed 3 and 8 seconds from `planer.c`.
`result` rows are escape code, escape bits, elapsed seconds, alarm second
and radio calls. `--seed` changes the per-scene `srand` seed. The C library
random sequence can differ across platforms. Desktop-only messages are
printed separately and do not by themselves fail the comparison.

## Measured route

Linux arm64, glibc 2.41, SDL2 2.32.4, SDL2_image 2.8.8, seed 1. GX `51348f6`
with ROM `a4c5edf9…` and the matching longplay at `858f8f9` gave identical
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
`Search.DeriTime` reached 63. The cartridge uses a separate random stream
and does not warn on this particular plan. No alarm or delay resulted.

On glibc, run `python3 -B genesis/tests/desktop/lookout_trace.py` with the
same development libraries and absolute paths in any compiler flags. It
builds two copies of the desktop player in `build/genesis/lookout-reference/`,
checks that tracing leaves playback unchanged, then compares the warning,
draw stream and mood samples to [the fixture](../reference/tower_lookout.json).
`lookout.json` there contains the full sequence. After building the host
tests with `genesis/tests/check.py`, add `--verify-port` to feed every
lookout draw into the same plan in `check-tower` at 50 and 60 Hz. Both
reproduce the warning, deviation and final mood of 124 with these draws.
Other C libraries can produce different draws from the same seed.
[lookout.py](../lookout.py) tests the on-screen message and subsequent
forced escape in GX using a different plan and the cartridge generator.

## Tower with the Crown

```sh
python3 -B genesis/tests/desktop/compare.py --crown
```

This separate comparison uses [the Crown capture](../reference/crown_gx.json)
and defaults to seed 3 to reach the pickup on glibc. The nine-job command
uses seed 1. Logs for this route go to `build/genesis/desktop/crown-<seed>/`
and `crown-<seed>.json`.
To recapture from the unsurveyed Southampton password with [crown.py](../crown.py):

```sh
python3 -B genesis/tests/desktop/capture.py --crown --hz 60
python3 -B genesis/tests/desktop/compare.py --crown --gx build/genesis/desktop/crown-gx-60.json
```

GX 50 and 60 Hz gave identical tracks and results. The
second guard was knocked out, Briggs opened the vault, both panels were
disabled and Matt took £850,000 at tick 4890 (508043, 292,54). GX returned
all four to (104,232) at tick 5604 with a standard escape. `security` records
both guard states, alarm minutes and clock 420155 seconds: `[0,2,7,37]`.

The first route on `6b279acc` stalled on desktop. At tick 4909
Matt tried left from (290,84). `lsIsCollision` reads color 65 at (286,84)
and (287,84). `hardware.c:lsShowOneObject` redraws the alarm icon over the
opened case 450163. That cartridge covered the icon with the open frame.
Repeated failed steps raise `DeriTime` to 1383; the mood check forces
`PLAYER_FLUCHT` at tick 5370 (result 2, `0x20`, no alarm). Seed 2 also
blocks at 4909. With `--seed 1` a random patrol instead finds 10 changes
among 159 objects at tick 1665; police surround the crew at 1935.

The [current route](../crown.c) takes three left steps after the nine
down steps to clear the icon. `player.c` samples the displayed floor for
all actors. A failed off-floor test still allows movement but skips
`Search.WalkTime` and the walking noise update. The cartridge now skips
those updates too: 49 steps for Briggs and 101 for Mohammed, recorded
as `offscreen` rows in the desktop log. Compare all 31 interactions,
security, movement, loot and the `ST_25_OLD_0` and `KEN_PLAN` dialogue.
