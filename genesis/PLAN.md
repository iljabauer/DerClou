# Der Clou! – Sega Mega Drive Edition

Goal: a native, three-button cartridge game for Genesis/Mega Drive. Use C and
[SGDK](https://github.com/Stephane-D/SGDK), Python for offline conversion, and
the SDL build as the gameplay reference. Work log: [scratchpad](SCRATCHPAD.md).

## Milestones

| Phase | Deliverable and exit test | Initial effort |
| --- | --- | --- |
| 1. Hardware proof | Reproducible ROM, original backdrop and portraits, German text, controller navigation. Play both branches of the Briggs conversation in an emulator. **First demo: stop here.** | 1–2 weeks |
| 2. Kiosk prototype | Convert a building, scroll the viewport, move a sprite with collision, record and replay a plan, open a door, take loot and escape. Compare a fixed plan with PC results. | 3–5 weeks |
| 3. Gameplay foundation | Platform interfaces, ROM database, mutable relations and inventory, time, events, SRAM. Round-trip a save and a plan. | 3–5 weeks |
| 4. Adventure | Port story, dialogue, London navigation, shops, dealers, vehicles, recruitment, investigation and organization. Play from the start through the kiosk job. | 4–6 weeks |
| 5. Full simulation | Multiple burglars, signals, guards, alarms, tools, loot, evidence, police, escape, remaining buildings and scripted jobs. Test Starford Kaserne's mandatory plan. | 5–8 weeks |
| 6. Presentation | FM arrangements, PCM effects, animation, fades, controller polish, intro and ending. | 3–5 weeks |
| 7. Release | Full playthrough, memory and performance profiling, PAL/NTSC timing, persistence, real cartridge testing and distribution packages. | 3–5 weeks |

The 22–36 week total is a planning estimate for one full-time developer. Revisit
after profiling the kiosk. The first end-to-end slice is Briggs's offer → kiosk
plan → burglary → escape (`src/story/story.c`, `src/planing/`).

## Architecture and budgets

- Start with a standalone `genesis/` target. Introduce shared interfaces as
  gameplay is ported: graphics, input, audio, storage and resources, with SDL
  and SGDK backends. Preserve story/scenes, organization, calculations and
  random rules where practical. Separate logic from rendering and file I/O.
- 7.67 MHz class 68000, 64 KiB work RAM, 64 KiB VRAM. A 64,000-byte PC
  framebuffer or the 61 KiB scratch buffer alone consumes almost all work RAM.
  Use fixed pools, indices and bitfields instead of general linked lists.
  Compile immutable definitions, maps, text and events to aligned ROM tables;
  keep only changes in RAM. Audit endianness, integer widths and alignment.
- Provisional work RAM (KiB): runtime 6, stack 4, persistent state 8, database
  changes 8, plans 12, active building/collision 8, actors 4, UI 3, transfer
  buffers 5, temporary 3, reserve 3. Measure high-water marks before scaling up.
- Target 4 MiB ROM; consider 8 MiB bank switching if compression falls short.
  The checkout contains 78.30 MB: voice 72.41, pictures 3.03, intro 1.53,
  data 0.525, samples 0.286, music 0.284, text 0.220, disk defaults 0.017.
  Budget converted sizes alongside code, tilemaps and palettes, not just input sizes.
- 32 KiB SRAM target: three saves (18 KiB total), plans 12, metadata/settings 1,
  reserve 1. Version and checksum serialized state; verify cartridge ROM/SRAM
  mapping. PC save conversion is optional.

## Video, controls and sound

- Convert the 181 ILBM images offline. Quantize to Genesis RGB, assign one of
  four palettes per 8×8 tile, reserve transparent entries, deduplicate tiles and
  compress where worth the decoding cost. Raw 4bpp tile estimate: 2.38 MB.
- Use 320×224, keeping the 320×140 art at native width. Plane B: backgrounds
  and floors; A: foreground and objects; window/overlay: menus and text; sprites:
  moving actors and cursor. Start with two background palettes, one portrait
  palette and one UI palette. Scroll the up-to-640×256 landscape and update
  changed objects only. Budget VRAM and per-frame transfers separately.
- D-pad navigates/moves; A confirms, B backs out/undoes, C opens actions, Start
  pauses or shows the plan. Optional X/Y change burglar, Z accelerates, Mode
  shows details. Favor contextual selection over mouse emulation.
- Keep `planer.c`, `player.c`, `system.c`, `guards.c`, `sync.c` rules independent
  of video refresh. Preserve third-of-a-second action units. Replace the 25 KiB
  linked action pool with compact variable records (type, duration, target and
  parameters). Compare timing and outcomes against the desktop game.
- Revoice HSC/BK music for YM2612 + PSG, export XGM/XGM2, convert VOC effects to
  PCM. Keep written dialogue. Full speech and animated intro are CD candidates.

## Release checks

Use Genesis Plus GX and BlastEm, then real hardware with a flash cartridge.
Review [PublicLicenceContract.txt](../PublicLicenceContract.txt) before release:
retain name and attribution, show the required startup and installation notices,
provide free noncommercial binary and developer packages with license and
materials, and arrange the required delivery to the licensor within 14 days of
completion. Check third-party licenses separately.
