# Genesis implementation checklist

## Starting a session

1. Read the active milestones in [PLAN.md](PLAN.md) and the newest handoff
   in [SCRATCHPAD.md](SCRATCHPAD.md). Earlier entries describe older ROMs.
2. Resume the task in the handoff, or take the first unchecked task below
   whose prerequisites are ready. If blocked, record why and continue with
   independent work. The order is a recommendation; task IDs stay fixed.
3. Read the cited decisions in [PORT-DECISIONS.md](PORT-DECISIONS.md).
   `D25` means decision 25. Use [DIFFERENCES.md](DIFFERENCES.md) to find
   the old behavior and source links. For fidelity tests, see the
   [desktop comparisons](tests/desktop/README.md).
4. Implement one task with its tests. Follow [AGENTS.md](../AGENTS.md) for
   building and verification. Check the box only after the stated check
   passes. Add a dated scratchpad entry with task ID, what changed, test
   results, ROM hash if built, limitations and the next task or remaining step.

The checkboxes track verification against the new target. Some features
already exist in the baseline and only need regression checks. Update affected
routes and fixtures with each change. Keep the dated baseline results intact.

## A. Controls and cartridge budget

- [x] **A1 — Exercise six-button input in emulators and the launcher (D25).**
  Configure Genesis Plus GX, BlastEm and the Mac launcher for six buttons.
  Map X/Y/Z and test individual taps, holds, releases and simultaneous buttons
  alongside A/B/C/Start. Verify the ROM receives each input at 50 and 60 Hz.
  Retain a three-button test configuration for A2.
- [x] **A2 — Require six buttons in the game (D25, D43, D51).** Detect the
  controller on port 1, explain the requirement in German and update prompts
  and the controller guide. Test a rejected three-button pad and a successful
  six-button start through the intro, title and first conversation.
- [x] **A3 — Make all speech readable (D44).** Inventory the clips in the
  checkout. Check the 22 intro cues, Victoria narration and any other voiced
  scenes against the displayed German text. Supply missing lines.
  Check timing, legibility, page changes, skip and return with speech muted.
- [x] **A4 — Remove recorded speech and measure space (D39, D44, D48).**
  Remove voice data, playback and build dependencies. Replace voice checks
  with text coverage in validation. Rebuild, record linked size and RAM,
  and verify music, bells and effects still play without a sound menu.
- [x] **A5 — Revise the title screen (D4, D5, D6).** Remove solo practice.
  Test all locked paths, wrong and partial sequences, the full 18 presses,
  ordinary C password entry, return to title and relocking on cold boot.

## B. Campaign state and London

- [x] **B1 — Establish campaign state and password tests (D1, D10, D30).**
  Track actual visits and choices. Round-trip a fresh and a late campaign,
  reject corrupt codes without mutating state and measure lengths. Document
  format compatibility. Extend these tests with each new persistent field.
- [x] **B2 — Share gameplay randomness (D30).** Route missions, fatigue,
  lookouts, observations and trade through the saved sequence. Compare the
  next draws before and after restore; previews and music must leave them intact.
- [x] **B3 — Restore residents and waiting (D13).** Compare a timed arrival,
  departure, interrupted wait and overnight change of location against SDL.
- [x] **B4 — Restore Look and Talk (D12).** Inspect a scene and someone
  present, ask questions and meet Luthmilla through play. Demonstrate the
  £2,000 sale of Marx's bones without injecting the acquaintance flag.
- [x] **B5 — Restore calls and individual recruitment (D14, D15).** Test
  answered, busy and unanswered calls, an accepted and a refused offer,
  sympathy, time and the resulting roster after password restore.
- [x] **B6 — Restore transactions and garage work (D16, D20).** Compare
  quotes, refusals, purchases, sales, repairs and paint costs with SDL.
  Check Start previews and restore changed car condition and color.
- [x] **B7 — Expand Information (D19, D43).** Check individual loot, contact
  access, lookout skill and varying building estimates on paged German screens.
- [x] **B8 — Use streets and taxis throughout (D11, D49).** After B3–B6,
  remove direct visits and instant return. Walk from Victoria to Briggs,
  test the taxi, closed doors and story locks, and verify confirmed replies
  stand. Exercise both answers to Briggs without relying on title shortcuts.

## C. Organization, planner and kiosk

- [x] **C1 — Use regular kiosk organization (D3, D8, D15).** After B5/B8,
  keep Briggs's gift, use normal car and recruit eligibility, remove shopping
  reset and cold-restore the new checkpoint with purchases and choices intact.
