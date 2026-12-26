# Der Clou! – Sega Mega Drive Edition

Goal: a native, six-button cartridge game for Genesis/Mega Drive. Use C and
[SGDK](https://github.com/Stephane-D/SGDK), Python for offline conversion, and
the SDL build as the gameplay reference. Work log: [scratchpad](SCRATCHPAD.md).

## Active milestones

Start each session with this section and the latest [scratchpad handoff](SCRATCHPAD.md).
Choose work from the [implementation checklist](TASKS.md). The
[51 agreed decisions](PORT-DECISIONS.md) define the target. Use the
[comparison](DIFFERENCES.md) for baseline behavior and source links.

| Checklist | Milestone exit criteria |
|---|---|
| A. Controls and space | Six-button input verified at 50/60 Hz, three-button pad rejected, secret extras gated, speech fully readable without recordings, new ROM budget measured. |
| B. London | Reach Briggs through ordinary streets and taxis. Demonstrate residents, calls, recruitment, trading and repairs. Restore campaign state and gameplay randomness by password. |
| C. First burglary | Cold-restore at kiosk organization, edit and resume a full crew plan, review and commit once, and carry the real consequences into London. |
| D. Simulation | Verify observation, maps, work risks, lights, timed events and police outcomes against Profi SDL. Check skill and suspicion changes across two jobs and a restore. |
| E. Presentation and endings | Verify original travel and story branches, picture coverage, timed stills, music and effects within the measured budget. |
| F. Release checks | Complete both endings and alternate routes in Genesis Plus GX at 50/60 Hz, repeat BlastEm coverage, verify packages, then complete physical console, Mac and rights checks. |

Build with `./build-genesis.sh` and test the patched ROM. Update validation
as each behavior changes. For F1, run `python3 -B genesis/tests/validate.py --local-release`
with the [local prerequisites](DISTRIBUTION.md#prepare-and-verify-offline)
and intended inputs indexed. Record the ROM digest, separate ROM, work RAM
and VRAM measurements, and regional results. Bring any 4 MiB conflict back
for a decision before dropping content or changing hardware.

For the six-button routes, use the [current controller guide](HARDWARE.md),
[campaign and Crown replays](tests/desktop/README.md#desktop-burglary-playback)
and [known differences](DIFFERENCES.md#measured-differences). The
[distribution checklist](DISTRIBUTION.md#outstanding-release-checks) and
native [Mac checks](../tools/genesis/macos/README.md) remain separate from
the Linux software tests. Keep local packages private during review.

## Three-button baseline

Everything below documents the earlier cartridge and its verification.
Use the active milestones above when choosing new work.

**Baseline status:** The `a900a88b` cartridge includes 22 intro recordings
and Matt's Victoria Station narration. Three-button campaigns from Victoria
Station to the solo and Sabien credits pass in Genesis Plus GX at 50 and
60 Hz. The routes include passwords, nine London burglaries, the Tower and
Starford's mandatory plan. Both Tower outcomes match the desktop replay
checks, including the £850,000 Crown pickup. BlastEm passes through Tante
Emma in both regions. Both emulators also pass the street, taxi and shop
routes, timed observations, interior visits and campaign information.
The original Profi SDL and cartridge logic agree across 26 observation
schedules with controlled strike draws. GX verifies both Tower visits,
dealer refusals, sales and live crew radio calls. The full kiosk planner
matches the loot and timings of seven original Profi routes. The £380
safe and register route also passes in BlastEm at both refresh rates.
The desktop comparisons cover all 38 animated London locations, 28 tool
records, 26 shop explanations and 27 vehicle overlays. Both emulator
cores exercise the purchase previews and overnight waiting.
The local developer archive rebuilds the cartridge byte for byte.
Release still requires [hardware tests](HARDWARE.md) and
[distribution review](DISTRIBUTION.md). See [differences from the German
Profi desktop game](DIFFERENCES.md) and the [work log](SCRATCHPAD.md)
for comparison results and coverage.

## Milestones

| Phase | Deliverable and exit test | Initial effort |
| --- | --- | --- |
| 1. Cartridge demo — complete | Build the ROM and play both branches of the German Briggs conversation on a three-button pad in an emulator. | 1–2 weeks |
| 2. Kiosk prototype — complete | Convert a building, scroll the viewport, move a sprite with collision, record and replay a plan, open a door, take loot and escape. Compare a fixed plan with PC results. | 3–5 weeks |
| 3. Gameplay foundation — complete | Platform interfaces, ROM database, mutable relations and inventory, time and events. Restore a campaign by password after a cold boot and replay a temporary plan from work RAM. | 3–5 weeks |
| 4. Adventure — kiosk exit passed | Port story, dialogue, London navigation, shops, dealers, vehicles, recruitment, investigation and organization. Play from the start through the kiosk job. | 4–6 weeks |
| 5. Full simulation — Starford exit passed | Multiple burglars, signals, guards, alarms, tools, loot, evidence, police, escape, remaining buildings and scripted jobs. Test Starford Kaserne's mandatory plan. | 5–8 weeks |
| 6. Presentation — main ending passed | Extend music beyond the three demo tracks, add more PCM effects and location animations, fades, controller polish and ending. | 3–5 weeks |
| 7. Release — emulator and package checks passed; hardware and rights pending | Full playthrough, memory and performance profiling, PAL/NTSC timing, persistence, real cartridge testing and distribution packages. | 3–5 weeks |

The 22–36 week total is a planning estimate for one full-time developer. Revisit
after profiling the kiosk. The first end-to-end slice is Briggs's offer → kiosk
plan → burglary → escape (`src/story/story.c`, `src/planing/`).

## Phase 2 exit criteria

1. In the SDL build, capture a successful `Building_Kiosk` route. Record the
   start position, tools, actions, durations, loot and escape result.
2. Convert the kiosk floor, doors, objects and collision data. Show the building
   after accepting the job; preserve the decline and replay paths.
3. Use the three-button pad to move, undo and record a solo plan. Replay it
   without input, checking positions, door state, loot and elapsed simulation
   ticks against the PC route. Include a blocked move and an incomplete escape.
4. Measure peak work RAM, pattern VRAM and transfer sizes during planning and
   playback. Check the same replay at 50 and 60 Hz before adding more actors.

## Kiosk action parity — emulator checks passed

1. Check the original Profi object's actions and tools. Keep the zoomed
   route and import it into the campaign editor at any step.
2. Allow separate Matt and driver tracks, waiting, tool choice, closing,
   dropping and recovering loot. Match the [seven reference plans](tests/desktop/README.md#kiosk-editor-and-playback),
   including individual safe contents, transfer between actors and an empty
   escape. Use actual replay evidence at settlement.
3. Exercise both entry paths, cancellation, sale and password restoration
   with the three-button controller in GX at 50 and 60 Hz. Repeat the
   software and local packaging checks below.

## German voice port — emulator checks passed

1. Keep the 22 German intro recordings and `ST_30_OLD` as uncompressed
   8-bit PCM in the unbanked 4 MiB image. Check sample levels, duration,
   alignment, ROM window crossings and cancellation.
2. Stream speech from ROM through the Z80 and YM2612 DAC alongside music.
   Check upper speech frequencies, drift, music attenuation and recovery
   at both refresh rates. Keep the effect ring available for later scenes.
3. Match the desktop intro's WAV triggers, including the single continuous
   `INTRO_11`. Stop speech on skip and return to title.
4. Continue Matt's narration across Victoria Station pages. Retain all
   subtitles and controls. Verify backtracking, early exits and text-only
   dialogue through both endings.
5. Run the integrated emulator and local release checks below. Record the
   image digest, coverage, playback compromises and outstanding listening tests.

## Remaining exit tests

1. Run the [physical checklist](HARDWARE.md) on NTSC and PAL consoles.
   Verify timing, sound, controller edges, overscan, memory stability,
   flash-cartridge startup and password restoration across power cycles.
2. On Apple Silicon run `./Play\ Genesis.command --check`, then check window
   focus, controls, sound, mute and quit during a normal launch. Complete the
   rights, publication and delivery review in [DISTRIBUTION.md](DISTRIBUTION.md).
3. If the ROM or package inputs change, run
   `python3 -B genesis/tests/validate.py --local-release` with the
   [local prerequisites](DISTRIBUTION.md#prepare-and-verify-offline). This
   runs the [software checks](SCRATCHPAD.md#cartridge-validation--2026-12-23),
   repeats the [desktop comparisons](tests/desktop/README.md) and rebuilds
   both packages. Verify all seven digests and identify the replacement
   image by its SHA-256 before hardware testing.

## Architecture and budgets

- Start with a standalone `genesis/` target. Introduce shared interfaces as
  gameplay is ported: graphics, input, audio and resources, with SDL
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
- Use the unbanked 4 MiB ROM range `$000000–$3FFFFF`. Build to the next
  128 KiB boundary and set the header's inclusive end to the actual image size.
  The checkout contains 78.30 MB: voice 72.41, pictures 3.03, intro 1.53,
  data 0.525, samples 0.286, music 0.284, text 0.220, disk defaults 0.017.
  Budget converted sizes alongside code, tilemaps and palettes, not just input sizes.
- ROM-only cartridge. The hotel and final job menus generate a versioned
  Base32 password with a CRC-10. Restore to the corresponding menu after
  validating the entire code. Test invalid
  input, cold boots and identical passwords across PAL and NTSC. Each new job
  starts empty; the full kiosk editor can import the current zoom plan.
  Editor tracks run directly from work RAM. Fixed patrols
  and mandatory Starford partner tracks stay in ROM.

## Video, controls and sound

- Convert the 181 ILBM images offline. Quantize to Genesis RGB, assign one of
  four palettes per 8×8 tile, reserve transparent entries, deduplicate tiles and
  compress where worth the decoding cost. Raw 4bpp tile estimate: 2.38 MB.
- Use 320×224, keeping the 320×140 art at native width. Plane B: backgrounds
  and floors; A: foreground and objects; window/overlay: menus and text; sprites:
  moving actors and cursor. Start with two background palettes, one portrait
  palette and one UI palette. Scroll the up-to-640×256 landscape and update
  changed objects only. Budget VRAM and per-frame transfers separately.
- D-pad navigates/moves; A confirms, B backs out/undoes, C opens crew
  commands, Start replays. In crew playback A changes burglar, B reopens
  the plan, C accelerates and Start pauses for emergency flight confirmation.
  Up opens the crew radio if equipped. At **London besuchen**, Start
  explores streets and taxi stops from the hotel. Left/Right opens
  **Information** on single-page street menus and changes pages in taxis.
  Where waiting is available, tap C for an hour or hold for up to 16.
  On purchase lists, Start previews the tool or car; A buys from the list.
  **Beobachten** follows scheduled events. **Umsehen** inside an open target
  reveals objects according to Matt's knowledge.
- Keep `planer.c`, `player.c`, `system.c`, `guards.c`, `sync.c` rules independent
  of video refresh. Preserve third-of-a-second action units. Replace the 25 KiB
  linked action pool with compact variable records (type, duration, target and
  parameters). Compare timing and outcomes against the desktop game.
- The demo converts HSC/BK scores offline and plays rows directly on the YM2612
  and PSG. Check cue selection, opening patterns, tempo and loop points against
   a running PC scene. The Z80 streams unsigned mono 14.7 kHz PCM from
   256-byte aligned ROM pages for the intro and Victoria Station. Later
   scenes use the same DAC for 6 kHz effects. Check both console regions.

## Release checks

Use Genesis Plus GX and BlastEm, then real hardware with a flash cartridge.
Review [PublicLicenceContract.txt](../PublicLicenceContract.txt) before release:
retain name and attribution, show the required startup and installation notices,
provide free noncommercial binary and developer packages with license and
materials, and arrange the required delivery to the licensor within 14 days of
completion. Check third-party licenses separately.
