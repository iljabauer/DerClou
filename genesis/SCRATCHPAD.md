# Genesis port scratchpad

## Current build — 2026-12-22

Phase 1 complete. The final ROM and the copy in the Mac app match byte for byte.
Verified the ROM end address, checksum `297D` and all 18 video checkpoints after
restoring the pub intro. ROM: 256 KiB padded; `m68k-elf-size` reports 196,476
bytes of text, 72 data and 2,326 BSS. Stack and dynamic allocations are extra.

**Next:** [Phase 2 exit criteria](PLAN.md#phase-2-exit-criteria). Start by
capturing a reference kiosk route on PC. The current demo displays the offer
and responses; it does not yet apply the rewards or enter the kiosk.

## Phase 1 — Briggs in the pub

Stop condition: a bootable cartridge image with the original scene, readable
German dialogue, a selectable response and distinct outcomes. No burglary yet.

- Selected `BRIGGS_*` in `gamedata/TEXTS/STORY_0D.TXT`; the PC decision is in
  `src/story/story.c` around line 316. On PC, acceptance grants £15, access to the
  kiosk and use of the Fiat Topolino.
- Split the work: art conversion and headless emulator setup delegated;
  build, dialogue, rendering and controller flow integrated here.
- Host: Apple Silicon macOS, Python 3.9, Docker-compatible Podman. Keep all
  build outputs and test downloads in the ignored `build/genesis/` tree.

### Result — first playable demo, stopped here

Run `./build-genesis.sh` from the repo root with Python 3.9+ and Docker running.
The first build downloads the pinned SGDK 2.11 image. Open the **final** ROM
`build/genesis/DerClou.bin` in a Genesis emulator. Start or A advances, B goes
back, Up/Down switches responses. A on the last page returns to the title.

- Art converter: `PUB` on plane B, original `FACES1` portraits on plane A.
  Two scene palettes, one portrait palette, one UI palette. `MENU.FNT` glyphs
  rendered offline into 15 panels including the title and both choice states.
- 864 art patterns + two 178-tile panel banks = 39,040 bytes of pattern VRAM
  before SGDK reservations. Transfers split into batches of up to 96 tiles.
- Genesis Plus GX, three-button pad: title → Start → A nine times → Down → A
  (decline) → B → Up → A (accept) → A → A (title). Reviewed screenshots and
  confirmed all 18 checkpoints matched after finalizing the header. Local smoke
  harness and captures are in `build/genesis/test/` (ignored, macOS arm64).
- This demo ends at Briggs's reply. No persistent inventory, kiosk or
  hardware test yet. For the full dialogue system, replace pre-rendered pages
  with ROM strings and reusable glyph tiles to reduce cartridge usage.

## Local macOS launcher

Double-click `build/genesis/Der Clou.app` on Apple Silicon. The local bundle
contains the demo ROM and Genesis Plus GX, and works offline. Return starts,
Space advances, Up/Down selects, B goes back, M toggles sound, and Escape quits.
After rebuilding the ROM, double-click `Play Genesis.command` to refresh and
open the app.
The packaging script checks the cached Libretro core against the tested SHA-256;
newer nightly downloads require review if the original cache is missing.

Verified the app signature and bundled ROM, and exercised Return → dialogue → B
→ title with the native player's input and video callbacks.

## Audio pass

- `tools/genesis/convert_music.py` arranges `TITLE.BK` and `BAR2.BK` for
  six FM voices. The pub starts with the original bass intro. `genesis/src/audio.c`
  plays the scores at 18.2 tracker ticks/sec and adds PSG percussion and
  selection, forward and back cues. These are demo arrangements, not a general
  HSC player: patches are hand-tuned and pitch slides are omitted.
- The Mac launcher uses AudioToolbox to play the core's stereo output at its
  reported rate (44.1 kHz here). Playback and mute/unmute passed the native
  harness. Captured both loops in Genesis Plus GX, with no clipping, and
  matched all 18 original video checkpoints before the intro fix.
- Ran a headless copy of the SDL PC game with a shortcut to the meeting's
  location. Startup used `TITLE.BK`; Fat Man's and `BRIGGS_BRIGGS_1` both
  used `BAR2.BK`. The DOS executable was not available. Restored the first
  192 rows (21.1 seconds), checked bass notes against the score and compared
  captured pitches. Both recordings measured 138, 174 and 138 Hz at three
  sampled points. Local clips: `build/genesis/Briggs-{PC,Genesis}.wav`.
- `PlayStory()` in `src/gameplay/gp.c` keeps the location music when a story
  scene interrupts it. Check the active track at the dialogue itself. The
  headless reference build lives under `build/pc-check/` on this machine only.