- [x] **C2 — Use the full planner only (D7, D24, D40).** Remove zoom entry
  and imports. Check X/Y target cycling, A/Z actions, B undo, C crew and
  colored pins. Replay the seven desktop kiosk cases with controlled draws.
- [x] **C3 — Retain one session draft (D2, D18).** Resume with compatible
  car and crew, confirm replacement or discard, and verify no draft survives
  a power cycle or enters a password. Measure the largest supported track.
- [x] **C4 — Add timeline review and precise waits (D26, D27).** Start opens
  review. Seek both tracks, return to editing and adjust waits by seconds
  and ticks. Compare preview state after seeking with replay from the start.
- [x] **C5 — Make commitment explicit and final (D17, D18, D28).** Verify
  27,153 minutes on commitment or 443 on leaving organization, charged once.
  Test unfinished and empty plans, voluntary flight and no live undo at both
  the kiosk and a later job.
- [x] **C6 — Settle the kiosk from actual play (D9, D10).** Compare different
  actors and tools, shares and police results. Continue with unsold cash
  and cigars, stop for the sailor choice and check actual history on restore.

## D. Reconnaissance, burglary and police

- [x] **D-1 — Earn building knowledge (D21, D22).** Remove quick surveys,
  including the Tower. Verify a fresh target reaches planning eligibility
  through observation. Check the three-entry log, A/B/C and Palace exception.
- [x] **D-2 — Restore map details (D23, D40).** Check known-object limits,
  contents, alarm and power links, patrol routes and pins on multiple floors.
- [x] **D-3 — Restore work risk and learning (D31, D35).** Compare tool time,
  injuries, combat and fatigue using controlled draws. Verify learned skills
  persist across jobs and passwords while health and panic reset.
- [x] **D-4 — Restore moving spotlights (D32).** Check all 115 paths across
  12 buildings. Trace `Search.SpotTouchCount` on a dark SDL floor and compare
  contact, power switching, mask protection and evidence in the ROM.
- [x] **D-5 — Restore the Seniorenheim interruption (D33).** Reproduce the
  [extended wait](DIFFERENCES.md#measured-differences): forced flight at
  tick 600 with picture and message. Check the shorter route escapes normally.
- [x] **D-6 — Handle warnings during playback (D29, D50).** Trigger an alarm,
  lookout call and forced rest at 32×. Check speed resets until C is pressed
  again, urgent display and history for simultaneous reports.
- [x] **D-7 — Preserve evidence across jobs (D34, D36).** Compare reuse of a
  crew member and car before and after password restore. Check summary,
  pursuit, per-person traces, questioning, car search and player choices.

## E. Story, pictures and sound

- [x] **E1 — Restore late travel and story branches (D37, D38).** Test
  dossiers, Walrus guests, travel after job nine, Southampton Information,
  both Tower outcomes, Starford and full alternate endings. Skips must stop
  at decisions.
- [x] **E2 — Restore pictures and timed stills (D39, D41, D42, D43).** List
  original pictures against converted scenes, check interiors and story
  changes, and time the kiss, explosion and sleep stills with sound. Preserve
  animated intro and streets. Record size before proposing any omission.
- [x] **E3 — Refine arrangements (D45).** Compare openings, melodies, bass,
  rhythm, slides and loop timing for all 31 scores at both refresh rates.
- [x] **E4 — Restore music and effect triggers (D46, D47, D48).** Check all
  three street tracks, job and result cues, taxi variants, calls, birthday
  and alarm priority. Remove added kiosk effects. Verify gameplay draws are
  unchanged by music selection.

## F. Integrated verification

- [x] **F1 — Rehearse the full campaign (D1, D25, D39, D51).** Update the
  six-button routes, hardware checklist and release documentation. Run the
  integrated emulator, SDL and package checks in [PLAN.md](PLAN.md). Record
  password lengths, memory peaks, free ROM and any unresolved differences.
- [ ] **F2 — Check physical hardware and release readiness.** Follow
  [HARDWARE.md](HARDWARE.md) on both regions, verify the native Mac launcher
  and complete the [distribution review](DISTRIBUTION.md). Record outstanding
  checks separately from emulator results.
  - [x] Linux GX launcher callbacks, notice and package inventory review.
  - [ ] Physical 50/60 Hz flash cartridge, pad, display and sound.
  - [ ] Signed [Apple Silicon app and keyboard](../tools/genesis/macos/README.md).
  - [ ] Release owner review of rights, completion date and delivery obligations.
