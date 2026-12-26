# Genesis port scratchpad

[Three-button baseline and validation results](#cartridge-validation--2026-12-23)

## F2 — Local launcher and distribution checks; release blocked — 2026-12-26

- Same cartridge as F1 (`a8283d8b…`). The [launcher check](tests/launcher_gx.py)
  exercised the player's shared C callbacks with Linux GX. Verified title
  notices, RGB565 and 0RGB1555 conversion, QWERTY/QWERTZ input, alias and
  focus release, six-button review and three-button rejection. The player
  default restored the 22-character V1 save and displayed 86 characters.
  Forced 60/50 Hz restored all 1,337 campaign bytes from the same
  150-character V7 password. Both PCM channels were active; buffers were
  2,940–2,944 / 3,548–3,552 bytes per frame. Legacy and dense password
  screen tests passed in both regions.
- Linux aarch64: the script passed shell syntax checking and stopped at
  the platform guard for `--check`. [Signed Mac checks](../tools/genesis/macos/README.md)
  still require Apple Silicon, Cocoa, physical keyboard and audio output.
  [Console records](HARDWARE.md#run-record) remain empty. Neither regional
  unit, flash cartridge, pad, overscan nor perceived audio has been tested.
- The package inventory now requires the cue sources and launcher tests.
  Both review archives were rebuilt twice after the changes. The indexed
  developer archive reproduced the ROM byte for byte. All seven hashes
  verified. These drafts supersede the earlier F1 archives.
- [Distribution review](DISTRIBUTION.md#outstanding-release-checks):
  confirm the rights holder, platform scope, third-party permissions,
  raw material inventory and completion/delivery dates with the release
  owner. Section II specifies 14 calendar days from completion. No release
  package was published or sent. Keep F2 open for these external checks.

## F1 — Six-button campaign and local review packages — 2026-12-26

- German Profi, ROM-only, SHA-256
  `a8283d8b5b66fd2ab3fac10c693b51ceaf83783c32500e92bf9415e0c5949555`,
  checksum `C1D2`. 3,151,664 bytes linked, 3,276,800 padded; 1,042,640
  bytes remain before padding in the unbanked 4 MiB range.
- Work RAM: 30,936 bytes static (80 initialized), 32,038 heap arena,
  two-byte end marker, 2,560 stack reserve. Reusing the street list and
  chapter visit across nonrecursive calls lowered the deepest visible
  stack word from 2,436 to 2,308 bytes. Minimum free heap 19,480 bytes.
  At frame boundaries GX saw at most 4,152 queued DMA units and 49 entries
  (limits 7,200 at 60 Hz, 8,000 at 50 Hz and 80 entries). These samples
  can miss short-lived allocations, zero writes and immediate transfers.
- Separate 64 KiB VRAM: the host beam stress test used 1,525 of 1,536
  pattern slots below `$C000`, with 59 sprites overall and a worst line
  of 20 sprites / 296 pixels. Check that line for flicker on hardware.
- GX at 60/50 Hz: 4,304/3,585 frames from commitment to tick 215, then
  165/145 through the escape still and report. Both victories at 6090
  with 17 calls; separate Crown pickup at 4890 and escape at 5604.
  Per region, 15 solo saves (150–349 characters) and 14 Sabien saves
  (150–363) cold-restored exactly. The first seven are shared. All 22
  distinct codes and state digests match [E1](tests/reference/checkpoints.json).
  Dense V7 passed on all 16 pages with 2,177 of 2,240 characters.
- `python3 -B genesis/tests/validate.py --local-release -j 8` passed
  all 96 steps. BlastEm checked 14 exact cold restores per rate through
  Tante Emma, both dossiers and the Walrus birthday. The SDL panel ran
  both dialogue routes and Starford 3/3. Isolated German Profi replays
  passed with [known differences](DIFFERENCES.md#measured-differences),
  including the Tower warning at tick 1718. GX also checked alternate
  endings and the revised [controller routes](HARDWARE.md#six-button-route).
- The pinned runtime, repeat packages, seven file digests and byte-identical
  developer rebuild passed. Refresh the packages after documentation or
  launcher changes. Next: F2, including physical and native Mac checks.

## E4 — Location, story and burglary sound — 2026-12-26

- [Selector](src/cues.c): three street tracks, eight special façades,
  story cues and two taxi actions. **A** walks to a taxi; **Start**
  calls one where the prompt allows. Music and effects use separate
  draws outside the saved game. A page turn or restored backdrop does
  not count as an arrival. The first ring or knock coincides with its
  page; rapid departure can cut off later repeats.
- [German Profi comparison](tests/desktop/README.md#music-and-effects):
  78 locations, 512 street visits, 10 samples in 100 calls, 152 lines
  and both chase results. All 13 original effects occupy 200,751 bytes
  at 6 kHz. Kiosk work and menu moves are silent. The host tests check
  alarm priority, WC, police, chase, queue wrap and all seven kiosk
  plans. The Jaguar flash and every fresh skip start exactly one blast.
- On the six-button Sabien route the replay score continues through
  the escape pictures. Nine London chases lead to OK then FAHNDUNG.
  The Tower goes straight to the briefing; Starford uses FINAL.
  The focused route checks a lost chase and deadlock separately with
  controlled inputs. False warnings at 620/2060 stay silent; opening
  history at 2160 delays the siren until play resumes at 2161.
- GX at 50 and 60 Hz recorded the same 195 changes and 22 sample
  requests through Sabien's ending, including applause, cork and one
  Jaguar blast. Both victories, the Crown and 58 cold restores matched
  E1's jobs, police reports and saved states. The smallest measured
  stack margin was 124 bytes (estimated peak 2,436 of 2,560).
- Patched ROM `84dc54e17b3949d3df674fa3888a925488c1bed8eb60e9e05ad97c9608a58c63`,
  3,152,432 bytes linked, 3,276,800 padded, 1,041,872 free before
  padding. Static RAM 30,830 bytes. No additional VRAM allocation.
- Next: F1, check the campaign stack margin and rebuild both review
  packages. Perceived transitions and balance still need console tests.

## E3 — Seven FM parts and PSG harmony — 2026-12-26

- [All 31 scores](tests/MUSIC.md) use the desktop mixer interval of
  2,423 samples at 44,100 Hz. The second operator pair on FM3 carries
  a separate part, including STREET3's second bass. The former 3,390
  missing attacks now play on FM (3,361), PSG harmony (28) or the
  TITLE kick (1). TITLE's invalid instrument 207 keeps default 8 in
  both the probe and converter. Of 13,798 percussion hits, 431 share
  a PSG channel with a simultaneous hit and use the stronger accent.
- The desktop HSC/OPL trace and the host driver agreed through the
  first repeated row: 50,112 ticks, 28,974 FM and 63 PSG pitched
  attacks, 853 slides. GX at 50/60 Hz played the linked scores through
  the first wrap with maximum errors 0.493/0.495 frame. The test sets
  score pointers on the idle title. Stereo levels and timing don't
  establish a timbre match. FM6 remains masked during DAC effects.
- Updated [listening and controller routes](HARDWARE.md#six-button-route).
  GX checked 22 distinct guide checkpoints per rate on E2, including
  the 16-hour wait and garage restore. The frozen E1 profiler and
  BlastEm reruns also passed after separating their inputs from E2.
- The first 60 Hz cue run failed on the transition from Starford to
  the credits. The ordinary result handler requested FAILED even on
  victory because both wins set `campaign.ending`. Bypassing that
  request restored FINAL → END → TITLE. The Sabien campaign listener,
  alternate endings, stills and linked loops then passed in both regions.
- Patched ROM `3abf4bffc6e7ce6ef0dbd75cffe2a83862335b590fd676a68261f3ab927ce3db`,
  3,008,096 bytes linked, 3,014,656 padded, 1,186,208 free before
  padding. Static RAM 30,804 bytes. No additional VRAM allocation.
- Next: E4, restore the original location, story, job and effect cues.

## E2 — Interiors, story pictures and escape sequences — 2026-12-26

- [Picture inventory](PICTURES.md): 253 PICT records, 82 locations and
  79 direct script calls. The linked ROM checks cover 67 street/story
  maps, 207 animated poses, two Jaguar map swaps and 134 portrait-sized
  crops, including 39 pictures for 49 loot records. No capacity cuts.
  The newspaper at (120,60) is inferred from ZEITUNG: SDL row 166 is
  empty. Garage poses move (+4,−2) to tile boundaries and six whisky
  lines are clipped. Pursuit is still summarized on the police panel.
- German Profi SDL and the host renderer matched 6,720,000 pixels on
  25 entry floors at six knowledge levels, 13 story insets, phone and
  room restoration, garage poses and the cycles of 38 animated streets.
  The SDL probe intercepts delays and sound. [Timing tests](tests/desktop/README.md#story-pictures-and-timing)
  cover the kiss (180 ticks), suitcase (150), sleep (10 per game minute)
  and Jaguar (150 + 200 + 260). Fresh A/B/Start advances the stills.
  The last family picture waits for input.
- Six synthetic checkpoints in GX at 50/60 Hz confirmed the waits,
  dialogue return, family card, title and nonzero audio. One blast
  starts within one frame of the first flash. The burning car remains
  visible through the next panel upload. See [console routes](HARDWARE.md#e2--pictures-and-timed-stills)
  for reproduction; console testing and listening remain open.
- After Seniorenheim, GX matched SDL's 80×64 escape pictures. At tick
  384 picture 211 lasts 100/120 frames (50/60 Hz). After the tick-600
  interruption, 213/215/211 last 67/67/100 or 80/80/120. The campaign
  stays fixed until they clear. Both paths retain £311. ASan/UBSan
  passed follow-up, police and all 38 floors × four outcomes × two rates.
- Both GX victories at both rates matched the 15 solo and 14 Sabien
  [E1 saves](tests/reference/checkpoints.json), including every code
  and all 1,337 campaign bytes after cold boot. Validation now checks
  this baseline as well as regional agreement. All 18 isolated SDL
  replays and the separate Crown route passed. The Tower lookout's
  emergency pictures retained the same timings and live RNG. BlastEm
  matched all 14 cold restores per rate through Tante Emma.
- Patched ROM `fb167988898ef37891e8f17ed26b4c6c5df4c30c22de08b6d02eabf52acc4d17`,
  checksum `35EB`, 2,988,896 linked, 3,014,656 padded, 1,205,408 bytes
  free before padding. Static RAM 30,792 bytes (+16). The interiors
  reuse the panel buffer and 720 street tiles. Escape pictures borrow
  three disjoint sets of 80 unused tiles per floor. The beam stress
  test still uses 1,525/1,536 patterns and up to 20 sprites per line.
- Next: E3, compare openings, harmony, rhythm and loops for all 31 scores.

## E1 — Travel after job nine and story branches — 2026-12-26

- Choose where to go and when to wait after job nine. B in the hotel
  room returns to the password menu. Southampton Information consumes
  one action draw but no time. C skips marked dialogue and stops at
  decisions. Gludo's approach can be repeated before confirmation.
- [German Profi SDL](tests/desktop/README.md#late-travel-and-story-branches-e1):
  371 trace rows across five controlled runs. Cartridge C matched 169
  occurrences of dialogue keys, portraits and story files. The probe
  supplies inputs and final mission results. GX at 50/60 Hz confirmed the
  Palace and Tower dossiers (255/5 and 175/0 knowledge/strike), Justin,
  Eric and Ben's greetings in order and all three placements at the Walrus.
  The synthetic hotel checkpoint also exercises the disguise without
  assigning the Tower. Guest moves and random draws commit together.
- [V7](PASSWORDS.md) records new acquaintances newest first. V1–6
  imports retain known people in ID order after any new introductions.
  The six early checkpoints used 117, 164, 150, 154, 156 and 174 symbols
  from kiosk preparation through Tante Emma. All 1,337 meaningful bytes
  matched after cold restore. The dense test entered 2,177 symbols,
  checked 57 acquaintances and 83 skills and read all 16 pages both
  ways at both rates. The bound remains 2,233 of 2,240.
- Both regional GX runs covered the raid, Dart, family, prison and
  monastery, plus Lucas and Highgate. Seventeen distinct passwords
  across these routes restored identically. The portable suite passed,
  as did ASan/UBSan on passwords, story, chapters, walking, telephone,
  organization and settlement.
- From Victoria to both victories: five birthday greetings on Sabien's
  route, interactive flight, interrupted Southampton, 15 solo and 14
  Sabien cold restores per rate. The birthday detour changes later draws:
  the 1936 Fiat survives job eight. After Briggs arrives, sleep once on
  Sabien's route to avoid a radio alarm at Starford. Both endings took
  17 calls and 6,090 ticks. Nine isolated SDL jobs matched each route.
  The separate Crown comparison matched all 31 interactions, £850,000
  at tick 4890 and escape at 5604. GX had two false reports (105 seconds
  of deviation) and SDL none. [Details](tests/desktop/README.md#measured-route).
- The [physical checklist](HARDWARE.md) has 20 checkpoints verified
  by cold boot in GX at both rates. BlastEm: 41 boots and 14 restores
  per rate through Tante Emma, peak 3,869 frames in one process. No
  physical console tests.
- Patched ROM `9a0e0751ca9588026b31788ba92f5e08ae6617b36b999f2dd221072b4b8d8c20`,
  2,650,188 linked, 2,752,512 padded. Static RAM 30,776 bytes, heap
  arena 32,198, stack reserve 2,560. No new VRAM allocation.
- Next: E2, original pictures and timed stills. The separate SDL panel
  diagnostic still expects an obsolete dealer quote; migrate its route
  to the real settlement before F1.

## D-7 — Police records and optional investigation details — 2026-12-26

- Ordinary inquiries now store recognition for 58 people and raw
  suspicion for 27 vehicles. Changing paint, selling a car or losing
  it to the police preserves the underlying record. C opens details,
  Left/Right changes pages, B returns to the summary and A continues.
  Browsing uses the resolved report and consumes no time or draws.
- German Profi SDL and cartridge C: 29 routes, 57 results, 108 person
  records, 214 evidence sheets and 2,971 ordered draws, including 556
  resident draws. With identical initial car rolls, retaining the first
  inquiry changed effective suspicion from 61 to 112 and caused seizure.
  See [the controls and comparison scope](tests/desktop/d7.md).
- Genesis Plus GX, 50/60 Hz: both sailor answers, pursuit, all seven
  traces per person, questioning, car search, wrap and return. After
  the kiosk Matt/Justin/Fiat were 26/0/255. After Tante Emma: 23/6/255,
  four-hour search, Fiat seized, £129 wallet and £128 unsold. Direct
  and cold paths matched all 342 report and 1,280 campaign bytes. A V5
  import kept the training and started at 0/0/50; that crew kept the car.
  Forced rest, confession, pursuit loss and deadlock used controlled
  RAM edits. V6 dense stress: 2,177 symbols; bound 2,233/2,240.
- Pad-only recovery: buy the Ford Model T and repaint it grey (£101).
  After job four sell the accumulated loot to Maloya and trade the Ford
  for the 1936 Fiat. Both endings reached credits and title at both
  rates. Twenty distinct V6 cold restores per rate matched. Both sets
  of nine isolated German Profi SDL replays matched through escape.
  Those replays use stock crew and cars; GX checked the actual purchases
  and police records. The register, safe, four-seat, alternate and Lucas
  routes passed. BlastEm checked both inquiries and cold restores at
  both rates in separate processes under its 3,999-frame limit.
- Portable suite and ASan/UBSan passwords, settlement, missions, lights
  and two-job evidence passed. ROM
  `a8b92f20677c7d060c883b6a8046759449f0597ac0df66fbbfa26f27cf669e83`:
  2,647,620 linked, 2,752,512 padded. Static RAM 30,660 bytes; 32,314
  heap arena, 2,560 stack reserve. Details reuse the existing menu.
- Next: E1. Restore dossiers, ordered Walrus guests, travel after job
  nine, Southampton actions and alternate endings. Preserve V6 imports.

## D-6 — Playback warnings and history — 2026-12-26

- X pauses for the current job's last 32 reports, newest first. Up/Down
  scroll; X/B resumes. Audible alarms take priority over injury, lookout
  and rest. An urgent event stops 32× on that tick. Hold C to stay at
  1×, release and press again to accelerate. Silent alarms also stop
  acceleration without revealing their cause in the panel, log or audio.
- Genesis Plus GX, 50/60 Hz: Matt's warnings at 620 and 2060, guard
  alarm and siren at 2160, flight at 2175. The drill triggered silent
  dispatch at 765. Frank rested at 3479 on a 4,600-step pad route.
  The Starford example reset speed three times and finished at 6090.
  The two Seniorenheim outcomes still matched German Profi SDL.
- Controlled test: after injecting exhaustion and controlling the random
  draws, German Profi SDL and GX agreed on all five reports at tick 2.
  History froze the clock and RNG. The silent alarm SDL trace reported
  just the passing patrol. ASan/UBSan planner, Tower and Starford tests
  passed, including 1,268 preview frames, ring wrap, PAL fractional
  timing and the delayed injury warning (host only).
- ROM `81a7f920dca64a22102bf1aae92b543680a00f49a394fc48444d209ec5602ed5`:
  2,639,108 linked, 2,752,512 padded. Static RAM 30,494 bytes, including
  192 bytes of history entries. Existing panel patterns and sprites.
- Next: D-7. Carry recognition and raw vehicle suspicion between
  investigations. Keep the report frozen while inspecting details.

## D-5 — Seniorenheim interruption — 2026-12-26

- The editor can plan past 200 seconds. Live play interrupts at tick
  600 before the next action. Holding C cannot dismiss Matt's message.
  Press A, B or Start to proceed to the emergency escape and inquiry.
  The portable tests cover completion on ticks 599 and 600, and a
  manual flight confirmed at 599. Review still seeks past the event.
- German Profi SDL and Genesis Plus GX, 50/60 Hz: the V3 Pink Villa
  checkpoint plus a full watch gave a normal escape at tick 384.
  Adding a three-minute wait produced 216 waiting ticks, picture 217,
  `PLAYER_ACTION_1` and emergency escape at 600. All 5,120 pixels
  matched after palette conversion. Both routes retained £311, trained
  Matt's locks to 55 and Justin's driving to 121, and cold-restored
  after the police station. SDL's dialogue callback recorded the
  original portrait ID and text; GX uses the planner's text panel.
- Portable suite, runtime, seven ASan/UBSan tests, the nine isolated
  SDL jobs and the spotlight and work probes passed. ROM
  `ebeee6c9a0bf74eb4fed29067435e63b4d97c7a3881670b9f551442d1e59a243`:
  2,630,564 linked, 2,752,512 padded, 30,260 bytes static RAM.
  Six sprites reuse 80 atlas patterns after the map transfer. The
  converter checks for overlap with every Seniorenheim object.
- Next: D-6 playback warnings, history and speed reset. Check forced
  flight at 599 again when changing playback controls.

## D-4 — Moving spotlights — 2026-12-26

- German Profi SDL and the portable simulation matched 115 paths in
  12 buildings, 220 points, 268 one-second samples and eight evidence
  rows. Only the unaffected burglar's random emergency walking minimum
  used a range comparison (80–119). Five Tate paths lack a controller
  and one Natural Museum path is empty. Of 109 drawable paths, 31 can
  leave photo evidence. Profi clears the contact area for the others.
- Genesis Plus GX, 50/60 Hz: synthetic checkpoints supplied knowledge
  and equipment. Pad input drove editing, undo, review and playback.
  At Tate, Matt was exposed at ticks 69 and 72. At Madame Tussaud the
  lights went off at 197 and on at 311. Justin was exposed six times
  through tick 327. Both masks reduced photo evidence from 255 to 170
  without changing the random sequence. GX matched all seven trails
  per person. Checked the visible outlines and both Tower floors.
- Portable suite, runtime and ASan/UBSan map and spotlight tests passed.
  ROM `eb6f5c75746b191671a137b9a110d3cd2daa84405271ce957a93803f331218fb`:
  2,632,056 linked, 2,752,512 padded, 30,260 bytes static RAM. The 35
  beam patterns reuse the survey slot. Peak 1,525/1,536 pattern slots
  and 59 sprites; stress reached 20 sprites and 296 pixels on one line.
  Pins can cover a beam, and scenery or bags may drop off a crowded line.
  Physical flicker remains untested.
- Next: D-5. The V3 Seniorenheim route starts with original skills;
  check its own gains separately from the trained longplay.

## D-3 — Work risks and individual learning — 2026-12-26

- Restored live work rolls, injury, fight damage, fatigue and practice
  for the acting burglar. V5 saves individual skills. V1–4 retain their
  offer totals and start with original skills. Health and panic reset
  each job. The dense V5 test used 2,022 of 2,240 characters.
- German Profi SDL: 581 rows in 14 controlled cases. Seven kiosk plans
  matched 84 actions, 1,504 paired snapshots, 3,580 ordered playback
  draws and 293 chase/evidence draws per rate. The combat threshold
  case uses 87 ticks at zero knowledge; the watched Tower uses 75.
  Portable suite and ASan/UBSan checks of work, planner, mission,
  settlement and password handling passed.
- Genesis Plus GX, 50/60 Hz: 20 kiosk cold restores per rate, organization,
  drafts, both sailor replies, sales, Lucas, lookout and rest passed.
  On the register route Matt's locks rose 40 → 55 → 70 and Justin's
  driving 110 → 121 → 133 through Tante Emma. Maloya paid £190 gross,
  £117 net. Both endings and alternate routes passed. Nine solo captures
  and the watched Crown matched across regions and in isolated Profi
  SDL replays. The replays start from supplied plans and clocks.
- ROM `2f16b42494dea7eb15120bfb83ea8f75f1582673ca784b915ad57f5016ed34f4`:
  2,618,232 linked, 2,621,440 padded, 30,004 bytes static RAM. No
  additional VRAM allocation. Runtime check passed. The standalone
  Starford example uses seed 1; campaign jobs use the saved generator.
- Next: D-4 moving spotlights. Car and person suspicion still reset
  between jobs until D-7. Physical checks remain outstanding.

## D-2 — Interior maps and patrols — 2026-12-26

- **Umsehen**: Z opens the selected object's contents. X cycles known
  panels, Y toggles guard routes and C changes floor. Unknown endpoints
  are omitted from both lines and counts, even when SDL would expose
  them. Links and paths use eight-pixel tiles; pins use pixel positions.
- The portable suite, ASan/UBSan map test and runtime check passed.
  Selection was checked at all 256 knowledge levels on 38 floors.
  The German Profi SDL probe loaded floors directly and matched 1,467
  accessible objects, 405 loot entries, 341 connections, 33 patrol starts
  and 3,490 occupied route tiles. It skips the desktop menus.
- Genesis Plus GX, 50 and 60 Hz: checked the safe's two pages, Villa
  alarms and patrols on both floors, Kenwood power and alarms, the exit
  to title, and the 19-minute interior visits. The Tower showed six
  pins downstairs and only Matt upstairs in planning and live play;
  rewinding review restored all six at the car.
- ROM `b415c7cc790664637aaf93e29db45eec07fc265b1fc6c3afacf67bb871231845`:
  2,612,340 linked, 2,621,440 padded, 1,581,964 free before padding.
  Static RAM 29,488 bytes. VRAM increased by 48 patterns (1,536 bytes).
  Survey peak: 37 sprites, up to 13 sprites and 112 pixels per scanline.
- Next: D-3, work risks and individual learning. The D-3 controlled
  fight fixture needs its original duration when using D-1's new Crown
  capture. No physical hardware checks yet.

## D-1 — Earned observation — 2026-12-23

- Removed **Besichtigen (1h)**. **Beobachten** is the last street choice.
  At the Tower, Down, A starts the round trip. Both legs roll travel time
  and record departure, resident moves and arrival checks. The assigned
  Tower permits planning at zero knowledge in German Profi SDL. Ordinary
  jobs need 128. Starford's story map is already known.
- Full portable suite and sanitized observation UI passed. German Profi
  SDL matched 117 cases across 26 schedules, 5,744 events and 117,891
  controlled strike draws. It also checked the original planning decision,
  Palace refusal, direct Tower assignment and both journeys.
- GX 50/60 Hz: 120 blocked planning; 128 at the jeweller and 130 at
  Tante Emma opened organization. Checked A/Start, C, the three latest
  reports, and B through six patrols until 05:30. SDL can lose an early
  stop to a later patrol; the pad remembers it. The Palace guard refused
  both before and after the plans. The Tower watch from V1 returned at
  12:39 with knowledge 255 and strike 219. After a restore both regions
  took £850,000 at tick 4,890 and escaped at 5,604, matching Profi SDL.
  Both Victoria runs continued through the £128 Tante Emma job at tick 173.
- GX 50/60 Hz also passed the alternate routes (including the sailor,
  Dart, family, Starford prison and emergency flight) and both Lucas
  replies. The observed Highgate job took 1,119 ticks; selling the bones
  paid £1,060 net. The hotel clock read 23:07 after the sale.
- Solo and Sabien reached credits and title at 50/60 Hz on the same ROM.
  Nine captured jobs per route and 20 distinct saved states matched
  across rates. Sabien's nine jobs also matched isolated Profi SDL
  playbacks, with the known extra desktop lookout warning at tick 1,718.
  Targeted BlastEm routes passed at both rates through recruitment,
  observation, Tante Emma and cold restores. The extended BlastEm run
  was stopped at the checkpoint. Full release validation remains for F1.
- ROM `56655deb3736e7ac3175533d30bb42a1f0dd298a3dde2ba63df2218ebd159de4`:
  2,600,320 linked, 2,621,440 padded, 1,593,984 free before padding.
  Static RAM 29,472 bytes. No new VRAM allocations. Runtime check passed.
- **Paused after D-1.** Next: D-2, map details and overlays. On this
  checkout `build/genesis/d2-c6/d2.patch` applies to D-1. This is a
  private candidate; the tracked ROM still ends at D-1. Run `check.py`
  before `desktop/maps.py` because the latter uses `check-investigate`.
  The staged D-2 image passed both GX map tests, the portable suite and
  the 38-floor SDL comparison, including the sanitized host renderer.
- Later work under `build/genesis/` is local and incomplete. For D-3
  reconcile `d3-c6/d3-complete.patch` with the changed validation list
  and desktop notes, then merge controller updates. The combined private
  `d3-next` passed the host tests but `desktop/d3.py` stopped in `win`
  at the planned-duration assertion. Recheck that fixture against the
  watched Crown timings before accepting it. No D-3 or later integration
  is signed off. Hardware, native Mac and rights checks remain open.

## C6 — Kiosk investigation and trade — 2026-12-23

- The chase now precedes the room departure and its ten minutes. Investigation
  advances residents at each delay. The report shows seconds, unsold loot,
  share, car strike and recognition per burglar. A continues; Start skips
  dialogue up to a decision. Save at the hotel before the sailor. Showing
  him the goods leads to prison. Denial allows normal travel and trade.
- German Profi SDL: 13,967 rows, 31 cases and 28 reloads. Full host suite
  and 12 ASan/UBSan runs passed. `settlement.c` checks the original tracks,
  1,314 police draws and 19 bids. Seven controlled planner replays passed
  at both rates with C2's known tool and draw-order differences.
- GX 50/60 Hz: 20 kiosk cold restores per rate, both sailor replies,
  backtracking, four sale combinations and refusing both bids. Matt at
  the register: 215 ticks, 62%, £190 unsold at 14:48. Justin with axe
  and hammer: 294 ticks, 61%, 14:54. Both containers: 271 ticks, 63%,
  £280 cash and £100 cigars. Selling both returned £200 from £318.
  The original refusal and sale history, equipment, RNG and placements
  survived cold boot. Two-, three- and four-seat drafts passed, as did
  commitment, pause/resume, the Lucas sale, lookout, fatigue and Crown.
- GX solo, Sabien, alternate endings and the Sabien audio route passed at
  50/60 Hz. The nine captured jobs matched across regions and against
  isolated Profi SDL playbacks. The desktop's extra Tower warning at
  tick 1718 still had no effect on escape. Normal register playback took
  4,301/3,585 frames at 60/50 Hz. The hotel password before the sailor
  matched after normal playback, fast playback and cancelling flight.
- ROM `51b4b0f77f3403e2ccdc5cbc5171f2a5a9e6a1d5aef5adfd2a1b62c1c493302d`:
  2,603,136 linked, 2,621,440 padded, 1,591,168 free before padding.
  Static RAM 29,472 bytes. Draft and kiosk samples left 20,944 free heap
  with peak estimated stack 2,040/2,560. No new VRAM allocations.
  Runtime check passed. The separate C2 full validation and hashes passed.
- Next: D-1, replace surveys with timed observation. D-3 must replace
  the first-job capability adjustment with persistent skills. D-7 must
  persist recognition and car strike and reuse the resolved report.
  Physical hardware, native Mac and release review remain outstanding.

## C5 — Commitment, time and flight — 2026-12-23

- Start opens review; a second Start asks for confirmation. B/C cancels.
  A starts the job at tick zero and consumes the draft. Leaving organization
  costs 443 minutes, committing costs 27,153. Each moves two residents once.
  The Tower and Starford bypass both charges. Live B cannot rewind. Start
  pauses for emergency flight; B/C/Start resumes, A flees on the next tick.
- Fresh German Profi SDL: 5,281 rows across 25 C1/C5 cases. Per region,
  `commit.c` checked 32 charges, 64 resident moves and 14 attempts. Four
  charges precede desktop file-picker exits; the cartridge has no picker.
  Host suite, 14 targeted ASan/UBSan tests and seven controlled kiosk routes
  passed. The preview check covered 976 frames. C2's draw differences remain.
- GX at 50/60 Hz verified the prompt, live B, paused flight, draft retention,
  cold restore and first milestone. Empty kiosk and Tante Emma plans ended
  on tick 1, unfinished ones on 106 and 71. Flight after ten steps ended on
  11 in both buildings, preserving momentum without another walking trace.
  Lookout, exhaustion, Starford flight and both Crown captures passed.
  Normal register play took 4,301/3,585 frames at 60/50 Hz. Fast play
  and cancelling flight reached the same campaign bytes as normal play.
  The isolated C4 host rerun and final BlastEm sweep passed too.
- ROM `3c213d2a4dce9ebf530d53defceeddc40dff4ed91ec9605abc0fe18380bf3b0d`:
  2,607,496 linked, 2,621,440 padded, 1,586,808 free before padding. SGDK
  `_bend` at `$FF7250`. Runtime digest passed. No new VRAM allocations.
- Next: C6. The ordinary police path now owns committed kiosk attempts.
  The empty kiosk returns ten minutes early and some shares still omit
  learning. Update the sale, history, password and longplay fixtures with
  settlement. Full validation and physical checks remain outstanding.

## C4 — Timeline review and precise waits — 2026-12-23

- Start opens **Vorschau** at tick zero. A switches tracks, X/Y jump by
  action, Left/Right move by tick, Up/Down by second. C rewinds and Z
  jumps to the selected track's end. B resumes editing the original
  burglar. Under **Warten**, Z adjusts a preset in ticks or seconds.
  Justin's nine-tick handoff wait now matches the single SDL action.
- Host ASan/UBSan: 944 preview frames matched replay from zero, including
  seeks, stalled radio, capture, fixed partners and the 65,535-tick limit.
  All seven Profi SDL plans matched after draft resume, review and editing
  at both rates. The C2 draw exceptions remain. GX and BlastEm at 50/60 Hz
  checked Justin's single 214-tick wait, both tracks and Matt's £0 → £190
  at ticks 148 → 149 in both seek directions. GX also checked held Start,
  four-person review, the full draft, Starford and return to title.
- ROM `72d2a5aecb86b460a3a3ef6b4660f4a63a4b47e4762f535d4449c582502a4052`:
  2,613,528 linked, 2,621,440 padded, 1,580,776 free before padding.
  Static RAM 30,568 bytes. Review reuses the editor and live job, with no
  new VRAM. Draft and Starford samples: 19,848 minimum free heap and
  2,262/2,560 estimated peak stack. The broader C2 London profile left
  just 76 bytes at 60 Hz and 102 at 50 Hz. Recheck before release.
- Limitation: changing the followed floor or rewinding rebuilds the preview.
  Returning to Matt's 5,804-tick Starford edit took about 55 seconds in GX.
  No physical console checks. Next: C5, explicit confirmation, one charge
  and irreversible consequences. A second Start still launches playback.

## C3 — Resume one session draft — 2026-12-23

- **C, X** keeps a plan. Reopen with the same building, crew, driver and
  car. Keep all previously owned tools; additional purchases and repairs
  are allowed. The planner rebuilds from current mission data. **C, Y**
  asks to discard. Replacing recorded tracks and clearing one populated
  track also require confirmation. Title and password entry preserve the
  in-memory draft. Power-off loses it. See [passwords](PASSWORDS.md).
- Host tests and GX at 50/60 Hz verified cancellation, replacement, cold
  boot, four-person driver recall, the Tower and fixed Starford partners.
  Justin's empty track preserved Matt's work at tick 140. Tante Emma resumed
  at 68 and 128, yielding the same £128 and password as uninterrupted play.
  All 14 controlled kiosk traces matched C2 byte for byte after resume,
  including the ASan/UBSan run. Both rates passed the kiosk, organization,
  phone, grave, lookout and cartridge checks. The C1 integrated validation
  and hashes also passed (`validation-r7qmpc0s`).
- ROM `d7580cb616891e457a852f7a7bdf8752b4ef2c8aedaae965ddfc3b435441c1a4`:
  2,609,432 linked, 2,621,440 padded, 1,584,872 free before padding.
  Work RAM 30,568 static; editor 8,144 plus 22 bytes for recall. GX filled
  and restored the 8,064 action bytes with 2,016 alternating moves; host
  tests used 2,688 waits. Both refused overflow. GX draft tests sampled
  19,848 minimum free heap and at most 2,116/2,560 stack bytes. No extra VRAM.
- Next: C4, timeline review and fine waits. Start still goes straight to
  playback. C5 will apply charges and consume the draft on commitment.
  No physical console or Mac launcher tests here.

## C2 — One planner for all burglaries — 2026-12-23

- The kiosk opens the ordinary crew planner directly. Removed the zoom
  editor, imports and separate artwork. X/Y cycle reachable targets, A
  records the suggestion, Z lists legal actions, B undoes and C opens crew
  commands. Each object, guard or bag appears once regardless of contents.
  The car limits the crew to two, three or four. If several partners can
  drive, select the driver again after restoring a password.
- [Seven German Profi SDL cases](tests/desktop/README.md#kiosk-editor-and-playback)
  matched the portable pad editor and replay with controlled draws at
  50/60 Hz, including ASan/UBSan: 84 actions, 1,504 paired snapshots, 14
  tool uses and 3,552 shared draws per rate. SDL makes 28 more work rolls.
  On 162 ticks each of `safe` and `axe`, lookout and fatigue draws occur
  in a different order. Revisit these differences in D-3.
- GX at both rates checked X/Y with two bags and the safe, alternate tools,
  pins, undo, switching, ten kiosk outcomes and cold restores. The synthetic
  Morris test makes Justin driver on track three; only Richard waits on
  track four. The register job took 4,302/3,585 frames at 60/50 Hz.
  With Justin's track empty Maloya bids £175 and Matt has £120 at 15:33.
  Recording her 214-tick wait gives £129 at 15:54. BlastEm verified the
  £190 and £380 routes, cancellation and restores at both rates.
  GX completed both endings. Seven job clocks changed; SDL matched all
  nine jobs and the separate Crown capture.
- ROM `7a3cfb0c2a80e29a04b9bbf5aee2bd7285f8470e493db08f65ac1f134cd29fc3`:
  2,610,664 linked, 2,621,440 padded, 1,583,640 free before padding.
  Work RAM 30,552 static. Floor rendering reuses 43,680 bytes of pattern
  VRAM for the atlas, markers and HUD (font at tile 1,253 in both regions).
- Next: C3, keep one session draft. Start still replays immediately.
  C4/C5 cover review, commitment, charges and failed attempts. C6 replaces
  the temporary first-job settlement. No physical hardware checks here.

## C1 — Regular kiosk organization and first password — 2026-12-23

- Accept Briggs's offer and return to the hotel for Pooly's call and the
  credits. C at the hotel saves the live campaign. Restore without another
  arrival scan. Recruit on the street or by phone, shop at Mary's and
  trade the Fiat at Marc's. Selecting the kiosk uses ordinary organization.
  A sole owned car is selected automatically. A confirmed driver is saved
  through crew membership. Offers alone never select a driver.
- [German Profi SDL](tests/desktop/README.md#kiosk-organization-and-the-first-checkpoint)
  reproduced 5,281 rows across 25 cases. GX at 50/60 Hz matched six
  organization checkpoints, including Frank, refusal, sale and replacement.
  The replacement Fiat cost £260 and retained condition 40. Cold restores
  preserved visits, recruits, vehicles, purchases, cash, clock and RNG.
  The 105-character Justin/crowbar checkpoint has £12 at 14:23. The quick
  register route ends with £116 at 15:37 after Maloya's £169 bid. Both
  endings and all nine subsequent job captures passed in GX; seven clocks
  changed from B8. The SDL panel diagnostic checks the London handoff.
- BlastEm at 50/60 Hz confirmed cancellation, preparation, the £380 safe
  and register plan, the £190 register plan and cold restores. Split the
  route at hotel passwords to stay below the core's 4,000-frame limit.
  ROM `c6166686fa68acd80e93c9281d8fbdc2a8739e22a2f90cc6d0b159bc116cbaee`:
  2,637,024 linked, 2,752,512 padded, 1,557,280 free before padding.
  Work RAM 31,576 static. GX 60 Hz measured 18,840 minimum free heap
  and an estimated stack peak of 2,318/2,560 bytes. No new VRAM allocations.
- Next: C2. The kiosk adapter still has only two tracks. Replace the zoom
  editor and imports with the full planner. Organization charges, failed
  attempts, work-based shares and unsold cash remain for C5/C6. No physical
  console or native Mac checks here.

## B8 — From Victoria to Briggs on foot or by taxi — 2026-12-23

- Start a real campaign at Victoria. The [Goldberg walk](tests/desktop/README.md#victoria-station-and-briggs)
  reaches Briggs at 10:27, then the room at 12:02 with £18. B can revisit
  dialogue before confirming. Refusal leads to the monastery or the ring.
  At the hotel choose **London erkunden**. B outside the room stays put;
  cancelling a taxi returns to the pickup after the 20-minute ride. The
  taxi menu uses fixed story order because saves only record membership.
- `validate.py -j 8` and `sha256sum -c` passed (`validation-3rw0utvd`).
  German Profi SDL: 19 games, 4,370 rows, all 20 reference departures.
  Host opening: 878 matching rows across 15 routes. GX and BlastEm at
  50/60 Hz checked both answers, cancellation, early pub and train access,
  closed doors, paid journeys, the kiosk and Tante Emma. The register
  route now gives £121 at 14:58 (114 characters). Street regressions also
  retain the earlier £110 code. BlastEm reboots after recruiting and
  surveying to keep each run below 4,000 frames.
- GX completed both endings and the alternate routes. Only the nine
  clocks changed in the solo capture; SDL replay matched all nine jobs.
  ROM `71bf53245212b082cbf906ae58a9465baa16c20324535b432c817995cb609947`:
  2,652,516 linked, 2,752,512 padded, 1,541,788 free before padding.
  Work RAM 31,572 static, 18,844 minimum free heap. Estimated stack
  2,362/2,560 bytes in both regions. Recheck that margin after changes.
  No new VRAM allocations or physical console checks.
- Next: C1. The separate kiosk preparation and settlement still use a
  temporary `gameFromLondon` bridge. Replace the shop and fixed crew
  with normal organization. The one-hour surveys remain until D-1.

## B7 — Information and crew skills — 2026-12-23

- **Bekannte** shows LOOKD descriptions until Matt has the contact's file.
  Full records include occupation, attributes and skills. Crew selection
  shows **Aufpassen** beside the other six abilities. In **Beute**, A opens
  individual items with the original planner's value, weight and volume.
  The desktop Information menu itself only shows totals.
- `validate.py -j 8` passed (`validation-hcqx4et1`). German Profi SDL:
  [496 trace rows](tests/desktop/README.md#information). Portable panels
  matched 58 profiles, 57 descriptions, 113 skills and 49 individual items.
  Per-building checksums matched over 1,827,840 estimates. GX checked the
  crew list, Marx's bones, file access, German text and both endings.
- GX and BlastEm at 60/50 Hz: reopening Tante Emma at knowledge 128
  changed £385 to £511. Turning pages kept the quote. GX at 255 gave
  £630 twice. Per D30 the preview uses a local copy of the RNG per visit;
  only the one-minute entry charge moves residents. Direct finale access
  is free. Learned skill changes across jobs remain D-3.
- ROM SHA-256 `e456426c600a23591d5a418ff2292dd2c18b4beeff127dfcb45ccb6c2a81324e`,
  2,708,032 linked, 2,752,512 padded, 1,486,272 free before padding.
  Work RAM: 31,760 static, 18,656 minimum free heap, peak stack estimate
  2,240/2,224 bytes at 60/50 Hz. Existing panel VRAM allocation; no
  physical display check. Next: B8, ordinary travel from Victoria onward.

## B6 — Trading, repairs and paint — 2026-12-23

- Restored German purchase and resale dialogue, dealer questions, repeat
  offers, refusals and separate clock charges. Start previews preserve the
  gameplay RNG. Each dealer category is quoted once per request; items in
  it use ID order because the inventory lacks acquisition order. The kiosk
  still has its own preparation and settlement until C1/C6.
- The garage offers overhaul, body, tyres, engine and paint. Include menu
  transfers in the half second per increment. Pay once up front, then on
  each timeout. Paint is charged before color selection. Missions, police,
  deadlock prices, Information and Marc use the current car. Factory cars
  retain V3 codes. [V4](PASSWORDS.md) saves changes even after a sale;
  dense test 1,879/1,960 characters, Campaign 1,082 bytes.
- `validate.py -j 8` passed (`validation-ojirmfp9`). German Profi SDL:
  70 cases, 751 repair polls, 855 clock calls, 1,769,472 car bids and
  60 dealer outcomes. Portable checks: 135 quotes and 108 full repairs.
  Genesis Plus GX at 60/50 Hz measured 30/25 frames per repair. From the
  15:01 checkpoint, £32 bought nine increments and blue paint. The
  123-character code restored condition 83 and color 8. Marc paid £437,
  asked £550 and refused £515. Both endings and BlastEm routes passed.
- ROM SHA-256 `6169614cf42d957716d06853dfca50ea40527066fad33147164ef3c65dde5a71`;
  2,711,380 linked, 2,752,512 padded, 1,482,924 free before padding.
  Work RAM: 31,768 static, 18,648 minimum free heap, estimated peak stack
  2,240/2,224 bytes at 60/50 Hz. The 270 overlays matched all 12,441,600
  SDL pixels. Fifteen maps share the existing VRAM banks, 365 patterns
  maximum. No physical hardware test. Next: B7, expand Information.

## B5 — Hotel telephone and individual recruitment — 2026-12-23

- Press Z in room 3. Calls cost four minutes before the directory opens,
  even on cancellation. Only London residents get a line draw. The list
  uses object ID order because passwords preserve contacts without their
  acquisition order. Organization now requires an accepted offer. Unused
  recruits stay available after the selected crew returns.
- German Profi SDL: 520 trace rows, 18 calls, 11 decisions, all nine line
  draws, 43,776 quotes and 10,752 refusal calculations. All 5,120 pixels
  of picture 175 matched after Genesis color conversion. The overlay uses
  72 spare patterns in the room's existing VRAM allocation.
- Genesis Plus GX at 50/60 Hz: Justin busy at 15:05, £110 on hand, 38%
  demand refused at 15:09 (sympathy 24 → 20), accepted at 15:13. Briggs
  absent at 15:17, no line draw. Cold restore matched the roster, three
  offers, popularity 90 and RNG `473de9e2`. Both Lucas responses and the
  Highgate sale passed. BlastEm restored Justin before Tante Emma.
  The new draw order allows the original 18 steps at Old Curiosity on
  both routes; the old solo wait led to a Starford radio alarm.
- `validate.py -j 7` (`validation-8h5nvnv3`), ROM SHA-256
  `451cfa16e15f3c1ac6c5db98c933b996be0e7fd0234f158beb8e027def019d30`;
  2,680,164 bytes linked, 2,752,512 padded, 1,514,140 free before padding.
  Work RAM: 30,966 static, 19,450 minimum free heap, estimated peak stack
  2,312/2,300 bytes at 60/50 Hz. No physical hardware test. Opening hiring
  is still scripted until C1. Next: B6, transactions and garage work.

## B4 — Look, Talk and Highgate — 2026-12-23

- X opens Umsehen (one minute), Y opens Reden (seven minutes).
  Paged questions use a local copy of the RNG for phrasing. A greeting
  establishes acquaintance; the detailed file is a separate permission.
  The converter checks 69 locations, 57 people, 251 speeches and 179 links.
- `validate.py -j 7` passed (`validation-h0np6hno`), including both rates
  in Genesis Plus GX and BlastEm, and 486 rows from the German Profi SDL
  handlers. The separate `grave.py` run at 50/60 Hz is now in validation.
  GX took 1,119 ticks with Lucas and Matt (SDL: 1,125 with Matt and Justin).
  Both GX runs earned the bones, inspected the pub and Luthmilla and
  followed Polen → Bierut. Cancelling preserved the bones. A greeting
  sufficed to collect £2,000 gross, £1,060 net at 53%. Cold restores
  matched before and after the sale; no second payment on return.
- ROM SHA-256 `ba914c77397908e5a1aa79a8de6c2bbcad7a1055e3453be258a97cec4d1c4249`;
  2,675,852 linked, 2,752,512 padded, 1,518,452 free before padding.
  A shared menu buffer fixed a stack overflow found in the pub. Work RAM:
  31,194 static, 19,222 minimum free heap, estimated peak stack 2,324/2,312
  bytes at 60/50 Hz. VRAM layout unchanged. No physical hardware test.
  Next: B5, room calls and requiring accepted offers in organization.

## B3 — London residents and waiting — 2026-12-23

- Converted TCMAIN residence, current locations and preferences. Each
  `AddVTime` equivalent makes two draws, including zero-minute advances.
  The second move sees the first move's scaled time as in Profi. Waiting
  compares consecutive hourly counts, starting with the second hour. A
  fresh C continues after an arrival; A, Start or B returns to the street.
- `desktop/residents.py` matched 29 Profi SDL cases, 43 hours, 110 draws,
  seven arrivals, the 16-hour limit and 28 Talk lists. The portable tests
  exercise all 214 tokens, 57 occupants, invalid lists and 512 subsequent
  advances. [V3 passwords](PASSWORDS.md) preserve placement order. Eight
  V1 and 14 V2 fixtures upgrade from deterministic checkpoint positions.
  The dense case takes 1,652 of 1,680 characters.
- At 50/60 Hz Genesis Plus GX checked Justin's noon arrival, 13:00
  departure, overnight move from the Walrus to the pub, interruption
  at 00:30 and both cold restores. Solo, Sabien, Crown and alternate
  routes passed. The kiosk ends at 15:01 (`c47d9c2f`, 112 characters),
  Tante Emma at 18:22 (`7549fe8c`); job nine takes 212 characters.
  BlastEm needs two-frame password presses and separate cold boots for
  long London routes. Keep audio serviced during long clock advances.
- ROM SHA-256 `d3f4514040e310a8d245c6dca6b82cf82c6bab84e43140102bc7e1274c3fc0fb`;
  2,596,380 bytes linked, 2,621,440 padded, 1,597,924 free before padding.
  Work RAM: 30,852 static, 19,564 minimum free heap, estimated stack
  2,264/2,260 bytes at 60/50 Hz. VRAM layout unchanged. Physical hardware
  remains untested. The opening still reconstructs its campaign effects;
  B8 will replace direct travel. Next: B4, Look, Talk and the bones sale.

## B2 — Saved gameplay randomness — 2026-12-23

- Missions, lookouts, fatigue, police, travel, observations and trade use
  the [saved xorshift32 sequence](PASSWORDS.md). A job takes a copy and
  commits it at settlement. Reopening its report, editing, previewing
  prices and letting the music play leave the next draw unchanged.
- `python3 -B genesis/tests/validate.py -j 7` passed (`validation-bwrjjwvt`).
  Host tests compared subsequent draws across restore. At 50/60 Hz GX
  checked nine kiosk outcomes and cold restores, warning at tick 2069,
  forced rest, both endings and alternate routes. The zoom route reached
  £110 at 15:01 (state `1e5f1329`) and finished Tante Emma at 18:15
  (`0ca4739e`). BlastEm needed the full undo pause to retain the last step;
  its passwords now match GX. Job nine took 124 characters.
- Justin waits five seconds at Old Curiosity on the solo route to avoid
  a later Starford radio alarm. Sabien's route keeps the earlier plan.
  Profi SDL matched all nine comparison scenes and the Crown route.
  Desktop libc draws differ; controlled lookout playback also passed.
- ROM SHA-256 `89a0f559be50fc8e4c3fe05bb666ccc4036da9bbd07717c8531d4f561804aebf`;
  2,590,328 bytes linked, 2,621,440 padded, 1,603,976 free before padding.
  Work RAM: 30,656 static, 19,760 minimum free heap, estimated stack
  2,232/2,228 bytes at 60/50 Hz. VRAM layout unchanged. Physical hardware
  remains untested. Next: B3, resident movement and interrupted waiting.

## B1 — Campaign history and passwords — 2026-12-23

- The London handoff carries visits, replies, actual hires, stock and the
  dealer's identity and rate. Goldberg's route leaves the first taxi ride
  available. Pooly's letter and the credits precede organization. Start
  stops at the sailor's question; tested both answers and backtracking.
- [V2 passwords](PASSWORDS.md) preserve full scene counts, replies, room,
  taxi destinations and a nonzero 32-bit gameplay state. Eight V1 fixtures
  upgrade with their original scripted history, unknown replies and initial
  random state. Host checks covered checksum, field and padding errors,
  unchanged state on rejection, and lengths from 31 characters (fresh) to
  1,547 (synthetic stress, limit 1,600). The pre-organization test took 32;
  its player checkpoint is C1. The main GX route took 63 after the kiosk,
  120 after job nine. The 470-character V1 inventory grew to 518 over four pages.
- `python3 -B genesis/tests/validate.py -j 7` passed (`validation-zkjd_6mw`).
  GX and BlastEm checked cold restores of the 890-byte campaign at 50/60 Hz.
  GX completed solo, Sabien and alternate routes; SDL comparisons passed.
  Renamed the opening buffer to disambiguate the audio symbol in RAM tests.
- ROM SHA-256 `cfe13178d04aee14bc66bf9ea8a212737e4c3cf16e81e97519e90167ff02ca9a`;
  2,589,640 bytes linked, 2,621,440 padded, 1,604,664 free before padding.
  Work RAM: 30,646 static, 19,770 minimum free heap, estimated stack
  2,208/2,204 bytes at 60/50 Hz. No extra VRAM. No physical hardware test.
  Next: B2, use the saved state for gameplay draws.

## A5 — Title and extras — 2026-12-23

- The title offers a new game and intro replay. Removed solo practice;
  the kiosk requires the campaign and a driver. The atlas and all three
  extras unlock for this session after `C → A ← A ↑` three times. C opens
  password entry immediately. Matching presses 7 and 13 keep it open;
  the final Up returns to the unlocked title. Cold boot locks it again.
- Host tests tried every alternative 12-bit input at each position. GX
  tested locked paths, wrong and partial sequences, normal password edits,
  unlock, backtracking and cold boot. GX and BlastEm played both Briggs
  branches and reached the kiosk via Victoria at 50/60 Hz. A partial title
  appeared for one 60 Hz frame after the intro; waiting for vertical
  interrupt before enabling the display fixed it.
- `python3 -B genesis/tests/validate.py -j 6` passed, including SDL and
  both regional subtitle checks. ROM SHA-256
  `64879c7834c54a8471599799e6b514a0d1eb9b46a0ba43ce76e7e6bb59b66dd5`,
  2,586,548 bytes linked, 2,621,440 padded, 1,607,756 free before padding.
  Work RAM: 29,664 static, 20,752 minimum free heap, estimated stack
  2,204/2,200 bytes at 60/50 Hz. No additional VRAM allocation.
  Hardware checks remain open. Next: B1, campaign history and passwords.

## A4 — Text, score and effects — 2026-12-23

- Removed the voice converter, speech data, scheduling and music ducking.
  The Z80 runs the 6 kHz effect ring after the intro bells. Volume stays
  with the TV or emulator. WAV files remain desktop comparison inputs.
- `./build-genesis.sh`: SHA-256
  `d38105c00f1768a77c45e1433a181533a4cfbd9fe0441726a33c99d3e73558ba`;
  2,590,356 bytes linked, 2,621,440 padded, 1,603,948 free before padding
  under 4 MiB. Static RAM 29,672 bytes, minimum free heap 20,744;
  estimated stack peaks 2,204/2,200 of 2,560 bytes at 60/50 Hz.
  Separate 64 KiB VRAM: opening pattern checks fit below $C000, no
  additional tiles. Peak queued DMA 4,088 units, 49 entries (frame-end
  samples exclude immediate transfers).
- `python3 -B genesis/tests/validate.py -j 5` passed, including both
  regions in GX and BlastEm, SDL comparisons, 31 scores, 11 effects,
  silent playback and campaign cues. Also matched all 148 source keys
  with the expanded subtitles check. GX stereo capture showed six
  distinct bell attacks then music in both regions. Console listening
  and release packages remain outstanding. Next: A5, title and extras.

## A3 — Reading the opening without audio — 2026-12-23

- Inventoried 148 WAVs. `subtitles.py` matched all 126 non-intro names
  to the linked German story text, checking line widths and normalized
  source wording. The host narrative and followup readers exercise both
  books. Individual scene reachability is separate from text coverage.
- The German ANIMs contain 25 caption intervals for the 22 SDL WAV cues,
  including two parts of `INTRO_22` and three of `INTRO_11`. Reviewed
  the source lettering. Ten brief captions now stay bright through their
  fades. Only rows 174–192 change (80 frames total); reel timing stays
  the same. The shortest bright hold doubled from 0.70 to 1.40 seconds.
- `subtitles.py --hz 50` and `--hz 60` in GX with audio discarded matched
  all 25 source masks, durations, order, A/B/Start skips and full exit.
  Five Victoria pages matched the complete `ST_30_OLD` text forward and
  backward, including 40 seconds idle, station choice and B to title.
  `desktop/intro.py` passed both rates. This checks source captions and
  script, not a verbatim transcription of the performances or TV overscan.
- Indexed A3 ROM `c1b45dbc1dca30a24d2a0c1839ed5631bb7ae05dc6c9896a583ccf0ccb511d79`;
  the GX opening checks also passed with the archived PCM changes applied
  (`a6ace112694f27325bad2031743b130ce3cb0400bc29d447f43fce5b3d44c72b`).
  Next: A4, remove voice playback and measure the remaining cartridge.

## A2 — Six-button requirement — 2026-12-23

- Header peripheral `6`. Before the intro and at every input read, a
  missing six-button pad pauses play. The German message uses the top
  six window rows and reserved font tiles. Reconnecting and releasing
  all buttons dismisses it without changing the underlying menu.
- GX and BlastEm, 50/60 Hz: `cartridge.py` and `blastem.py` compared
  both lines pixel by pixel and checked that a three-button pad could
  not advance. Six-button starts passed through the intro, Victoria,
  both Briggs answers, kiosk, title and password restore. GX also
  recovered from switching devices at boot and at the title with A held.
  `desktop/intro.py` passed the SDL scheduling comparison at both rates.
- Working tree ROM with the 23-clip audio baseline:
  `428e92efdefdc2b2c2b21adb90b4239210f5c5081e98cd7449176338aa5f1c62`.
  The pre-existing audio changes are preserved separately on
  `archive/genesis-23-clip-pcm` (`6e14c12`). The indexed feature branch
  still has the older voice driver; its A2 ROM is
  `e081d80376d83c5b52e68a4cda0bf3e3bf58ea93caf4e1346bcbfc4edeabda0b`.
  Physical controllers remain for F2. Next: A3, German subtitle coverage.

## A1 — Six-button emulator input — 2026-12-23

- Rebuilt the working tree's 23-clip baseline with `./build-genesis.sh`:
  `a900a88ba9c41131be2ee5863d36b3e210668477e4c1d8872dccca51b9dc51d6`.
  Genesis Plus GX uses device 513; BlastEm uses `gamepad6.1`. Both
  harnesses keep separate three-button boots (257 and `gamepad3.1`).
- `cartridge.py` and `blastem.py` at 50/60 Hz read SGDK `joyType` and
  `joyState` in work RAM. Direction, A/B/C, Start and X/Y/Z taps, holds,
  chords, partial and full releases passed. X/Y/Z were absent on the
  three-button device. Both Briggs answers, backtracking, return to title,
  kiosk and password restore passed. `profile_rom.py` passed through
  Starford with matching regional passwords.
- [Launcher keys](../tools/genesis/macos/README.md): the extracted input
  routines passed against Linux GX in both regions. Native Cocoa events,
  signed `--check` and physical keyboard checks remain for F2.
  Next: A2, reject the three-button device on port 1.

## Six-button revision handoff — 2026-12-23

- **Next: [A1 — six-button input](TASKS.md#a-controls-and-cartridge-budget)**
  for [decision 25](PORT-DECISIONS.md#controls-and-planning). Start with
  `genesis/tests/cartridge.py`, `longplay.py` and `profile_rom.py` in the
  same directory. Check `genesis/tests/blastem.py` separately: that core
  ignores `retro_set_controller_port_device`. The Mac launcher selects
  the three-button device in `tools/genesis/macos/player.m`.
- Exercise X/Y/Z in both regions before requiring the controller in A2.
  Keep the three-button setup for the rejection test. If Apple Silicon is
  unavailable, record the untested native mapping for F2.
- Planning and source inspection only. The comparison used a local build
  (`a900a88b`, 23 clips). The branch at `fd95d0f` used 145 clips. Check
  the actual build before budgeting speech removal in A3/A4.
  The earlier “next” notes are historical. The
  spotlight comparison below belongs to task D-4.

## Desktop differences review — 2026-12-23

- [Current comparison](DIFFERENCES.md) for `a900a88b`. GX `cartridge.py`
  passed at 50/60 Hz. Fresh `desktop/capture.py --hz 60` runs with and
  without `--crown` passed. `desktop/compare.py --gx` on those captures
  matched all nine main scenes (glibc seed 1) and the Crown route (seed 3).
  SDL still logged the extra Tower warning at 1718. `music.py` and
  `voice_codec.py` passed (31 scores, 23 clips).
- Additional local probe: after `longplay.JOBS[1].matt` at the Seniorenheim,
  append `CDL2A` (540 ticks of waiting) before Start. GX 60 Hz settled
  at 924, escape `0x80`. Replayed the exported tracks with `compare.run`
  and seed 1: Profi SDL forced flight at 600 (`PLAYER_ACTION_1`, `0x20`),
  with the same £311. Local output: `build/genesis/desktop/seniorenheim-delay/`.
  This variation is separate from the passing 384-tick regression.
- The spotlight gap is from source and data inspection. Next comparison:
  trace `Search.SpotTouchCount` on a dark SDL floor through the inquiry
  and compare the same route's evidence on cartridge. No DOS or console run.

## Intro and Victoria Station PCM — 2026-12-23

- `a900a88b` keeps `INTRO_02`–`INTRO_23` and `ST_30_OLD` (98.386 seconds).
  The remaining dialogue and endings retain text, controls and music. The
  cartridge has 1,446,279 unsigned 8-bit voice samples at 14,700 Hz. Each
  clip starts on a 256-byte boundary and ends in DAC silence. The Z80
  reads 32 KiB ROM windows directly during speech, with separate PAL and
  NTSC delays. Keep SGDK's DMA and controller bus protection enabled.
  The existing 6 kHz effect ring is used outside the spoken scenes.
- `voice_codec.py` checked the linked data, keys, levels, alignment and
  padding against all 23 WAVs. Mean waveform correlation with the linear
  reference was 0.981. In GX at both rates `voice.py` checked the intro,
  skips, Victoria page turns, backtracking and text-only hotel, pub and
  epilogue. `cues.py` observed only `ST_30_OLD` after skipping the intro.
- `voice_output.py` compared the mixed GX arrival at 1, 16 and 31 seconds
  with the source in 20 ms windows. The 3.5–6.3 kHz envelope correlations
  were 0.981/0.930/0.947 PAL and 0.989/0.974/0.908 NTSC, up from 0.020–0.119
  on `d2ae6419`. Drift across the three passages was +20/+40 ms respectively.
  A local diagnostic replacing the arrival with a 1 kHz tone in separate
  ROM copies gave strongest peaks of 1002.5/1002.1 Hz in GX, previously
  1051.3/1069.0 Hz. Some sidebands remain from bus pauses. These measurements
  do not establish listening quality on a console.
- Next: listen on hardware during intro animation and page transfers.
  The 145-clip results below describe the superseded build.
- Additional local checks: the BlastEm arrival mix at 50/60 Hz had
  3.5–6.3 kHz correlations of 0.911–0.954 after resampling to 22,050 Hz.
  GX survived 130 consecutive starts and cancellations in each region,
  including the wrap of the one-byte command counter.

## Speech in Genesis Plus GX — 2026-12-23

- `voice.py` on `d2ae6419` at 50/60 Hz checked all 22 intro keys, title
  cleanup, backtracking and skips. The solo preview played `ST_28_OLD_0`
  through the automatic page turn and finished `ST_29_OLD_0` on the last
  picture. `cues.py` observed 70 distinct keys at 50 Hz and 74 at 60 Hz
  across the solo preview and Sabien route, including the Jaguar explosion
  during `ST_17_OLD_1`. The 50 Hz route skips the call after the kiosk.
  These are samples of the branches, not a playthrough of every recording.
- `voice_output.py` compared the mixed GX output to `ST_30_OLD.WAV` using
  20 ms RMS windows in six-second passages at 1, 16 and 31 seconds. The
  correlations were 0.913/0.917/0.850 PAL and 0.910/0.902/0.811 NTSC.
  Over 30 seconds the offset changed by +60 ms PAL and −180 ms NTSC.
  Next: run both emulators, desktop comparisons and the archive rebuild.

## After accepting Briggs's job — 2026-12-23

- The campaign now shows and plays `AFTER_MEETING_BRIGGS` before committing
  the job. At both refresh rates GX `d2ae6419` returned to Briggs on B,
  replayed Matt on A and continued to organization. The direct pub shortcut
  bypasses this extra page. Next: verify all routes with the extra press.

## Speech decoder regression — 2026-12-23

- `python3 -B genesis/tests/voice_codec.py` compared all 9,250,543 decoded
  samples with scalar interpolation across capacities 0–176, including
  partial groups, restart, replacement, cancellation and natural completion.
  The mean waveform correlation with the smoothed WAV reference was 0.941.
  This measures signal similarity, not intelligibility. A 16 ms release
  brings clipped endings such as `BYE` back towards DAC centre.
- The private and SGDK input headers matched byte for byte. The converter
  allows 1,546,828 bytes for the final tables and packed data. Next: check
  the screen and audio together on both regional builds.

## Spoken dialogue and epilogues — 2026-12-23

- The opening uses generated page ranges. The walking trip maps 13 keys
  including Gludo's `Bye`. Later speech starts when the text panel is shown;
  replaying story events to reconstruct a save stays silent. The host
  `dialogue_voice.c` regression covers trip variants and cancellation.
- In GX `0e6eaed7` at 50/60 Hz the Victoria recording continued across page
  changes, B returned to title, and only Matt's two pub replies played.
  The Sabien run reached the recorded `ST_27` and shared `ST_29` epilogue.
  Early A on a timed ending stops that recording. The SDL panel diagnostic
  passed without speech. Next: restore `AFTER_MEETING_BRIGGS`, currently
  only processed when reconstructing the campaign.

## Intro playback — 2026-12-23

- `desktop/intro.py` ran the original SDL animation decoder with sound
  requests logged and compared them to cartridge code with stubbed output.
  At both refresh rates it matched 22 WAVs and six bells, skipped after
  each of the 28 triggers and checked normal completion. GX `0e6eaed7`
  also played all 22 cues in order and returned to title when interrupted.
  Next: repeat in the integrated validation with calibrated DAC timing.

## Concurrent speech, effects and score — 2026-12-23

- `music.py` passed the 31 HSC comparisons, including a fade during
  speech and restoration of the current tracker level. `pcm_driver.c`
  checked the queue with a synthetic voice and the actual blast sample at
  both rates. The 68000 decodes outside BUSREQ and lowers FM by 12 dB.
  Stopping speech lets up to 224 queued samples (about 37 ms) drain.
- In GX the original 573-cycle player fell 820 ms behind the WAV in 30 s
  at 50 Hz. A timing-only copy of `0e6eaed7` with the Z80 loop shortened by
  13 cycles reduced drift to +60 ms PAL / −180 ms NTSC. The mixed audio
  comparison rejected the previous unvoiced cartridge. Next: repeat with
  the rebuilt ROM and all cue triggers.

## German recording conversion — 2026-12-23

- The first integrated SGDK build `0e6eaed7` fits 145 clips in the unbanked
  image. `convert_voice.py` reports 1,541.757 seconds after trimming quiet
  edges on dialogue, with 1,546,524 bytes budgeted including the index.
  `MATT_STAYS_HOLY`, `POLI_MATT_3` and `POLI_MATT_4` have no desktop
  story calls. Intro WAVs retain their original durations.
- The converter low-pass filters to 1,750 Hz and encodes four 2-bit adaptive
  DPCM samples per byte. The 68000 interpolates 4 kHz to 6 kHz in groups of
  six DAC samples. The result has much less bandwidth than the CD. GX reached
  the end of the Victoria narration at both refresh rates. Next: calibrate
  the Z80 clock against the mixed output and check all decoder boundaries.

## Speech budget — 2026-12-23

- Python `wave` found 148 mono, 16-bit, 22,050 Hz recordings in `gamedata/AUDIO/`
  totalling 1,641.85 seconds. The previous build leaves 1,580,008 bytes.
  Even 4-bit audio at 6 kHz would need over 4.9 MB for speech alone.
- The desktop intro uses 22 WAV files. Its other two sequence markers
  leave `INTRO_11` running. The dialogue files primarily cover Matt and
  the narrator; there are no `BRIGGS_BRIGGS_*` WAVs. Next: measure a
  2-bit adaptive encoding and verify the actual DAC stream.

## Final integration checks — 2026-12-22

- The SDL panel diagnostic still expected doubled survey tiles. Switched
  it to the full-resolution dictionary and updated the animation metadata.
  The diagnostic intentionally shows stills. `sh genesis/sdl/run.sh --check`
  passed in isolation on the two police routes, kiosk and Starford.
- GX and BlastEm on `a4c7f5fe` dropped a two-frame B tap immediately after
  the truck detail panel appeared. The panel now records new presses during
  the remaining vehicle uploads. `information_ui.py` tests the tap against
  the first changed screen and checks exact restoration of the stock list.
  A second Start tap at the end of the upload also needs the latest pad
  sample. Both cases passed on `c0424afc` at 50/60 Hz in both cores. GX
  also passed all five commands at offsets 0–9 frames. A separate GX run
  with all 27 stock bits enabled in RAM checked both pages of every car
  against its `PICT.LST` crop and restored the lot and selection at both
  rates. This synthetic stock test bypasses story unlocks.
- The launcher script passed `sh -n`. Its `--check` mode requires Apple
  Silicon macOS and refused to run on Linux arm64. Next: use the
  [hardware checklist](HARDWARE.md) and complete the native Mac check.

## Vehicle conversion comparison — 2026-12-22

- [The SDL probe](tests/desktop/README.md#marcs-parking-lot) matched
  1,244,160 pixels for all 27 vehicles after Genesis color conversion,
  including 4,682 opaque black pixels. Included in `validate.py`.

## Marc's parking lot — 2026-12-22

- Start on the purchase list displays the car over the parking lot in
  its original position and paint color. All 27 vehicles use 13 shared
  models. The Fiat 634 N needs 365 unique tiles at native size. The
  renderer borrows the inactive text bank, plain font and space beside
  the footer. While a car is visible the detail text redraws in place in
  strips. Audio ticks between uploads.
- On `a4c7f5fe` GX and BlastEm at 50/60 Hz checked the Jeep and Fiat
  truck against the source masks, including restoration of the whole
  parking lot. GX also passed the kiosk purchase preview at 60 Hz. Next:
  repeat the integrated checks and watch for tearing on a real display.

## Automated equipment comparison — 2026-12-22

- `desktop/tools.py` now also checks all 28 original Profi `InitToolPresent`
  sheets. It matched 7 equipment requirements, 14 skills and 56 target
  times in order. Resale quotes depend on a separate random draw and are
  checked in the host market tests instead.

## Item and contact pictures — 2026-12-22

- Information displays the original portraits and 27 tool pictures over
  the street, including opaque black outlines. The punch card has no art.
  The inset uses 72 plain-font tiles and PAL1 while the styled menu is
  visible. It restores them on exit. The SDL panel diagnostic omits it.
- On `c3c20909` GX and BlastEm matched the original crop patterns for Matt,
  Briggs, Justin and the crowbar at 50 Hz and the lock pick at 60 Hz. The
  isolated renderer also cycled all 92 pictures at both rates with synthetic
  animation. Next: verify the larger vehicle pictures separately.

## Inspect before buying — 2026-12-22

- On purchase lists press Start for information. Finish Mary's explanation
  for the item's requirements and times, or cancel with B. Marc shows the
  car specifications and condition. B returns to the same selection; A on
  the list buys. Reading costs no extra time. Both shops support this before
  the kiosk and in the continuing campaign.
- Isolated `c5fc04d5` passed host and SDL checks, GX 50/60 Hz and BlastEm
  50 Hz. The controller checks cover the crowbar, lock picking skill 100,
  20 seconds for a gate, the £2 hammer and the £1,010 Jeep's condition.
  Next: verify original artwork over these menus.

## London exteriors — 2026-12-22

- All 38 animated London locations use the 207 original poses. This restores
  22 previously still locations and two missing pub poses. The opening in
  `main.c` is separate. Street art now occupies 812,816 bytes; 12 scenes
  merge 400 similar static tiles to stay within 720 resident patterns.
  The largest animation map update is 156 bytes.
- The [SDL comparison](tests/desktop/README.md#london-animation) matched
  inset pixels after palette fitting, using the same cosmetic draws at
  nominal desktop tick rates. GX 50/60 Hz and BlastEm 60 Hz on `95fa44ab`
  showed all ten Baker Street poses with no changes outside the original
  rectangle. Next: check the integrated cartridge and display on hardware.

## Original tool dialogue comparison — 2026-12-22

- [The Profi SDL probe](tests/desktop/README.md#marys-tool-explanations)
  matched Mary Bolton, portrait 136 and all 26 explanations using the
  original bubbles with dummy video and audio. It supplies the stock;
  purchases and unlocks are outside the comparison. The release check now
  runs this probe alongside the desktop kiosk plans.

## Kiosk purchase list — 2026-12-22

- Start opens the same explanations during kiosk organization. GX 60 Hz
  on `8da205cd` checked the crowbar text and return to the purchase list
  before Justin's axe and hammer route. BlastEm 60 Hz repeated the London
  shop route. Host organization, narrative and SDL panel checks passed.

## Tool requirements and base times — 2026-12-22

- **Information → Eigene Werkzeuge** shows 7 equipment requirements,
  14 skill thresholds and 56 target times across 28 tools. Use A or Start
  for more, Left/Right to wrap pages and B to return. Times precede crew
  adjustments. The skill numbers are on the original 0–255 scale.
- An isolated comparison with Profi SDL `InitToolPresent` matched the
  requirements, targets, times and order (`build/genesis/info-tools-d0Cwz6/`).
  GX 50 Hz and BlastEm 60 Hz on `abf71cee` checked the crowbar's door
  (00:15), till (00:10) and last page. Next: show these before buying.

## Waiting in London — 2026-12-22

- Tap C for an hour or keep holding it for up to 16. Release C or press
  A, B or Start to stop. After 16 hours Matt comments on the wait, as in
  `tcWait`. The cartridge doesn't simulate the desktop's passing residents
  or announce their arrivals. Each repeat allows one second of input plus
  the panel redraw. Host pad tests covered both refresh rates and the
  overnight reopening of Mary's shop.
- On `c823fda3` GX 60 Hz and BlastEm 50 Hz checked both lines of Matt's
  warning, day rollover and the 06:52 restore `CJAE8BJN6EBH2ASFEZAAMN`
  with £129. Next: repeat on both regions of the integrated build.

## Mary's tool shop — 2026-12-22

- Press **Start** on the purchase list for Mary's explanation, **A** to
  advance and **B** to go back. A on the list still buys. The converter
  follows `tcDescTool` and links 26 original `TOOLSD` descriptions by name.
  Hand and foot have no shop text; Zange has no corresponding tool.
- The host agency test passed under ASan/UBSan. On `3e7132cd` GX 60 Hz
  and BlastEm 50 Hz checked both pages of Dietrich, the hammer description,
  backtracking, unchanged campaign state and the £2 purchase. Next: verify
  the equipment requirements before purchase.

## Escape car capacity — 2026-12-22

- In `player.c` the desktop game combines loot by ID before `tcMakeLootList`
  sums the volumes. All 49 Profi records together occupy 536,614 units. Even
  the smallest car holds 900,000, so no combination can trigger the desktop
  discard prompt. The host mission test now checks these limits and passed
  with ASan/UBSan. Its 999-unit car is a synthetic overflow case.

## Kiosk controller comparison — 2026-12-22

- On `7c1ae904`, `kiosk_ui.py` at 50/60 Hz in GX matched the end ticks
  and loot of [all seven Profi SDL plans](tests/desktop/README.md#kiosk-editor-and-playback).
  The tests also checked both actors' recorded work, police, dealer, hotel
  and cold password restore. Empty escape with no purchases kept £18.
  Justin taking the safe alone and Matt taking the till alone each produced
  £190 of loot, with different cash offers and retained inventory.
- BlastEm 50/60 Hz matched GX's £380 route and password. Shorter gaps
  between presses kept each test under 3,500 frames, avoiding this arm64
  core's callback burst in longer sessions. GX recorded 1,862 bytes of
  visible stack writes through the safe route. Next: repeat on hardware.

## SDL panel diagnostic — 2026-12-22

- The panel-only preview explains its fixed crowbar route when leaving
  organization with other equipment. `sh genesis/sdl/run.sh --check` passed
  both post-job paths at £129 and Starford 3/3. Use GX for the full editor.

## Confirming an unequipped plan — 2026-12-22

- The original organization check permits the Fiat and driver without a
  purchase. Down, A twice, Down twice, A twice, Start twice hires Justin
  and confirms this warning with £18 left. Any other input dismisses the
  warning. The quick editor still requires a crowbar. Optimized and sanitized
  organization tests passed. Next: restore the empty escape in London.

## Picking and dropping individual loot types — 2026-12-22

- C+A when taking loot and Left/Right in **Beute ablegen** select the
  item type. The original safe and register route reached £380 at tick 271
  on `1b9a273b` in GX at 50/60 Hz. The controller regression restored
  `CJAE8BG56F3WATSL49ACAWU6AUS3ALV`, including the unsold cigars.
- Bags now use a point inside the original facing rectangle. After dropping
  cash at (100,100), walk Left ×5, Down ×5, Up once and press A to recover
  it. This changes the solo test's finish to tick 256. In the host two-person
  test Matt dropped £280 at 232 and Justin took it at 244. Both escaped at
  298 with the cash and cigars. Next: verify the handoff in GX.

## Kiosk inventory and payout — 2026-12-22

- The inquiry accepts safe and register loot by item ID, including empty
  escapes. The first dealer sells cash; cigars remain in inventory for
  London's dealers. Host tests exercised all eight combinations, a bag left
  behind and Justin's handoff, with ASan/UBSan. Chapter tests passed.
  Next: verify the item choices and restored inventory on the cartridge.

## Starford restart input — 2026-12-22

- The PAL profiling script sometimes sent its two-frame Start tap during
  the first knockout redraw. Releasing C for twelve frames first let both
  regions restart from zero, verify all three guards and exit with B on
  `f6f711fc`. Next: repeat on the final cartridge.

## Original kiosk targets — 2026-12-22

- Seven [Profi SDL cases](tests/desktop/README.md#kiosk-editor-and-playback)
  exercised the original planner, saved tracks and player. The safe is
  reachable facing up at (90,86). It holds £90 cash and £100 in cigars.
  Adding the register yielded £380 at tick 271. Justin recovered Matt's
  £280 bag in the handoff run ending at tick 298. Even an unarmed one-second
  wait at the car advanced to the inquiry. Next: compare cartridge outcomes.

## Dropped bags on the crew map — 2026-12-22

- The renderer reuses the loot marker and refreshes it when a drop or
  pickup finishes, including while standing still. Host tests covered eight
  bags, scrolling and changing floors. Ordinary walking still uploads only
  the moving sprites. Next: check the handoff against the Profi editor.

## Alternative kiosk equipment — 2026-12-22

- At **Kiosk / Organisation** press A, Up twice, A, Up, A, B, A four times,
  Start. GX 50/60 Hz on `f6f711fc` entered the full editor with £11, Justin
  and the Fiat. Justin did the whole job with the axe and hammer in 258
  ticks. £128 and both tools survived cold restore `CJAE8BG6GEAH2ASJJNZAATU`.
  The host test also recovered an incomplete purchase with C. Next: check
  both routes on hardware.

## Kiosk controller integration — 2026-12-22

- GX 50/60 Hz on `f6f711fc`: A acts in the zoom view, C imports even
  while facing a usable target. B on an empty full track restored the exact
  zoom display and plan bytes. The solo replay reached the car at tick 254.
  Justin's 214-tick wait on the imported route led to the same police
  report, 62% share, £129 balance and cold password `CJAE8BG56EBH2ASFEZAAKT`.
- The crew editor shares the campaign's `Job` allocation. Next: verify safe
  loot, correct bag reach and repeat profiling (PAL Starford restart failed).

## Kiosk police evidence — 2026-12-22

- The full planner passes both burglars' walking, waiting, work and escape
  positions through the inquiry. The quick plan keeps its original defaults.
  Host tests passed under ASan/UBSan, including a failed chase, emergency
  flight, an idle Matt and a solo plan beyond 65,535 ticks. Next: carry the
  safe's cash and cigars through the same settlement and into London.

## Kiosk replay sounds — 2026-12-22

- Host playback (`tests/replay_effects.c`, ASan/UBSan) requested the tool
  samples at ticks 19 and 167 on Justin's track. The door sounded at 111,
  120 and 129, register at 211 and cash at 220. A second, skipped pickup
  was silent. Next: verify the integrated replay and listen on hardware.

## Kiosk crew commands — 2026-12-22

- Host pad tests (`tests/kiosk_crew.c`, ASan/UBSan, both refresh rates)
  reproduced the £190 escape at tick 215 with Matt alone and with Justin.
  Leaving Justin's track empty keeps him at the car. An explicit wait of
  214 ticks reproduces the desktop wait evidence.
- Justin also used the axe and hammer, closed and reopened both targets,
  dropped and recovered the money and returned to the car. Matt waited
  three minutes; the crew finished at tick 541. The menu refused signals
  without a radio. Next: test on the cartridge through the police inquiry.

## Importing the kiosk plan — 2026-12-22

- `tests/kiosk_plan.c` passed on Linux arm64 with the generated cartridge
  tables. Each prefix of the 133-step route, including an empty plan, ran
  through the shared job simulation solo and with Justin. Checked positions,
  door and register, cash and undo. Both full routes reached the Fiat on tick
  215. The worst-case alternating 1,024-step walk used 4,096 editor bytes.
- The shortcut loans the crowbar. Adventure passes the purchased tool set
  and hired driver's ID. Next: connect the editor and settle actual tracks.

## Restoring a full watch — 2026-12-22

- On `b19eeb2d` at 50/60 Hz, GX restored `CJAE8BJ7YEBH2ASFEZACD999SA2`
  from the hotel watch. At Tante Emma the floor showed 83 objects and 19
  targets. Left+A then A restored the door image. Target 13 was the £128
  register. Matt left at 16:59 with knowledge and strike still at 255.
  Next: repeat after power cycling a console, [steps 9–10](HARDWARE.md).

## Bundled launcher boot check — 2026-12-22

- `./Play\ Genesis.command --check` now also runs the signed app executable
  before the callback tests. It loads the ROM through `NSBundle` and checks
  for a 320×224 frame after 120 GX calls. The normal window uses the older
  activation API before macOS 14 or when built with an older SDK.
- Linux shell syntax and a simulated packaging run passed, including failure
  propagation from the new check and rejection of a corrupt core. The test
  substituted the Mac tools and executables. Next: compile and run on Apple
  Silicon, then check window focus, sound, mute and quit manually.

## Campaign information — 2026-12-22

- **Information** at the hotel or Left/Right on a single street menu costs
  one minute. Taxi pages keep Left/Right. The Tower and Starford menus
  charge no time. Up/Down selects, A or Start opens or advances details,
  Left/Right turns pages, B goes back. All six desktop categories are
  available. Numbers replace bars. Without a file, contacts have a generic
  message. Some attributes and tool requirements are omitted; building
  values are fixed and tool offers use the campaign clock.
- Host tests covered the longest lists, maximum amounts and access rules.
  GX 60 Hz and BlastEm 50 Hz on `b19eeb2d` matched Matt's £129, Briggs's
  withheld details, Justin's driving skill 110, and 128 knowledge, 5 strike
  and 700 police seconds after a street survey. The clock read 16:32.
  Next: run both regions with the final jobs and memory profiling.

## Looking inside buildings — 2026-12-22

- Enter an open target on foot, then select **Umsehen (19 Min.)**. LOOK
  reveals `floor(objects × knowledge / 255)` entries in the original relation
  order. A selects the next accessible object, Left+A the previous, B leaves.
  LOOK costs 19 minutes and grants no knowledge. The quick survey and atlas
  retain their full views. The cartridge consistently excludes the first
  unknown item, even where SDL's cursor could go one past the limit.
- Host tests passed at all 256 knowledge levels on 38 floors (7,768 entries,
  1,467 accessible). At Tante Emma, 128 reveals 41 entries and one selectable
  door. GX 50/60 Hz and BlastEm 60 Hz checked both visits at 0 and 128,
  including the clock and return to title, on `25bc0cc1`. SGDK linked
  2,180,136 bytes without the dealer warnings. Next: repeat on the final ROM.

## Dealer category bounds — 2026-12-22

- SGDK warned about possible writes beyond both ten-category arrays in
  `marketVisitQuote`. All 49 original records have valid categories. Reject
  invalid data during conversion and check bounds before quoting or selling.
  Host tests passed for the full inventory, including the last category,
  and rejected mismatched quotes. Next: check the integrated SGDK build.

## Desktop observation comparison — 2026-12-22

- [Profi SDL playback](tests/desktop/README.md#building-observation) with
  dummy video/audio matched 112 cases, 5,688 events and 116,231 controlled
  strike draws. The 70 full days, 41 stops and Buckingham Palace refusal
  cover the original `Bubble` timeout and duplicate timestamps. The fixture
  bypasses story locks. The controller checks use the cartridge RNG instead.
  Next: repeat in the integrated validation run.

## Observation controls — 2026-12-22

- Choose **Beobachten** outside a London target, press **C** on the hotel
  target list or choose **Tower beobachten** at Southampton. A or Start
  advances one report, B ends the watch and C runs the rest of the day.
  Reports wait for input. During the initial search B stays pressed logically
  until the first scheduled event. The one-hour **Besichtigen** shortcut
  still grants 128 knowledge and 5 strike. The Palace guard grants neither.
- GX and BlastEm, both regions, `4d47b1a3`: checked the patrol at 15:14
  and Bobby at 15:50 against the menu font. Stopping at 15:51 after the
  taxi ride gave knowledge 10, strike 5 (`CJAE8BG7ZEBH2ASFEZACDBJCSGL`).
  A full watch from the hotel ended at 15:50 the next day with 255 for
  both (`CJAE8BJ7YEBH2ASFEZACD999SA2`). Both passwords restored. GX also
  restored the Tower watch after the return trip, day 713523 at 12:18.
  Next: use the acquired knowledge inside the building.

## Observation timing — 2026-12-22

- Host tests passed for the initial wait, patrols, knowledge, strike, midnight,
  cancellation and full-day limit. A separate host sweep ran all 37,440
  starting minutes across the 26 schedules. The local strike sequence is
  deterministic; the desktop comparison can supply its own draws.
- `Investigate` tests the initial patrol after advancing one minute but
  prints the previous time. The 24-hour limit starts at the first scheduled
  event. Later patrols during that initial search can replace a stop request.
  Next: keep B latched through the search in the controller interface.

## Observation schedules — 2026-12-22

- Converted 457 `INVESTID.TXT` lines across 26 Profi targets, including the
  Tower. The Palace has a warning instead of a schedule. Host checks cover
  guarding rates, glyphs, the 13 duplicate-time pairs and eight timestamps
  that cannot match the game clock. They still count toward knowledge gain.
  Next: replay the patrol and event sequence against desktop `Investigate`.

## London on both emulator cores — 2026-12-22

- Moved the two street trips to `longplay.streets`, shared by `profile_rom.py`
  and `blastem.py`. GX and BlastEm at 50/60 Hz on `a4c5edf9` matched Mary's
  shop times, the closed door at Tante Emma and the 18:42 password after
  restoring it. The separate BlastEm street process took 3,481 frames.
- `alternate.py` also checked the Holland Street menu after Maloya's refusal
  and after cancelling the taxi. In both GX regions the clock reached 10:32.
  The separate hotel route paid out to £407 in hand, £641 total stolen and
  £395 Matt's share. See [cartridge validation](#cartridge-validation--2026-12-23)
  for package verification and outstanding checks.

## Live crew radio — 2026-12-22

- With a radio, press **Up** during crew playback. Left/Right selects the
  team or a recipient, Up/Down selects the message and A sends. B, C or
  Start cancels. All five messages affect the call count and morale. Personal
  messages can change sympathy. Calls leave evidence but do not transmit
  planned signals. Returning to the editor discards their effects.
- Host comparisons against the original C calculations matched 4,182,160
  cases (`build/genesis/encourage/`). `lookout.py` on GX `a4c5edf9` at
  50/60 Hz confirmed the paused clock, cancellation, both German menus and
  two calls without a radio alarm. Mood fell from 158 to 140. Briggs's
  sympathy dropped from 120 to 96 at settlement, surviving the Starford
  password. The separate lookout route still fled at tick 2175. Next:
  recheck the full missions with no manual calls.

## Exploring London — 2026-12-22

- At **London besuchen**, Start walks from the hotel room. Up/Down selects,
  Left/Right changes pages, A or Start confirms, C waits one hour where
  allowed and B returns to the hotel. Choose **Handel** at the five shops
  and dealers, or **Besichtigen** at an unlocked target. Taxi destinations
  follow reverse story-unlock order. The short A visits are still available.
- The new `profile_rom.py` street route passed in GX on `a4c5edf9` at both
  rates. From Justin's £129 checkpoint Matt reached Mary at 15:38 and left
  for Watling Street at 15:54. A separate trip to Tante Emma surveyed the
  building, entered before 18:00 and failed to enter at 18:42. Restored
  `CJAE8BHDCEBH2ASFEZACDSACS68` at that time with knowledge 128 and strike 5.
  Reviewed `build/genesis/walk-radio.png`. Host `walk.c` passed ASan/UBSan.
- Some interiors reuse exterior art. Surveys still take one hour. The walk
  covers travel, trade, observation and story encounters; planning and team
  selection remain at the hotel. Next: profile the integrated campaign.

## Gludo and frightened dealers — 2026-12-22

- After the fifth burglary, even hotel trade shortcuts play
  `DEALER_IS_AFRAID` until the police visit. `alternate.py` passed in GX at
  50/60 Hz on the integrated `a4c5edf9` build. Maloya refused the Baker Street
  inventory without taking loot. After visiting Gludo, three sales finished
  at 10:20 and survived a password round trip. Observed £407 in hand at
  60 Hz. Next: check exact totals at both rates in the full validation run.

## Dealer offers by category — 2026-12-22

- Continuing campaign visits roll a price for each nonempty category in
  `tcDealerOffer` order, including refusals. Sympathy applies when the first
  offer in a category appears. Prices stay fixed while browsing. The seed
  uses the dealer and arrival clock, independently of desktop `rand()`.
  Items in a category use ID order. Tutorial quotes and V1 are unchanged.
- Scripted draws in the original Profi SDL `tcDealerOffer` reproduced the
  host quotes and settlements (`build/genesis/dealer/play.c`). For £128
  from Tante Emma, Maloya offered £104 then £124 eleven minutes later.
  Host market, agency, chapter and campaign tests passed. Next: test sales
  through the pad, including the frightened dealer story interrupts.

## Combined local release check — 2026-12-22

- `validate.py --local-release` adds runtime verification, repeat packaging,
  a rebuild from the developer ZIP and seven recorded digests. Both modes
  run the desktop London comparison. See [usage](DISTRIBUTION.md#prepare-and-verify-offline).
- Isolated tests with the emulator steps stubbed reproduced the `2fe5a735`
  build and rejected a stale ROM, altered archives and source mismatches.
  Next: run the complete command with both cores on the integrated cartridge.

## London story arrivals — 2026-12-22

- Street arrivals run one interrupt and return its destination before the
  next menu, following `PlayStory`. The ring route can still meet Dan,
  Gludo and Danner. Lisson Grove and Sabien's flat are separate stops.
  The existing hotel shortcuts keep their chained follow-ups.
- Host campaign and chapter checks passed, including ASan/UBSan on the
  chapters. Cancelled Dan's greeting, took the free ticket once, restored
  by password, declined the loan, kept the badge and received Danner's £20.
  After job five all three frightened dealers sent Matt back to the street
  until the police visit. Next: repeat in GX once the street menu is wired.

## London exit comparison — 2026-12-22

- `python3 -B genesis/tests/desktop/london.py` on Linux arm64 with SDL dummy
  drivers matched 78 scene records, 123 ordered exits and 508 GO selections
  (144 denied) with the generated cartridge tables. The executable runs the
  original `Go` and `StdHandle` with scripted input. Next: test the street
  menu and taxi list in GX.

## London business locations — 2026-12-22

- The hotel trade shortcuts now use the same location dispatch available to
  the street menu. Mary trades at the tool shop, Marc at the parking lot and
  each dealer at their own address. Business time is separate from the
  departure charge, as in `src/scenes/done.c` and `src/gameplay/gp.c`.
- Host `agency.c` passed with ASan/UBSan, including the five locations, a
  crowbar purchase, empty dealer visits, and blocked trade during flight.
  Next: walk to the shops with the three-button pad and compare elapsed time.

## Runtime comparison — 2026-12-22

- `python3 -B genesis/tests/runtime.py` on `a7879fa5` matched 22 sections
  (35,526 bytes) against the cached arm64 SGDK image. Repeated with
  previously extracted objects. Verified the Sozobon arithmetic, both
  compression flags and absence of qsort and MiniMusic. The tool pins
  the reviewed object set; [rights review](DISTRIBUTION.md#runtime-and-source-review)
  remains with the release owner.

## Forced rest in Genesis Plus GX — 2026-12-22

- On `a7879fa5`, `python3 -B genesis/tests/fatigue.py --hz 50` and `--hz 60`
  passed. Unlike the pad-only campaign tests this deliberately sets Matt's
  exhaustion to 241 in emulated work RAM during a short Tower walk. At 32×,
  checked one forced rest, resumed steps, both German message lines and
  Matt's name on screen, then dismissal and full recovery while waiting.
  The ROM is unchanged. The validation command includes both cases.

## Software validation command — 2026-12-22

- `python3 -B genesis/tests/validate.py -j 6` passed on the isolated
  `c5dd5d74` build on Linux arm64 with glibc. It builds once, checks both
  emulators, compares PAL and NTSC captures against both route fixtures,
  runs the desktop player and verifies the Tower lookout draws. The ROM,
  SGDK symbols and both emulator core hashes remained unchanged during play.
- [Prerequisites and console run sheet](HARDWARE.md). Verify the local
  drafts separately before moving to consoles.

## Crew exhaustion — 2026-12-22

- Successful steps on the displayed floor and tool use can increase
  exhaustion. Above 240 the next step waits for recovery, checks the
  surroundings and adds three seconds of plan deviation. The editor
  keeps the original timings. Physical condition is fixed at job start,
  and fatigue uses a separate random stream from SDL and the lookouts.
- A host comparison against the original C functions matched 282,112
  effort/recovery cases across 58 characters. Crew, job and planner tests
  passed under ASan/UBSan. At both rates, Frank's forced rest at tick 1911
  and step at 1912 share one accelerated update. The host HUD test checked
  his name and the `PLAYER_UTW_EXHAUST` text while following Matt, then
  dismissal after two seconds of pad updates. Lookout reports take priority.
- Host and GX Tower replays finished at 2120 and 5604. The forced-rest
  case uses a scripted host plan; the ordinary campaign routes need not
  trigger the warning.

## Linked runtime and package notices — 2026-12-22

- Compared the pinned arm64 toolchain with upstream SGDK 2.11 and the
  `e631bce1` cartridge. [Runtime review](DISTRIBUTION.md#runtime-and-source-review)
  covers both unpackers, the debugger and fonts, six Z80 drivers, library
  resources and five GCC arithmetic helpers.
- Verified nine indexed document hashes and the MXR notices in five files.
  Isolated package tests rejected altered notices, missing sound sources
  and changed installation instructions. `distribution.py --archives-only`
  checks the local ZIPs without executing the archived build.
- Contributed code and artwork rights and GCC exception eligibility still
  require review. Access to the original aPLib site required host approval.

## HSC detuning and slides — 2026-12-22

- The converter stores each song's pitches in regional YM2612 tables.
  Slides change the frequency without restarting the envelope, including
  changes after key-off. Instrument offsets apply when a note starts.
- `python3 -B genesis/tests/music.py` compared one loop of each of the
  31 desktop HSC scores with register writes from the host-compiled cartridge
  driver at 50 and 60 Hz. Matched 25,648 mapped attacks including 3,409
  detuned notes, 853 slides, releases, drum timing and loop lengths.
  TITLE still attacks at tick 8 and loops after 2,217 ticks. Six FM voices
  omit 3,390 source attacks and use different patches.
- On `a7879fa5`, sampled the live TITLE score pointer, regional pitch
  table and row pointer in GX at the title screen. Between two successive
  wraps, measured 654 packed rows in 7,309 NTSC / 6,091 PAL frames, within
  one frame of 2,217 ticks at 18.2 Hz. Cue and PCM request tests passed
  in both regions. Next: listen on real hardware.

## Apple Silicon launcher check — 2026-12-22

- After rebuilding the ROM, `./Play\ Genesis.command --check` rebuilds and
  verifies the signed app, prints the ROM and core hashes and exercises
  the callbacks against a private copy. It checks short key taps, frames,
  PCM, a password error, the Justin/Maloya password, return to title and
  preservation of an existing `.srm` file. Normal launch also checks cached
  bundle contents and the signature.
- Linux arm64: shell syntax, argument handling, simulated packaging and an
  equivalent GX controller route passed. The pinned Mac core digest is
  unchanged. Live nightly access required host approval. Next: run the
  native check on Apple Silicon, then launch normally and check window
  focus, audio output, mute and quit. No native build or device run here.

## Gludo's badge and Danner's money — 2026-12-22

- Preserve the taxi ticket, badge, loan, Danner encounter and room payment
  when the trip reaches Briggs. Carry them through acceptance or the ring
  ending and V1 passwords. A taxi ride alone no longer implies a completed
  kiosk. The ordinary Justin/Maloya password is unchanged.
- In an isolated desktop Profi SDL run (`build/genesis/opening-review/play.c`),
  called the original story handlers with the loan declined, first Danner
  answer and Briggs accepted. Checked £3 → £23 → £13 → £28 and
  `RAID_MATT_1` → hotel with the badge. Skipped intervening jobs and menus.
  Host travel, game, organization and chapter tests passed, including a
  restored campaign through job five and the Walrus raid without Dart.
- GX `alternate.py` on isolated `c5dd5d74` and combined `a7879fa5` passed at 50/60 Hz:
  after password entry Matt kept the badge and either £13 plus the £320
  ring or £139 after the kiosk sale. The regular Dart, family, prison and
  emergency flight paths passed.

## Cartridge validation — 2026-12-23

Current `build/genesis/DerClou.bin` SHA-256
`a900a88ba9c41131be2ee5863d36b3e210668477e4c1d8872dccca51b9dc51d6`,
checksum `DA33`, 4,068,040 bytes linked, 126,264 free in the 4 MiB image.
GX `profile_rom.py` at 50/60 Hz reached the solo credits and title with
identical campaign passwords. Static work RAM: 29,682 bytes, minimum free
heap 20,734 bytes, estimated peak stack 2,224 of 2,560 bytes. The kiosk
replay reached tick 215 in 3,584/4,300 frames. See
[speech checks](#intro-and-victoria-station-pcm--2026-12-23)
for the revised audio scope. Run `python3 -B genesis/tests/validate.py --local-release -j 6`
with the intended inputs indexed. Hardware and Mac listening checks remain open.
For the local Linux desktop probes, point `C_INCLUDE_PATH` at
`build/genesis/desktop/local/usr/include/SDL2` and `LIBRARY_PATH` and
`LD_LIBRARY_PATH` at `build/genesis/desktop/local/usr/lib/aarch64-linux-gnu`
using absolute paths if using the cached SDL_image installation.

### Previous cartridge — 145 recordings

`build/genesis/DerClou.bin` SHA-256
`d2ae6419af9c06a0c456867208f5d48b3715cb95ddee0a9a3c2862641cf1874c`,
header checksum `6860`. SGDK 2.11 linked 4,165,604 bytes and padded to
4,194,304 (28,700 free). Local Linux arm64 tests, using the patched image:

- Run `python3 -B genesis/tests/validate.py --local-release -j 6` and check
  all seven digests in the [run's manifest](DISTRIBUTION.md#prepare-and-verify-offline).
  ZIP hashes depend on the exact index, including documentation and tests.
- `python3 -B genesis/tests/check.py`, `sh genesis/sdl/run.sh --check` and
  `python3 -B genesis/tests/music.py` passed. The SDL panel test runs the
  portable cartridge logic. The separate [desktop comparisons](tests/desktop/README.md)
  use the original Profi SDL executable and data.
- `voice_codec.py` checks all 145 packed recordings (25 minutes 42 seconds).
  `desktop/intro.py` compares the original animation triggers with the
  cartridge. For [GX speech and timing](#speech-in-genesis-plus-gx--2026-12-23),
  run `voice.py` and `voice_output.py` with `--hz 50` and `--hz 60`.
- In `genesis/tests/`, run `cartridge.py`, `profile_rom.py` and `blastem.py`
  with Python 3. Each covers both regions. Run `desktop/capture.py` with
  and without `--crown`, `cues.py`, `alternate.py`, `kiosk_ui.py`, `lookout.py` and
  `password_ui.py` with `--hz 50` and `--hz 60` separately. The captures
  exercise `longplay.py` and `crown.py`; the cue test runs `sabien.py`.
  GX passed both victories, alternate exits and the new radio commands.
  BlastEm passed the split routes through Tante Emma. Both emulators also
  passed the [street trips](#london-on-both-emulator-cores--2026-12-22),
  early and full-day observations, interior visits and information panels.
  Both checked Baker Street's ten poses, the overnight wait, the lock pick's
  requirements, the hammer purchase, and the Jeep and Fiat truck overlays.
  The Tower watch with travel restored in GX at 12:18 on day 713523.
- Original Profi SDL matched the host simulation across 112 cases with
  5,688 events and 116,231 controlled strike draws. The desktop music test
  compared the `INVEST` opening and loop: 2,560 ticks, 140.655 s PC versus
  140.659 s cartridge driver, 22 attacks omitted. In GX both regions on
  `25bc0cc1` switched from `STREET1` to `INVEST` and back at Tante Emma.
- GX 50/60 Hz produced identical job records and campaign passwords.
  The checked-in GX records match the 60 Hz captures. `desktop/compare.py`
  matched all 24 interactions across the main nine scenes and 31 on the
  separate Crown route. The revised return walk clears the alarm icon;
  `tests/buildings.c` checks its restored pixels. The SDL lookout report
  depends on its random stream; use
  `desktop/lookout_trace.py --verify-port` to reproduce those draws.
- GX frame-end samples: 29,880 bytes static work RAM (+210 with speech),
  minimum free heap 20,536 bytes, estimated stack 2,216 of 2,560 bytes in
  both regions.
  Peak queued DMA 4,088 units, 49 of 80 entries; excludes immediate transfers.
  VRAM is separate: the floor renderer reserves 1,225 atlas, 12 marker
  and 128 HUD patterns (43,680 bytes), plus SGDK tiles below `$C000`.
  Kiosk replay took 4,300 NTSC / 3,584 PAL frames to tick 215. Fast mode
  requests 32×; complex scenes can take multiple VBlanks per update.
- `tools/genesis/package.py` and `genesis/tests/distribution.py` verified
  local drafts, indexed files, notices and a byte-identical fresh developer
  rebuild. Both packages stay under `build/genesis/packages/`. No release
  uploaded or licensor contacted.

Hotel shortcuts coexist with street travel. One-hour surveys use fixed
increments. Timed reports wait for input and use the cartridge's own
sequence of strike draws. Some interiors reuse exterior art. Waiting omits
the desktop's passing residents and arrival notices. The information
screens summarize the desktop details. Skill, fatigue, evidence and sale
rules include approximations. Only the zoomed kiosk shortcut assumes a
waiting driver in the campaign. The reduced
FM arrangements omit some notes and use different patches. Voices have a
1,750 Hz low-pass filter and 2-bit compression. Most characters other than
Matt and his older narrator have no dialogue recordings. Listening tests
for clarity and balance remain open.
Next: [physical verification](HARDWARE.md), Apple Silicon launcher testing
and [release-owner review](DISTRIBUTION.md#outstanding-release-checks).

## Tower warning on the cartridge — 2026-12-22

- `python3 -B genesis/tests/lookout.py --hz 50` and `--hz 60` passed in
  GX on `e631bce1`. Leaving on an empty partner track discarded Matt's
  previous plan. With Matt waiting 2250 ticks and Briggs 1620, the live
  cartridge showed Matt's false warning while following Briggs, then mood
  158 → 121 without dispatch. Guard alarm at 720 seconds, emergency flight
  at tick 2175, then Starford only after acknowledging Matt's dialogue.
- Checked the visible HUD glyphs, siren sample pointer and non-silent GX
  stereo output during the alarm. This does not isolate PCM from the music.
  Next: repeat on hardware and listen for distortion or dropouts.

## Password screen — 2026-12-22

- `python3 -B genesis/tests/password_ui.py --hz 60` and `--hz 50` on GX
  `e631bce1` checked the rendered alphabet against MENU.FNT, wrap, scrolling,
  correction of an invalid final character and cancellation. A 470-character
  host-encoded test inventory with all 49 loot IDs reproduced four password
  pages and restored through the pad after restarting GX. This synthetic
  inventory stresses the codec beyond the normal story route. Next: check
  readability and entry on a television after a physical power cycle.

## Hardware checklist in GX — 2026-12-22

- Extended `tests/profile_rom.py` at 50/60 Hz on `5afda06f`. C away from
  an interaction leaves the completed kiosk plan intact. The Starford
  example checks all three KOs, 17 calls, victory at 6090 and restart after
  the first knockout. The atlas wraps targets and buildings both ways,
  returning to the same image. Next: repeat after the flight dialogue change,
  then repeat the [checklist](HARDWARE.md) on physical consoles.

## Lookouts and crew mood — 2026-12-22

- Waiting burglars can warn the crew about a silent alarm or give a false
  report. Show the original warning and the speaker for two seconds of pad
  updates. Check mood every 15 ticks before movement; below 40, display
  `PLAYER_FLUCHT` and resolve an emergency escape. Starford is exempt. The
  last mood sample now feeds the evidence calculation. A separate generator
  restarts with each replay, leaving editor, patrol and police draws alone.
- `check.py` passed, including settlement at tick 15 with low mood. Isolated
  ASan/UBSan passed on lookout, planner and both Tower routes.
  `desktop/lookout_trace.py --verify-port` supplied all 2,178 original SDL
  draws to the host planner at 50 and 60 Hz. Both reproduced the warning
  at 1718, 63 deviation seconds, mood 124 and escape at 2120. Retail draws
  differ from glibc. Simultaneous interceptions and alarms use tick snapshots.
  Exhaustion, interactive encouragement and training are still incomplete.
- GX `e631bce1` passed solo/Sabien, alternate exits and both Tower routes at
  both rates. The longplay test now waits for the burglary count: after 500
  fast NTSC frames the Seniorenheim was at tick 357 of 384 on `5afda06f`.
  Next: verify warning text, subsequent guard alarm and flight in GX.

## Alarm icons and collision — 2026-12-22

- Stamp the alarm icon after both the closed and open frames, following
  `lsShowOneObject`. Isolated converter comparison across 6,912 cell/state
  combinations restored 126 solid pixels on 63 opened objects on 19 floors;
  no default masks changed. Tables shrank by 720 bytes. `tests/buildings.c`
  checks the two pixels at the Crown case and both movement directions.
- Isolated host replay blocked the old left step at 4909 and allowed the
  revised route through 5604. The nine main jobs and Starford were unchanged.
  Next: replay the integrated cartridge and compare the captured plans.

## SDL lookout reference — 2026-12-22

- `desktop/lookout_trace.py` reproduced the no-Crown route on glibc with
  and without instrumentation. Matt's 1,215 checks consumed 2,178 draws.
  At tick 1718, 161 > skill 50 and a second draw of 1 caused a false warning.
  The divisor 9 added 63 deviation seconds. Mood changed 158 → 121 at
  tick 1725, 122 at 1935 and 124 at 2010. No alarm. Next: exercise these
  draws through the cartridge rules, separately from the patrol sequence.

## Crown desktop match — 2026-12-22

- The first return walk hit the case's alarm icon in SDL. Route around it
  by walking down before turning left. SDL allows movement when the displayed
  floor obstructs a burglar on another floor, without adding walking evidence
  or changing noise. Applied this distinction to the scheduler.
- On `056beb02` the two GX captures matched. `desktop/compare.py --crown`
  on glibc seed 3 matched all 31 interactions, including the £850,000 pickup
  at 4890, guard and clock state, positions, action times, quiet escape 5604
  and story keys. Excluded 49 and 101 off-floor steps from walk time. Seed 1
  produces an earlier random police patrol. Next: restore the two blocked
  pixels and verify the revised path on the integrated cartridge.

## Campaign effects — 2026-12-22

- Restored SIRENE for audible dispatch, MARTHORN on capture, FLUCHT for
  car chases and EXPLOSIO with the Jaguar's second narration page. Reminders
  fire once at 119 seconds and every 120 seconds after that. No timed
  explosion animation. Silent alarms alone do not trigger the siren.
- Host `check.py` passed the alarm timing, overlapping horn, chase and story
  checks. `cues.py` on GX `f2da32b1` saw PCM requests for the chases and
  Jaguar on both full Sabien runs; `alternate.py` passed at both rates.
  At 32× one sample can replace the previous one before it finishes. Next:
  check the lookout warnings; verify audio quality on hardware.

## Crew replay controls — 2026-12-22

- During a crew replay, **A** cycles through the burglars, including fixed
  partners. The displayed floor affects collision and alarm checks as on
  desktop. **B** returns to the original editable track. **Start** pauses
  for emergency flight: **A** commits to the escape and its consequences;
  **B**, **C** or **Start** resumes. Holding C during playback accelerates.
- Host `planner.c` and GX `alternate.py` on `081fff04` at 50/60 Hz confirmed
  partner switching, return to Matt, a stopped clock while deciding, resume,
  flight, Starford prison and title. Crown passed at both rates. Changed the
  confirmation wording afterwards to cover forced jobs without an investigation.
  Next: repeat these checks with the replay effects.

## Crown on cartridge — 2026-12-22

- `python3 -B genesis/tests/crown.py --hz 60` and `--hz 50` passed in GX on
  `6b279acc`. Entered the unsurveyed Southampton password and recorded the
  four-person plan with the pad. Verified the case at (292,54) at tick 4890,
  £850,000 added to inventory, both guard states, standard escape at 5604
  and all 15 briefing pages against the original text. Restored the same
  Starford password in both regions, checked all mandatory tracks and
  partner movement through tick 180. Next: compare desktop playback.

## Campaign soundtrack — 2026-12-22

- On SGDK `6efd8900` (`89E7`), `python3 -B genesis/tests/cues.py --hz 50`
  and `--hz 60` ran the full Sabien route and sampled the current song
  pointer each frame. Verified seven Profi streets, Sabien, Southampton,
  HOTEL while editing, BRUCH1 → BRUCH2 after 20% of the longest burglar
  track, FINAL for Starford replay, END and TITLE. First observed Tower
  change: tick 424 PAL, 425 NTSC (32× can run two ticks per video frame).
- Host, SDL panel, GX cartridge, solo and alternate endings, BlastEm and
  profiling passed. 2,121,208 linked bytes, estimated stack 2,064/2,060
  bytes, 21,186 minimum free heap bytes. Next: check the replay controls
  and sound effects. Live pointer checks do not measure analog output.

## Desktop music timing — 2026-12-22

- `python3 -B genesis/tests/music.py` compared all 31 packed arrangements
  with one loop of `mxr_hsc.c` and `fmopl.c`, including opening notes, PSG
  hits and releases. Keep TITLE's setup: first attack at tick 8, repeat
  after 2217 ticks (+7). Reset before the final row sounds on TITLE, STREET3
  and BAR2. The desktop test substitutes the default instrument for invalid
  patch 207 on TITLE's unused ninth intro channel.
- Across SABIEN, SOUTH, BRUCH1/2, FINAL and END, all 8,138 mapped attacks
  matched. Six FM voices omit 1,176 attacks and 602 pitch adjustments
  (up to 14.25 cents). Patches differ; 18.2 Hz gives 168.956 seconds for
  SOUTH vs 168.951 on the PC. Next: verify cue changes in the running ROM.

## Tower with the Crown — 2026-12-22

- `check.py` now plays `tests/crown.c` with the original patrols at both
  rates. From unsurveyed Southampton, Mohammed intercepts the second guard
  before the patrols can conflict at door 420132. Matt disables X3, TOP and
  the second X3; Briggs opens the vault. Crown pickup at tick 4890 (£850,000),
  quiet escape at 5604, `ST_25_OLD_0` and mandatory Starford. Host assertions
  and isolated ASan/UBSan passed. Next: repeat in GX and desktop SDL.

## Desktop comparisons — 2026-12-22

- [Reproduction and scope](tests/desktop/README.md). GX `6b279acc` PAL/NTSC
  reproduced every job record in the `885340a7` fixture. Replayed each plan
  with the original SDL Profi game (Linux arm64, seed 1). Tante Emma, jobs
  3–9 and Tower without jewels matched positions, durations, escape and loot.
  The 24 checked interactions matched desktop reach and timing.
- SDL emitted a false `PLAYER_WATCHDOG` warning at Tower tick 1718; GX
  omits it and its mood adjustment. No alarm or delay in either run.
  Desktop scenes start separately, without campaign skill history or the
  later police investigations. Next: compare the Crown route.

## BlastEm password route — 2026-12-22

- `python3 -B genesis/tests/blastem.py` (build instructions in its docstring),
  libretro `b910633` Linux arm64, passed `885340a7` and `6b279acc` PAL/NTSC:
  three-button input, startup notices, pub and monastery branches, backtracking,
  undo, incomplete escape, speed change and £190 at tick 215. The Maloya code
  matched GX. A new process entered that code, hired Justin and completed
  Tante Emma with £128 at both rates.
- ARM64 core limitation: a long session delivered 3,997 video callbacks in
  one `retro_run`. Split the routes across processes, check one callback per
  frame and use 32× for full kiosk replays (135 NTSC / 113 PAL frames).
  GX covers normal-speed replay. Next: repeat both cores on the final ROM.

## Alternate exits — 2026-12-22

- `python3 -B genesis/tests/alternate.py --hz 50` and `--hz 60` passed on
  GX `e098a9b3` and `6b279acc`. From genuine Baker Street, walk and Starford
  passwords, tested Dart and monastery (ending 4), the family choice (5),
  and prison after missing the power panels (2, tick 6090, 17 calls).
  Verified distinct dialogue pages, time, flags and return to title.
  Normal and Sabien victories passed on the illustrated ROM at both rates.
  Reviewed the GX Tower briefing in `build/genesis/illustrated/review.png`.
  Next: test Crown pickup and its briefing.

## Story illustrations — 2026-12-22

- The Tower briefing uses picture 168 until the visit to the villa. The
  Walrus kiss (157 over 141) accompanies Matt's narration in place of SDL's
  timed pause. The walk uses 165 over Lisson Grove (158), and only the stay
  choice shows 152 over Southampton (163). No extra button presses.
- Isolated `check.py` passed. A host VDP stub rendered the four pictures and
  Lisson Grove; every pixel matched the desktop `gfxMCGABlit` composites
  after Genesis palette fitting (`build/genesis/illustrations/comparison.png`).
  Street tables: 535,350 bytes (+42,280), 720 tiles maximum. SGDK `6b279acc`
  uses 2,119,988 linked bytes, 2,228,224 padded. GX passed the solo route
  at both rates. Next: verify the story cues. No full SDL scene or hardware test.

## Sabien route — 2026-12-22

- `python3 -B genesis/tests/sabien.py --hz 60` and `--hz 50` passed on GX
  for `1f0340ed` and `e098a9b3`. Follow the solo jobs. After job five visit
  Lisson Grove, hotel, Victoria and the Walrus. After seven and eight return
  to Lisson Grove. At the confession after nine choose the first answer.
  The walk, Southampton and Starford passwords (64, 80 and 84 characters)
  matched across regions. No RAM edits. Tower without jewels at tick 2120,
  Starford tick 6090, 17 calls, ending 7.
- Both `ST_27` pages matched the original script rendered with `MENU.FNT`
  and differed from solo. Shared picture 224 and `ST_29`, scrolling credits,
  end card and title return passed. Captures: `build/genesis/sabien/comparison.png`.
  Next: cover the other confession choice, Dart and prison.

## Review archive and notice checks — 2026-12-22

- On `e098a9b3`, GX at both rates matched the two section III notices
  against the original font after a full intro, a skipped intro and on the
  end card. The local review packages passed manifest, indexed contents,
  permissions, installation and byte-identical developer rebuild checks.
  `profile_rom.py` measured 29,230 static bytes, 21,186 minimum free heap
  bytes and estimated stack peaks of 2,064 NTSC / 2,060 PAL.
- Repeat for the final candidate. This verifies visible emulator pixels and
  packaged inputs. Television readability and distribution rights remain open.

## Final job menus — 2026-12-22

- At Southampton and Starford choose **Einbruch planen**, **Objekt
  besichtigen**, **Team und Fluchtwagen** or **Passwort anzeigen**.
  C still shows the password. B leaves a survey or roster. Starford already
  has full knowledge; viewing it costs no time. Each Tower survey adds
  128 knowledge and 5 strike (the cartridge's condensed London session).
  Allow one hour plus two 560–829 minute trips, following the travel draws
  in `tcDoneSouthhampton`. The roster summarizes the fixed team and car;
  it does not implement the entire desktop `Information()` browser.
- SGDK `e098a9b3`, 2,079,112 linked bytes. Host chapter tests passed, including
  the police tip and knowledge saturation. GX `longplay.py` at 50/60 Hz
  opened both rosters, changed survey floors, restored Tower knowledge
  by password, then reloaded the original route for tick 2120 and Starford
  tick 6090. Next: verify the Crown route and updated story art.

## Starford epilogues — 2026-12-22

- `tcDoneKaserne` in `src/story/story.c` chooses `ST_27_OLD_0` with Sabien,
  `ST_28_OLD_0` alone, then picture 224 and `ST_29_OLD_0` in both cases.
  The cartridge now plays both over `END.BK` and continues to the credits.
  CD cue lengths: 9+9 or 9+6 seconds, then 7 seconds. Extras previews solo.
- SGDK `1f0340ed` (2,078,344 linked bytes): portable `check.py` passed.
  GX `cartridge.py` and `longplay.py` passed at 50/60 Hz through the solo
  ending, credits and title. Next: play the alternate route on the ROM.

## Password-only cartridge — 2026-12-22

- [Controls and opening route](#current-build--2026-12-22). This build replaces
  the save slots and plan files mentioned in earlier test reports. The cartridge
  has no backup RAM mapping; the Mac launcher no longer accesses save files.
- SGDK ROM `885340a75556f727f38a67e6a6e4782d2738726185a6f053b8bac245b4fe1d35`,
  checksum `61D4`: 2,073,480 bytes linked (12,100 smaller than `d0c0d754`),
  2,097,152 padded. The unbanked 4 MiB range leaves 2,120,824 bytes for code
  and assets. Package validation accepted a synthetic 4 MiB image and rejected
  two bytes over the limit and an SRAM header.
- A zero-padded 4 MiB test copy with adjusted ROM end booted in GX at 60 Hz
  and passed password entry through Tante Emma. Its upper half held padding.
  `package.py` with a temporary Git index and `distribution.py` reproduced
  the normal 2 MiB cartridge byte-for-byte from the developer ZIP.
- Genesis Plus GX `51348f6`, Linux arm64: `cartridge.py` passed both branches,
  undo/retry, invalid input, cancellation, cold-process resume and Tante Emma
  at 50/60 Hz. The Justin/Maloya checkpoint `CJAE 8BG5 6EBH 2ASF EZAA KT`
  restores £129, 14:52, the Fiat and crowbar. Screens: `build/genesis/entry.png`
  and `build/genesis/code.png`. `longplay.py` at both rates resumed after each
  London job and the Tower, reached Starford tick 6090 and returned from the
  solo credits. Job nine with unsold goods used 74 characters.
- `profile_rom.py`: identical password sequences across regions. Static RAM
  29,230 bytes, minimum free heap 21,186 bytes, estimated stack high water
  2,052 NTSC / 2,048 PAL of 2,560 bytes. Peak queued DMA 4,088 units, 49
  entries. These are frame-end samples and exclude immediate transfers.
- `check.py` passed, including alternate recruitment, the ring, pending
  follow-ups, the agent's one-time payment, the Crown, romance, and a synthetic
  470-character inventory. SDL panel diagnostic `sh genesis/sdl/run.sh --check`
  passed both police routes and Starford. Password entry is cartridge-only.
- V1 stores changes from the scripted milestones and common tutorial outcome,
  with two checksum characters. Codes grow with inventory, surveys, contacts
  and story events. The clock, wallet, share, shops, unsold loot, job access,
  contacts and story choices carry over. Ordinary visit counts, menu cursors
  and player plans do not. Keep V1 table ordering and defaults stable.
- Next: test [physical cartridge power cycles](HARDWARE.md), long codes on
  a television and the Mac launcher on Apple Silicon. No hardware run yet.

## Unified panels — 2026-12-22

- Live dialogue: compared GX hotel, narrator and monastery panels to Briggs
  (`build/genesis/skin2/`). The 2,083,352-byte linked image passed portable
  checks, SDL diagnostics and GX cartridge/full-route profiling at 50/60 Hz.
  The two regions produced identical SRAM. Next: menus and smaller overlays;
  check dense text and bottom-edge readability on hardware.
- Adventure and save menus: reviewed the GX contact sheet in
  `build/genesis/menus2/panels.png`. Packing the 24 opening tilemaps left
  23,608 bytes before SRAM. Portable, SDL and GX cartridge/full-route checks
  passed at both rates with matching SRAM. Next: compact gameplay panels.
- Planner, kiosk, survey and Starford: reviewed `build/genesis/hud3/panels.png`.
  The 128-tile resident HUD leaves 15,828 ROM bytes free. GX cartridge,
  longplay through credits and memory profiles passed at 50/60 Hz with the
  original timing checks. Next: intro hint, credits and end card.
- Final ROM `d0c0d754aff5ca5022543810af75f0fefec899b8a754e8354eea1ba680322069`,
  checksum `525C`, 2,085,580 linked bytes (11,572 free), identical in the
  rebuilt Mac app. Intro, credits, end card and seven/eight-line dialogue
  captures and logs: `build/genesis/cinema/`. `cartridge.py` now checks
  panel colors, selection ribbons, buttons and last-line clearance.
  Portable and SDL checks passed. GX cartridge, solo-ending longplay and
  profiling passed at 50/60 Hz with matching SRAM; 35,232 bytes static,
  15,184 bytes minimum free heap. Next: check overscan and dense text with
  a flash cartridge on real hardware. No physical console run yet.

## Dialogue portraits — 2026-12-22

- ROM `2e53ae2cebc5ee25924f937a647371dba99be8652073dbd85981ff108c8b6493`,
  checksum `06FA`, 2,081,076 bytes linked, 16,076 bytes free before SRAM.
  Bundled Mac ROM matched. Shared opening patterns and packed 4bpp portraits
  fit 65 pictures, including the phone, letter, disguises and birthday guests.
- Instrumented the isolated SDL Profi `Say` calls in `build/genesis/portrait-pc/`:
  Matt 7, Ben 70, narrator 125 around the call home. GX hotel captures in
  `build/genesis/portraits.png`; `cartridge.py` compares the speaker crops.
  `check.py` and the SDL panel diagnostic passed. `cartridge.py`, `longplay.py`
  through the solo credits and `profile_rom.py` passed at 50/60 Hz with matching
  SRAM, 35,228 static bytes and 15,188 minimum free heap bytes.
- Next: check the six-pixel text on hardware and visually confirm the rarer
  guests. Picture 74 uses Neil's third cell on the only row of FACES2, since
  the listed second row is outside the source image. No DOS or hardware run.

## Presentation and controller pass — 2026-12-22

- ROM `19fe9896fc796c07becfff3cea4d3c183af3a0c12e5eda554ebd71d745d12868`,
  checksum `C821`, 2,049,776 bytes linked, 47,376 bytes free before SRAM.
  Verified the signed Mac app contains the same ROM. Local emulator captures:
  `build/genesis/polish/comparison.png` and `preview.png`.
- Genesis Plus GX, 50 and 60 Hz: `cartridge.py` passed the menu, choice,
  survey, hotel, save/reload and normal/32× kiosk checks. The hotel cursor
  previously blanked four sampled frames at 60 Hz; the backdrop now stays
  visible. Also loaded the previous `26ba789b` build's kiosk plan and London
  campaign at 60 Hz. BlastEm x86_64 passed the monastery branches, kiosk,
  sale, fresh-process restore and Tante Emma at both rates.
- The first 60 Hz `longplay.py` missed job 4's report: 370 of 384 ticks in
  500 fast-forward frames. Combining walking redraws reached 384 by frame 480.
  The original controller sequence passed through the credits at both rates,
  without the Crown or Sabien. `profile_rom.py` confirmed matching SRAM,
  32,156 static bytes, 18,260 minimum free heap bytes, estimated stack use
  2,112 NTSC / 2,092 PAL of 2,560 bytes and peak queued DMA 4,088 units,
  49 entries. Portable checks and the SDL panel diagnostic passed.
- Next: [flash-cartridge checks](HARDWARE.md), especially text and overscan,
  save previews and speed changes. The distribution review below was for the
  earlier build; repeat it before release.

## Distribution review — 2026-12-22

- The original Word DOC matched both archived source releases. Package tests
  rejected missing, duplicate, empty and byte-altered DOCs, a missing MIT
  notice and a bad SRAM header. Both ZIPs passed CRC and notice comparisons;
  launcher sources were developer-only and no emulator cores were bundled.
- Packaged the final 2 MiB image twice with identical archive hashes, then
  rebuilt the developer ZIP in an empty directory. Its ROM matched the binary
  ZIP and local cartridge byte-for-byte. Repeat with `python3 -B
  tools/genesis/package.py` then `python3 -B genesis/tests/distribution.py`.
- The [distribution checks](DISTRIBUTION.md) remain open; package validation
  alone does not clear rights or test hardware. The next verification step is
  the [flash cartridge run](HARDWARE.md) on NTSC and PAL consoles.

## Current build — 2026-12-22

Run `./build-genesis.sh`, then `./Play\ Genesis.command` on Apple Silicon or
open `build/genesis/DerClou.bin` in a Genesis emulator. Start (Return), A
(Space) or B skips the intro. Choose **Neues Spiel starten** for Victoria
Station, **Direkt zum Pub** for Briggs or **Intro ansehen** to replay the
opening. Up/Down selects; Start or A confirms; B goes back. Left at the title
opens all 28 building surveys; Right opens the Starford radio exercise, ending
preview and successful example plan (spoilers). C opens password entry.

**New Game:** After the arrival, choose London. From Victoria take Holland
Street, enter the hotel, bluff as Mark Goldberg, take Mami's call and go to
Fat Man's. From the first London panel: A ×4, Down, A ×12, Up ×2, A. Accept
Briggs's offer and advance past Matt's closing narration (13 A presses total
from the first pub page). In organization: A ×2 (buy crowbar), B, A ×2 (hire Justin),
A ×2 (select Fiat), Start. This route reaches the editor with £12. The pub
shortcut still supplies the crowbar and bypasses the driver requirement.

At the pub, accept Briggs's offer and advance through his reply. In the zoom
view, move with the D-pad (arrows), face the target and press A (Space).
B undoes a step or
leaves an empty plan. Start (Return) replays; hold C for 32×, release it to
return to normal speed. Start+C begins at 32×. B returns to editing. At the
result, Start repeats. A returns to the title on the shortcut; successful
adventure jobs go to the police report instead. A through the call and choose
the second answer to the sailor, or Start at the police report for a shortcut
to the dealers. A accepts Maloya's offer. At the post-kiosk summary, press
**Start** to continue to London. A exits to the title.

**Erweiterter Plan:** In the zoom editor press C to copy Matt's route.
Without a crowbar you go directly to the full planner. Press C for commands
and use Up/Down to select **Wechseln zu**, **Warten**, **Schliessen**,
**Beute ablegen** or **Spur löschen**. Left/Right changes the choice or
duration. Radio commands need a radio, unavailable at this job. C+A together
lets you compare tools or select loot before pressing A. The safe is
straight ahead at X 90, Y 86, facing up. See the [full route](HARDWARE.md#three-button-route),
step 11. B on an empty track abandons all crew edits and restores the zoom
plan, or returns to the title on direct entry. In the campaign, a replay
ending at the car can spend the job even without loot. The solo practice
editor lets you try again. A on the crew result advances to the title or
inquiry. Unsold cigars go to London.

**London:** In **London besuchen**, A takes a short visit. Press Start to
[explore from the hotel](#exploring-london--2026-12-22). Left/Right opens
[Information](#campaign-information--2026-12-22) on single-page street
menus. Tap C to wait an hour or hold for up to 16 where offered.
On purchase lists press Start to [inspect an item](#inspect-before-buying--2026-12-22)
or A to buy. Choose [Beobachten](#observation-controls--2026-12-22) outside or
[Umsehen](#looking-inside-buildings--2026-12-22) inside. During crew
playback with a radio, Up opens the [radio menu](#live-crew-radio--2026-12-22).

**Passwords:** In the campaign hotel, press **C** or select **Passwort anzeigen**.
Write down all groups in order; Left/Right changes pages for long codes.
Press **C** at the title, move around the letter grid with the D-pad, **A**
to enter each character, **B** to erase, **Start** to resume or **C** to cancel.
Leave out spaces. An invalid password stays editable. The tutorial and solo pub
shortcut have no checkpoints. Previous `.srm` files are ignored and left intact.

## Phase 4 — desktop and cartridge comparisons

- Ran the original SDL Profi build with dummy video/audio and scripted input
  in isolated `build/genesis/pc-story-check/` and `pc-driver-check/`. See
  [opening](tests/reference/pc_story.json) and [driver](tests/reference/driver.json)
  for routes, seeds and checkpoints. No DOS or physical hardware run.
- Matt cannot drive. Justin White (9840) can be hired in the pub when present.
  Briggs at 10:27, £18 at 11:00, seven minutes to recruit, £6 crowbar,
  two-seat Fiat, 13:39 organization. Justin waits at (64,174) through tick 214.
  At 215 both are at the car. Police office day 712897, 10:22. Recognition
  26/15; Fiat strike 90. Matt's share changes from 53% to 62%. Maloya's
  reference £190 offer pays £117; £129 in hand at 14:52. The cartridge fixes
  the availability and draw sequence for this case. No radio is required.
- Genesis Plus GX: both pub branches and backtracking, travel cancellation,
  title survey and credits, organization, saved route, result, police, dealer
  and payout tested with `python3 -B genesis/tests/cartridge.py` at 50/60 Hz.
  `SDL_IMAGE=localhost/clou-pc-check sh genesis/sdl/run.sh --check` runs a
  **different** test: the cartridge's portable logic on an SDL panel driver,
  including full and shortened post-job conversations. See [SDL](sdl/README.md).
- The opening now retains the [badge and surplus cash](#gludos-badge-and-danners-money--2026-12-22).
  The kiosk uses a fixed Matt route model and
  driver wait, with no freely editable second track. Shopping and recruitment
  use location menus and measured route charges rather than every intervening
  street scene. The direct pub shortcut preserves the two prototype choices.
  Declining in the adventure plays the original monastery choice: retire or
  keep the £320 ring and enter London without the free Fiat. Both choices
  passed at both rates; the latter also passed a host campaign save round trip.

## Continuing campaign

- Pick a target, A to inspect, B to finish the survey, Start to organize.
  In a survey, A cycles forward and Left+A cycles backward within the current
  floor. C changes floors. The title atlas also has Start for the next building
  and Left+Start for the previous one.
- D-pad moves the selected burglar. Review the action and estimated duration
  beside **A** before pressing it. C+A compares tools. B undoes or leaves an empty
  plan. C shows commands (switch, wait, signal, receive, close, drop, clear).
  Plans stay in work RAM during editing, replay and retry. Leaving the mission
  discards the plan. Starting a new session initializes the editor again.
  Up/Down selects and Left/Right changes the argument. Start replays the team,
  hold C for fast playback. After each job, visit the shops and dealers. The
  hotel also offers London visits and passwords.
- The general planner uses a shared 8,064-byte command pool, preloaded guard
  patrols and fixed Starford partners. Camera follows the selected burglar.
  Trigger availability, evidence, sale prices and skills use approximations;
  survey sessions grant 128 knowledge and cost 60 minutes. The continuing
  campaign uses a hotel hub instead of the full street navigation loop.
- GX at both rates: the original seven-minute recruitment leads to minute 819,
  the kiosk job to minute 622 on day 712897, then to the
  hotel with £129 after the £117 payment. Entered the password in a fresh process,
  surveyed Tante Emma twice, hired Justin again and recorded his 30-second
  wait. Matt forced the door and register, picked up £128, and escaped. The
  campaign after the result and second milestone contained £128 unsold, minute
  1094 and building flags `[255,10,0,1]`. Exact inputs: `cartridge.py`.
- The initial two-job profile measured a 2,362-byte stack high-water estimate
  against a 2,560-byte reservation. This prompted moving the roster, temporary
  investigation actors and police reports to fixed storage and unwinding the
  kiosk before entering career mode.
  The updated GX replay (`723f1f60...`) measured 2,102 bytes at both rates,
  26,500 static bytes, 12,558 peak heap bytes, 23,916 minimum free heap
  bytes. Survey queued DMA peaked at 4,088 units (49 entries), Tante Emma
  at 4,040 (49). Frame-end samples exclude immediate transfers. Stack depth
  uses nonzero writes, not a proof of the worst possible depth. The title
  screenshot from BlastEm showed both original notices under the menu.
- Host tests exercise nine milestones and the final-job outcome branches.
  The separate GX controller run reached Southampton at 50 and 60 Hz with
  £4,779 after buying the Jaguar. Jobs 3–9: Pink Villa £20, Seniorenheim £311,
  Baker Street £10, Madame Tussaud £1, Downing Street £50, Victoria & Albert
  Museum £1,000, Old Curiosity Shop £150. The Tower controller regression
  turns off X3 and escapes without the optional Crown at tick 2120. Hold C
  and press A to choose an alternate tool; Left/Right compares speed and
  noise. In the host check at Tower door 430142 the drill took 117 ticks and
  raised an alarm; the quieter brace took 309 and avoided it.
- `python3 -B genesis/tests/longplay.py --hz 60` and `--hz 50` drove this
  entire route in GX with pad inputs. After the Tower, resume by password and play Starford:
  Matt's three calls to Ken/Briggs/Briggs start at 2054, 2699 and 5790. All
  four final positions matched, 17 calls total, tick 6090. Reached the solo
  epilogue, scrolled credits and returned to title. The other endings have
  host script coverage, not full emulator runs. No physical cartridge run.

## Simulation and presentation checks

- Final cartridge `26ba789bc998d651d93e5d3ab0bd22dc864f82327772a83714ce1d97aa186585`:
  checksum `47BE`, 2,046,536 linked bytes, padded to 2 MiB. The Mac app is
  signed and the bundled ROM matches. GX full-route profiling including
  Starford: 31,116 bytes static, 19,300 minimum free heap bytes, estimated
  stack 2,084 NTSC / 2,088 PAL out of 2,560. Maximum queued DMA across all
  surveys was 4,088 units, 49 entries. The standalone Starford example used
  8,917 NTSC / 6,757 PAL frames with C held; 32× is a requested speed,
  limited by processing time. Simulation ticks and final SRAM matched at
  both rates. The complete route uses no Crown and ends without Sabien.
- `python3 -B genesis/tests/check.py` after `./build-genesis.sh` runs portable
  regressions including all 38 floors, collision, mutable doors, 955 survey
  targets, 33 guard patrols, synchronized signals and the 3, 5, 7 and 11-byte
  command formats. Survey: A cycles objects, C floors, D-pad pans, Start
  selects the next building (Left+Start previous); B returns. Original art is
  snapped to tiles, with markers at the source coordinates.
- Host world simulation: kiosk £190 at tick 215 and Tante Emma £128 at tick
  173. Starford's mandatory tracks synchronize at tick 6090 with three Matt
  signals in a **timing exercise**. Up/Down recipient, A transmit, C held for
  32×, Start restart, B exit.
- The separate `starford_world.c` regression uses the full simulation. Headless
  SDL reached `KaserneOk=1`; the first port tripped an upstairs alarm at tick
  3035 and blocked Briggs at tick 3333. Using the displayed floor for checks
  like `plPlayerAction` matched the desktop result: three guards knocked out,
  left panel on, right panel off, document £300,000, 17 calls, flags `0x62`,
  win at tick 6090. This test begins with a completed Tower transition and
  supplies Matt's track alongside the original mandatory partner scripts.
- All 31 BK cues converted. Compared SDL opening pitches and loop timing;
  the kiosk switches BRUCH1 → BRUCH2 at tick 43, then OK on success. Six FM
  voices with PSG drums; slides omitted. Eleven original VOC cues use a Z80
  ring at approximately 6 kHz, temporarily replacing the FM echo. Row-coded
  art and scaled previews cover 78 location IDs with 51 pictures and 16
  animations. The preview ending uses the
  successful branch without Sabien, original narration, END.BK and credits.
- BlastEm 1.0.1-pre Libretro (macOS x86_64 via Rosetta) passed the earlier
  save-enabled kiosk build at 50/60 Hz with matching SRAM and replay frames.
  Also verified the 2 MiB campaign build `833ac35b...` through the sale and
  campaign reload, plus the atlas, exercise and ending preview at both rates
  (`build/genesis/blastem/adventure/`).
  The final `26ba789b...` ROM passed both monastery branches, compressed
  streets, kiosk, £129 settlement, fresh-process reload and Tante Emma with
  crew plan save/load at both rates. Corresponding SRAM matched between
  regions. Captures and logs: `build/genesis/blastem/final-26ba789b/`.
  Local logs: `build/genesis/blastem/x86-{50,60}.log`. The ARM64 build issued
  many callbacks in one `retro_run` in combined long runs; split runs passed.
  `python3 -B genesis/tests/profile_rom.py` measures the local GX build.
  See [distribution gates](DISTRIBUTION.md) before any publication.

## Phase 3 — historical kiosk prototype (superseded by passwords)

- `convert_game.py` reads the original story, objects and 20 relation entries.
  The prototype starts with £3, adds £15 once, grants kiosk access, the Fiat
  and a loaned crowbar. Escape consumes access and records £190 as unsold loot.
  Repeat playback can't grant a second award. The earlier prototype supported
  saving during kiosk planning and practice.
- The former 32 KiB odd SRAM mapping at $200001–20FFFF limited ROM size
  to 2 MiB. Three 6 KiB state + 4 KiB plan pairs had separate CRCs
  and a shared generation. Interrupted overwrites could invalidate that slot.
  The original serialized state is 29 bytes; schema 2 uses 40 and reads
  schema 1. The reference route is 12 + 5 bytes.
- Host tests exercised malformed commands, six full records, power cuts,
  incorrect versions, cross-generation pairing, inventory, clock and rewards.
  `genesis/tests/launcher.m` exercised isolated reload, locking and write errors.
  `python3 genesis/tests/cartridge.py` with the local core and matching symbols:
  both branches, slot wrap/cancel, incomplete escape, full route and fresh-core
  restoration passed. Tick 215, £190, 4,300 NTSC / 3,584 PAL playback frames.

## Opening and Victoria Station — after Phase 2

- `convert_intro.py` converts all five ANIM-5 reels (952 displayed frames,
  484,100 bytes of tile/map updates) using the SDL frame range and delays.
  The original German subtitles, six `CHURCH.VOC` cues and title arrangement
  play on cartridge. No CD speech. `intro.c` uses 1,280 pattern slots (40 KiB
  VRAM), a 2,000-byte map in work RAM and up to 96 tiles per queued batch.
- The menu uses the second reel's logo and `MENU` skyline. Victoria Station
  uses `BAHNHOF`, the four `BAHNHOF.ANI` frames, picture 125 and `ST_30_OLD`.
  The station leads straight to Fat Man's Pub for this demo. London travel,
  the intervening story and saved games still belong to later phases.
- SDL reference under `build/genesis/pc-station/`: selected New Game, seeded
  the street cue draw, observed `ST_30_OLD` with `STREET3.BK`. The ROM fixes
  that choice. SDL HSC wrapped after 2,304 ticks (126.6 s). Compared the
  opening chord and its repeat in SDL and Genesis Plus GX: shared peaks near
  276, 327 and 413 Hz; different FM timbres. DOS and hardware untested.
- Genesis Plus GX: watched through to the menu at 50 and 60 Hz. Three-button
  route: Start (skip), Up → A (replay), B (skip), Down → A (pub), B → Up → A
  (arrival), A ×5 (station choices), A (pub), B → A, A ×9, Down → A (decline),
  B → Up → A (accept), A ×2 (kiosk), B (menu). Compared the first Briggs
  panel with the Phase 2 capture and checked pixel-identical menu return.
  Host kiosk trace passed. Local captures: `build/genesis/test/shots-`
  `mh7ppwto`, `akufzlol`, `swz1ml86` and `rynzr8qq` (earlier NTSC prompt).
- ROM 896 KiB padded, checksum `B6BB`, inclusive end, bundled copy and macOS
  signature verified. Static work RAM ends at offset 6,006 bytes.

## Phase 2 — kiosk reference and verification

- Headless SDL, isolated under `build/kiosk/`: jumped to `Building_Kiosk`
  (509000, area 508001), Matt alone, Fiat Topolino at (35,175), crowbar
  (`Tool_Brecheisen`, 9510) supplied, `srand(1)`. Constructed and serialized
  the plan with `InitAction`, `SaveSystem`, `plSaveTools` and `SaveHandler`.
  Loaded it with `plPlayer`, driving `plPlayerAction` directly instead of
  waiting for menu input. Checked `plGetObjectsList` at the door and register.
- Starting at (44,174), each step moves two pixels in one third of a second.
  The SDL action ends below are the fixtures in `genesis/tests/kiosk.c`.

| Action | Duration (ticks) | End tick | Matt (x,y) |
| --- | ---: | ---: | --- |
| Right | 23 | 23 | 90,174 |
| Up | 5 | 28 | 90,164 |
| C: force door 20032 | 45 | 73 | 90,164 |
| Up | 32 | 105 | 90,100 |
| Right | 5 | 110 | 100,100 |
| C: force register 20039 | 30 | 140 | 100,100 |
| C: take £190 (9602) | 9 | 149 | 100,100 |
| Left | 5 | 154 | 90,100 |
| Down | 37 | 191 | 90,174 |
| Left | 23 | 214 | 44,174 |

- Tick 215: SDL `FAHN_STD_ESCAPE` (0x80), 71 seconds, `I_ESCAPED`, result 2,
  £190. At tick 28 an extra Up returned collision 4. Ending at the register
  triggered `PLAYER_NOT_FINISHED` and flag 0x20 at tick 150. SDL subsequently
  allowed emergency escape; the prototype reports the incomplete plan and
  offers editing. `plLivingsPosAtCar` accepts either axis within the car band.
- Genesis Plus GX, three-button controller, final ROM: Start, A nine times,
  Down, A (decline), B, Up, A (accept), A, A (kiosk). Compared work RAM at
  all ten action ends against SDL. Start → result took 3,584 PAL frames and
  4,300 NTSC frames. Also tested blocked Up, undo and reopen, incomplete
  escape and resume, and pixel-identical return to title from either branch.
  Local captures in `build/genesis/test/shots-{np12gsaa,sndlt1ts,8wg335ht}`.
- Host check after building the ROM:

  ```sh
  cc -std=c11 -Igenesis/src -Ibuild/genesis/project/inc genesis/src/plan.c genesis/tests/kiosk.c -o build/genesis/check-kiosk
  build/genesis/check-kiosk
  ```

- `convert_kiosk.py` composites the active 128×160 crop from `TOBAETA0`,
  `TCBUILD`, `TCMAIN`, `BODEN1`, `OBJECTE1/3` and `ALLMAXI`. The initial
  collision mask matched the SDL pixel dump. Zoom is 2×; BG B streams rows
  under two hardware sprites. Only the register was usable in this prototype;
  the full editor now includes the safe. Crowbar durations are fixed for this run; no random delays,
  police, shopping, persistent rewards or car chase yet. Pub score continues.
- ROM 256 KiB padded, checksum `C76A`, inclusive end address checked. Verified
  the Mac signature and identical bundled ROM. `m68k-elf-size`: 234,968 text,
  72 data, 3,930 BSS. Emulator RAM samples: 9,476 bytes allocated on the SGDK
  heap, 812 bytes of visible stack writes (estimate from zero-filled memory),
  about 14,290 bytes total including static data. Budget the full 2,560-byte
  stack reservation. The fixed plan stores up to 1,024 one-byte commands.
- Kiosk patterns: 192 floor + 208 sprites + 98 HUD = 15,936 bytes before
  SGDK reservations, loaded with display off. Sampled queued transfers up to
  1,904 bytes on entry and 816 during playback. A full redraw is bounded by
  23 rows × 64 bytes + 480 HUD + 16 sprite bytes. Physical console untested.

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
