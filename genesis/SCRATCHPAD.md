# Genesis port scratchpad

## Phase 1 — Briggs in the pub

Stop condition: a bootable cartridge image with the original scene, readable
German dialogue, a selectable response and distinct outcomes. No burglary yet.

- Selected `BRIGGS_*` in `gamedata/TEXTS/STORY_0D.TXT`; the PC decision is in
  `src/story/story.c` around line 316. Acceptance grants £15, access to the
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
- SGDK build: 256 KiB padded, verified header end address and checksum `B0D6`.
  Linked data + BSS: 72 + 2,306 bytes (excludes stack and dynamic allocations).
  864 art patterns + two 178-tile panel banks = 39,040 bytes of pattern VRAM
  before SGDK reservations. Transfers split into batches of up to 96 tiles.
- Genesis Plus GX, three-button pad: title → Start → A nine times → Down → A
  (decline) → B → Up → A (accept) → A → A (title). Reviewed screenshots and
  confirmed all 18 checkpoints matched after finalizing the header. Local smoke
  harness and captures are in `build/genesis/test/` (ignored, macOS arm64).
- This demo ends at Briggs's reply. No persistent inventory, audio, kiosk or
  hardware test yet. For the full dialogue system, replace pre-rendered pages
  with ROM strings and reusable glyph tiles to reduce cartridge usage.

Next planned milestone: [Phase 2, kiosk prototype](PLAN.md#milestones).

## Local macOS launcher

Double-click `build/genesis/Der Clou.app` on Apple Silicon. The local bundle
contains the demo ROM and Genesis Plus GX, and works offline. Return starts,
Space advances, Up/Down selects, B goes back, and Escape quits. After rebuilding
the ROM, double-click `Play Genesis.command` to refresh and open the app.
The packaging script checks the cached Libretro core against the tested SHA-256;
newer nightly downloads require review if the original cache is missing.

Verified the app signature and bundled ROM, and exercised Return → dialogue → B
→ title with the native player's input and video callbacks.
