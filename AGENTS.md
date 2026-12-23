# Working on Der Clou!

For the Genesis port, read [the plan](genesis/PLAN.md) and
[the latest scratchpad handoff](genesis/SCRATCHPAD.md) first. Select work from
[the checklist](genesis/TASKS.md) and read the cited [port decisions](genesis/PORT-DECISIONS.md).
Keep milestones and exit criteria in the plan; record test evidence, limitations
and the next step in the scratchpad. Check off verified tasks in the checklist.

## Source layout

- `src/` is the C/SDL desktop and web game. Use it as the behavior reference.
  The burglary code is in `src/planing/` and `src/landscap/` (original spelling).
- `gamedata/` contains the source assets. Convert them offline with the Python
  standard-library scripts in `tools/genesis/`. Edit the converters rather than
  generated headers. Keep ROMs, emulator binaries and captures under `build/`.
- `genesis/src/` contains the 68000/SGDK game. `tools/genesis/macos/` is the
  native launcher. Keep gameplay and sound generation on the cartridge.

## Build and run from the repository root

1. Run `./build-genesis.sh` with Python 3.9+ and Docker or a compatible CLI.
   It stages sources in `build/genesis/project/` and uses a pinned SGDK image.
   Add new source files and conversion steps to the script. Use the patched
   `build/genesis/DerClou.bin` for testing.
2. On Apple Silicon with Command Line Tools, run `./Play\ Genesis.command`
   to package and launch, or append `--build-only` to package without opening.
   Rebuild the ROM first after changing C or converter code: the launcher reuses
   an existing ROM. It verifies the Libretro core against a pinned digest.
3. `build-pc.sh` deletes the entire `build/` tree, including the Genesis app
   and local test captures. Use a separate build directory for PC comparisons.

## Verification

- Play the final ROM in Genesis Plus GX. The new target requires a six-button
  pad. The three-button route in the scratchpad documents the baseline.
  Check both choices, backtracking and return to title.
  The local headless harness is ignored by Git; fresh checkouts need an emulator.
- For fidelity questions, run the matching PC scene and compare outputs. Report
  whether evidence came from source inspection, SDL playback, DOS, an emulator
  or physical hardware. For music, compare the opening and loop as well as the
  filename. Keep audio ticking during multi-frame tile transfers.
- Keep immutable data in ROM. Budget the 64 KiB of work RAM and 64 KiB of VRAM
  separately. Check 68000 alignment and endianness; preserve simulation timing
  independently of PAL/NTSC refresh rates.
