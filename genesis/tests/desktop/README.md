# Desktop comparisons

## Intro sound cues

Run `python3 -B genesis/tests/desktop/intro.py` with the SDL dependencies
below. The probe decodes the five original animation files and records the
desktop bell and WAV requests in place of sound output. It runs the cartridge
reels with a simulated VBlank at 50 and 60 Hz and checks all six bells,
skips at the original 28 cue times and normal exit. The cartridge keeps
the embedded captions for all 22 speech cues and plays music and effects.

Run `python3 -B genesis/tests/subtitles.py --hz 60` and repeat at `--hz 50`
for silent playback in GX. The test compares the 25 caption masks in
`INTROPIX` to the cartridge frames, checks reading time and skips, and
typesets `ST_30_OLD` independently to compare all five Victoria pages.
The short captions stay bright through their original fade frames.
The same test inventories all 148 WAV keys and compares the 126 story
entries with the German text in the two linked narrative tables.

## Music and effects

Run `python3 -B genesis/tests/desktop/e4.py` after building the ROM.
The German Profi probe uses dummy audio and video. It compares the
cartridge selector with the original location, taxi, story and burglary
handlers under controlled draws. It checks all 78 mapped locations,
512 street visits, 100 taxi calls, 152 lines of story, both chase
results and the linked sample table. The first ring or knock accompanies
the cartridge page. SDL waits before the first sound as well as between
repeats. Leaving early can stop repeats.

Run `python3 -B genesis/tests/cues.py --focused --hz 60` and repeat at
50 Hz. This covers review cancellation, the kiosk, Briggs's call, Gludo,
Maloya, Dart, both taxi actions and a synthetic birthday checkpoint.
Two Tante Emma replays inject a quiet dispatch or an empty wallet.
Losing the pursuit keeps `FAILED`; escaping and then running out of
money gives `OK` followed by `FAHNDUNG`. Opening details must preserve
the report and play the chase only once. The V2 Tower route gives
silent warnings at 620 and 2060, a guard at 2160 and a siren at 2161
after closing the message history. Flight at 2175 bypasses the chase.
The host suite covers power cuts, WC and simultaneous alarm priority.
See also [the arrangement comparisons](../MUSIC.md).

## Campaign timing and sound in Genesis Plus GX

Use the patched ROM, matching SGDK symbols and `residents_data.h` from
the same build. Run `python3 -B genesis/tests/profile_rom.py` for both
regions. The `replay` row measures the ten-action `register` plan at
normal speed, with Justin's track empty. Start opens review, Start asks
for confirmation and A commits. The count begins after that A press and
ends on escape at tick 215. The C6 run took 4,301 frames at 60 Hz and
3,585 at 50 Hz (about 71.7 seconds). The separate `settlement` row includes
the two-second escape picture and 45 frames for the report. The profiler checks **Fahndung**
for £190 unsold, a 62% share and recognition 26/0, then checks the 17:47
hotel password before the sailor encounter.

Run `python3 -B genesis/tests/cues.py --hz 60` and repeat with `--hz 50`.
On the Sabien route, `HOTEL` continues through review. `BRUCH1` starts
at tick zero on confirmation. `BRUCH2` starts just past one fifth of the
longest recorded track; a frame sample at 32× can differ by one tick.
The listener verifies the terminal tick and holds the replay music
through each escape sequence. Each of the nine London escapes selects
`OK` then `FAHNDUNG` while the crew clock stays frozen. Leave the report
open to hear the switch after five seconds as `FLUCHT` finishes.
After the kiosk, the route goes via `HOTEL`, `GLUDO` and `STREET1` to
`MALOYA`. The Tower and Starford bypass ordinary result music. Starford
keeps street music through planning and uses `FINAL` on commitment.
The test reads score changes and pending PCM requests from RAM, including
nine chases, Briggs's call, the birthday and a single Jaguar explosion.
Kiosk work is silent.
Check audible transitions and overlapping effects separately on hardware.

## Work risks and learning

Run `python3 -B genesis/tests/desktop/d3.py` to check the [German Profi
work and training traces](d3.md). The 14 cases cover tool duration,
injury, guard fights, fatigue, and two jobs with and without a panic reset.

## Moving spotlights

After building the ROM and running `genesis/tests/check.py`, run
`python3 -B genesis/tests/desktop/spots.py`. The `TRACE_SPOTS` build of
`play.c` reads the original Profi lamps with `lsGetSpotList`, runs
`plPlayerAction` and stops `tcStartEvidence` after the seven raw trails per
person. Logs: `build/genesis/spot-reference/<building>/mask-{0,1}.log`.
`light` gives tick, Matt's coordinates before movement, one moving lamp's
position and status (1 on, 2 off), then Matt and Justin's contact counts.
`evidence` gives person ID, count and the seven values ending with photos.
The unaffected burglar's random emergency walking minimum is range-checked.

All 115 records and 220 points match. Profi resets the contact area to zero
for 79 original-building records; these lamps can still be visible. The
Natural Museum includes an empty path. Tate's first five paths reference
an absent controller. That leaves 109 drawable paths, 31 with contact.

| Route (knowledge 255) | Actor | Ticks of contact | Waiting evidence | Photo / with mask |
|---|---|---|---:|---:|
| Tate Gallery | Matt | 69, 72 | 346 | 255 / 170 |
| Madame Tussaud | Justin | 312 through 327, every third tick | 6061 | 255 / 170 |

`python3 -B genesis/tests/spot_ui.py` checks the linked big-endian paths,
then drives both cases with and without a mask at 60/50 Hz in Genesis Plus
GX. Synthetic post-kiosk passwords supply full knowledge, Justin, a Fiat,
battery and electronics kit. Matt opens panel 540189 and switches all six
Tussaud lights off and on. Justin finishes his plan under a lamp while
it's off. The unfinished plans end at 77 and 327, including the final tick.
GX compares the live RNG, electronics practice, light phases and contacts
every tick with `check-spots --trace`, then compares the settled RNG and
both complete trail arrays. SDL uses its own seeded platform draws.
The same GX run verifies sprite links and rendered pixels during editing,
timeline review, live playback and on both floors of the Tower route.

## Kiosk editor and playback

Run `python3 -B genesis/tests/desktop/kiosk.py` with the SDL dependencies
below. This builds the original Profi game with [kiosk.c](kiosk.c). It needs
no ROM, generated headers or emulator. Each case saves `job.pln` and
`desktop.log` under `build/genesis/kiosk-reference/<case>/`. `plan` rows
give the selected slot, desktop menu index, requested IDs, position and
track ticks before/after. `tool` rows list the break relations, prices,
Mary's initial stock, base noise and each actor's ticks (0 = unavailable
or unqualified). One tick is ⅓ second.

The probe supplies the kiosk, full knowledge, Fiat, Justin and the indicated
tools after new-game initialization. It checks driver selection and
organization, scripts `plPlaner` action menus, object lists and movement,
then saves both tracks with the original serializers. `tcBurglary` loads
the plan in `plPlayer`. Its menu callback runs `plPlayerAction` directly.
The test checks the return to the car, standard escape (`2`, `0x80`),
loss of kiosk access, transition to `SCENE_FAHNDUNG` and dealer inventory
categories. The controlled comparison also runs `tcStartEvidence`.
Story travel, recruitment, purchases and dealer prices are outside this
probe. The timings below use Linux arm64, glibc,
`srand(1)` and SDL dummy drivers.

| Case | Editor actions | End tick | Cash (9602) | Cigars (9610) |
|---|---|---:|---:|---:|
| `register` | Matt opens the register; Justin's track is empty | 215 | £190 | — |
| `safe` | Justin empties the safe, cigars first | 202 | £90 | £100 |
| `both` | Matt empties the safe, cash first, then the register | 271 | £280 | £100 |
| `handoff` | Matt also closes and reopens the safe and drops all cash; Justin collects the bag | 298 | £280 | £100 |
| `axe` | Justin uses axe and hammer, closes and reopens door and register | 294 | £190 | — |
| `cigars` | Matt takes only the cigars from the safe | 213 | — | £100 |
| `empty` | Matt waits one second at the car with no purchased tools | 4 | — | — |

There are **three** selectable objects on 508001. `TOBAETA0.REL` gives
the safe two separate loot links. The
£190 safe total and £190 register total have different inventory contents:
cigars go to `Delikatessen`. Each **Take**, **Drop**, **Close** or unlocked
**Open** costs 9 ticks. **Open** on a locked object fails. **Use** with
these tools unlocks and opens it in one action:

| Target | Facing position tested | Matt / Justin at full knowledge |
|---|---|---|
| Wooden door 20032 | Up at (90,164) | Crowbar 9510: 45 ticks; axe 9504: 93 |
| Safe (Wertschrank) 20036 | Up at (90,86) | Crowbar: 24 |
| Register 20039 | Right at (100,100) | Crowbar: 30; hammer 9503: 45 |

For `both`, use the arrows in **Walk**, Space or Return to end each walk.
From Matt's (44,174): Right 23, Up 5, use crowbar, Up 39, use crowbar,
take twice, Down 7, Right 5, use crowbar, take once, Left 5, Down 37,
Left 23. Change person and wait one minute (Up once). Justin starts at
(64,174), so his first rightward walk takes 13 steps. In `handoff` Matt
drops the £280 after taking the register cash. At (100,100) still facing
right he cannot immediately retrieve it: SDL checks the bag's point
against the facing rectangle. After the minute wait Justin walks Right 13,
Up 33, waits three seconds (Right three times), takes the bag at (90,108)
facing up, then walks Down 33, Left 13. The cartridge now checks the
same point and facing direction.

Matt cannot drive. Justin can drive and use Matt's tools on his own track.
The 214-tick wait in [driver.json](../reference/driver.json) was serialized
directly; the desktop wait menu uses whole seconds. A £6 crowbar works on
all three targets. A £5 axe plus £2 hammer suffices for the register job.
Hand and foot fail the combat requirement for both men. Mary stocks the
lock picks (9502, 9514) after job one and radio 9527 after job two
(`src/story/story.c`). Both signal commands return `NO_RADIO` here;
playback offers person change and escape.

### Six-button planner

The D-pad records movement. **X** selects the previous actionable target
in reach, **Y** the next. The last row shows its name and position; the
coordinates beside **Blick** are the burglar's. Each bag, guard or object
is one stop, regardless of tool and loot count. **A** records the displayed
suggestion. **Z** lists the selected target's legal actions. Use Up/Down
or Left/Right to scroll, A to record the highlighted line, B or C to
cancel. The menu shows duration and, for tools, noise. For the kiosk safe
use Z, Right, A to take the cash first, then A for the cigars.

**B** undoes a single step or a complete action, leaving the editor on an
empty track. **C** opens crew commands. Up/Down selects a command and
Left/Right changes the partner, wait or loot type. **Schliessen** applies
to the selected target only. Under **Warten**, press Z to adjust by whole
seconds (Up/Down) or one-third-second ticks (Right/Left). A records the
wait and B/C cancels. The limit is 65,535 ticks per wait.

**Start** opens **Vorschau** at zero. A selects a track, X/Y seek by
action, C rewinds and Z jumps to that track's end. Move Left/Right one
tick or Up/Down one second. The recorded action times stay visible even
when a radio stall delays playback. B resumes editing the original
burglar. Press Start again, then A to commit from zero. Look for cyan burglar
pins and violet guard pins in all three modes.

After building the ROM, run:

```sh
python3 -B genesis/tests/desktop/kiosk.py --compare-host
```

This checks the seven original saved plans against the full planner
with controlled draws at 50 and 60 Hz. The pad route leaves with **C**,
**X**, rebuilds the mission, reviews both tracks and returns to editing
before replay. Each rate covers
84 actions, 1,504 paired actor snapshots and 14 tool uses. In `handoff`,
Justin's three-second wait is a single nine-tick action.
The comparator checks all 3,580 playback draws in order, including 14
danger rolls and 14 duration rolls. On `safe` and `axe`, Matt recovers
and checks his surroundings before Justin acts. Each snapshot includes
both actors' health, condition and seven practice counts. Crowbars train
locks even on the safe. Transferring a bag leaves practice with the person
who used the tool.

The controlled run continues through the chase and evidence review.
`review` compares 293 draws per rate in call order. `trained` records
Known, panic, recognition and abilities 173–179. `settled` compares
Matt's share and review minutes. SDL counts the delays without advancing
London residents here. The host checks resident draws separately.

To exercise three simultaneous targets in `kiosk_ui.py`, take and drop
each safe item separately, then walk Left twice,
Down, Up. From (86,86), X selects the empty safe and Y the cash bag from
the initial cigar bag selection. `crown.c` and `crown.py` share **ZRA**
for the quiet brace and **ZR3A** for the stethoscope.

The four-person check uses a synthetic password from `tests/organize.c`.
It supplies a four-seat Morris and recruits Justin alongside Frank and
Richard. Justin drives. Only Richard waits. Check the names on all four
tracks and on the police report after the four-tick escape.

For the [session draft](../../PASSWORDS.md), run `draft_ui.py` at each
refresh rate. The GX test alternates 2,016 left and right steps to fill
all 8,064 bytes, checks overflow and resumes the complete track. It also
switches campaigns at the title to check replacement and cold restore.
The portable test in `draft.c` fills the same space with 2,688 waits.

## Mary's tool explanations

Run `python3 -B genesis/tests/desktop/tools.py` with the SDL dependencies
below. It generates private `market_data.h` and `tool_text.h` tables, builds
the Profi game and writes `desktop.log` under `build/genesis/desktop/tools/`.
No ROM or emulator is required.

After new-game setup, [tools.c](tools.c) gives Mary all 26 tools with
`TOOLSD` entries. It scripts Down and clicks in the original `tcDescTool`
and `Bubble`, scrolls long descriptions and exits via **Gut, vielen Dank.**
It checks Mary Bolton (portrait 136), the selected object IDs and names,
and all 26 explanations after reflow, dehyphenation and `MENU.FNT` conversion.
Hand and foot have no explanations; `Zange` has no tool record. The test
bypasses story unlocks and purchases and compares text before rendering.
It also runs `InitToolPresent` for all 28 IDs, checking names, danger,
volume, equipment alternatives, skill thresholds and ordered target times.
The randomized trader offer is excluded.

## Marc's parking lot

Run `python3 -B genesis/tests/desktop/cars.py` with the same dependencies.
It generates `car_art.h` under `build/genesis/desktop/cars/` and runs the
original `SetCarColors` and `gfxShow` for all 27 vehicles in all ten
colors. It checks 12,441,600 pixels against the converted maps and palettes, including
the distinction between opaque black paint and transparent background.
The emulator shop routes check the Jeep and Fiat truck on the actual lot.

## Shops, dealers and garage

Run `python3 -B genesis/tests/desktop/b6.py` to replay the German Profi
handlers against [the recorded transactions](b6.tsv). The probe scripts
menu selections, repair timeouts and random draws. It supplies initial
inventory, funds and contacts, and keeps the original scene clocks.
`build/genesis/desktop/b6/cases.tsv` summarizes the 70 cases. The probe
also checks 1,769,472 car bids across all vehicles, wear and sympathy.

`repair-paint-sell-rebuy` starts with £500 and the 1940 Fiat. Three paid
increments and a stop for each part, then blue paint, leave £468 at 15:02.
The component scores are 83/73/93, overall 83. Selling for £437 and
repurchasing for £550 leaves £355 at 17:06. The cartridge host tests
cover complete repairs, cancellation, insufficient funds, a simultaneous
click and timeout, and exactly enough money to buy back a car.

`python3 -B genesis/tests/garage_ui.py` uses pad input in Genesis Plus GX.
The B6 kiosk checkpoint has £110. After the same work it has £78; after a
cold restore and sale it has £515. Both regions check Marc's Start preview,
the new paint and a refused purchase. A preview uses a copy of the RNG.
Requesting a firm offer from Mary consumes the desktop divisor draws
even if Matt declines. Dealers roll once per category on each request.
Within a category the cartridge offers items in object ID order; the
campaign stores values without acquisition order.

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

### Victoria Station and Briggs

`python3 -B genesis/tests/desktop/b8.py` replays [19 German Profi games](b8.json)
from Victoria with the original `PlayStory`, `StdHandle`, taxi, story and
organization handlers. It scripts the desktop menus, skips presentation
delays and runs with dummy SDL audio and video. Three cases load supplied
two-person plans. The baseline reproduces all 20 pre-planning departures
in `pc_story.json`. One walk uses native libc randomness. The other cases
use the portable sequence for story scans, resident moves and observation,
with a separate stream for incidental draws.

`check.py` compares 878 rows from 15 of those routes against the cartridge
opening code compiled for the host. Checks include speech keys, portraits,
money, clock, draws, keys to the room, taxi membership, contacts and scene
counts. The shopping and baseline comparisons stop at organization entry.
The host drives the departure logic explicitly. `cartridge.py` and
`blastem.py` exercise the linked street menus with six-button input.

| Goldberg route | Time | Gameplay RNG |
|---|---|---|
| Victoria after narration | 09:10 | `7b13a768` |
| Reception | 09:38 | `aa24cbd7` |
| Room after Mami | 10:09 | `22e9a8ef` |
| Briggs before reply | 10:27 | `eb461e0c` |
| Pub after accepting, £18 | 11:00 | `e3de1667` |
| Room after Pooly and credits | 12:02 | `a2b5c4aa` |
| Refusal, monastery ending next day | 00:13 | `95d81019` |
| Refusal, Holland Street with ring next day | 09:18 | `b096f6e9` |

The cartridge uses a fixed order for taxi destinations because passwords
store membership. Cancelling returns to the pickup after the normal
20-minute charge. A completed destination scan consumes 52 draws. An
interrupt replaces the location; the location gets no normal departure
charge or visit until Matt actually leaves it.

### Kiosk organization and the first checkpoint

`python3 -B genesis/tests/desktop/c1.py` replays 25 German Profi games
and compares 5,281 rows with [the reference](c1.tsv). The [probe](c1.c)
runs the original story, organization, planner, disk and player code.
It scripts the menus, uses a clean preferences directory for each game
and shares the cartridge sequence for story and resident draws. Other
draws have a separate seed. Use `--case trade` for just the Fiat exchange.
The short summary is `build/genesis/desktop/c1/checkpoints.tsv`.

`python3 -B genesis/tests/organization_ui.py --hz 60` and `--hz 50` play
six approaches in GX. At the first kiosk request, compare visits, clock,
cash, offers, sympathy, membership, tools, car ownership and condition,
taxi stops and random state. Reload each password on a fresh console.

| Route | Time | Cash | Result at organization |
|---|---:|---:|---|
| `early` | 12:02 | £18 | Fiat, no recruit |
| `refuse` | 12:09 | £18 | Declined Richard's offer |
| `shop` | 13:39 | £3 | Frank, four tools, 1940 Fiat |
| `paid` | 16:22 | £13 | Badge and four tools, no recruit |
| `sold` | 15:18 | £439 | Sold the Fiat, planning blocked |
| `trade` | 15:34 | £179 | Frank, 1936 Fiat in condition 40 |

Confirming Frank in `shop` or `trade` gives Matt 10%. The test compares
the editor's driver, equipment, car and share with the desktop selection.
Back out and cold-restore again to reopen with the same crew. A cancelled
selection leaves the original offers and all purchases intact.

London charges 443 minutes on leaving organization or 27,153 on commitment.
The desktop charges before opening its plan file picker. On the cartridge
only A at the confirmation starts the job. B or C returns to review for
free. After commitment Start asks whether to flee, and B resumes play.

`check.py` runs `commit.c` against the C1 trace: 14 exits, 14 attempts
and four desktop picker cases at each refresh rate. `commit_ui.py` checks
the prompts and clock with a Frank checkpoint and a separate Tante Emma
fixture. At the kiosk an empty plan ends on tick 1, an unfinished route
inside ends on tick 106 and flight after ten steps ends on tick 11.
Tante Emma gives ticks 1, 71 and 11. Check the last walking position even
on the flight tick. The crew gains no extra walking trace on that tick.

### Kiosk investigation and sales

`python3 -B genesis/tests/desktop/c6.py` runs 31 German Profi games and
reloads 28 saves in fresh processes. It verifies all 13,967 trace rows by
digest and regenerates [the portable fixture](../settlement.tsv) from the
original `.PLN` files and traces. Inspect `build/genesis/desktop/c6/` for
`actual.tsv`, `summary.tsv`, `settlement.tsv` and each case's SDL log.
Use `--case handoff` for one run. `--record` replaces the fixture and
prints the full trace digest for separate review.

`check.py` feeds the original tracks and 1,314 recorded police draws to
the cartridge code. It compares all seven trails, inquiry delays, crew
shares, car searches, betrayal, history and restores. The 19 recorded
bids are checked separately from the live shop's random prices.

The GX checks use the cartridge's own draws. `settlement_ui.py` plays the
register, axe and both-container plans, then cold-loads the hotel before
the sailor. The £380 route has £280 cash and £100 cigars. Test the first
reply, denial, keeping both items, refusing both offers and selling one or
both. Matt receives 63% rounded down per item: £164 plus £58. `kiosk_ui.py`
also checks the report pixels and all ten continuing routes before and
after travel. `draft_ui.py` checks crew capacity and calculated shares
with two, three and four seats.

### Carrying police evidence into Tante Emma

The [German Profi comparison](d7.md) runs 29 two-job scenarios through
the original SDL handlers and compares the cartridge's responses to the
same draws. One scenario ends at the sailor's question.

Run `python3 -B genesis/tests/d7_gx.py 60` and repeat with `50`. The
register plan leaves Matt and Justin at 26/0 recognition. The three-hour
search misses the Fiat, raising its suspicion from 50 to 255. Inspect
the summary, press C, page right through the pursuit, each burglar's
seven traces, questioning and car search, then wrap around and press B.
The test compares the displayed values with the saved report and checks
that neither the report nor the campaign changed.

Play Tante Emma directly and again after restoring the Maloya password.
At tick 173 both paths give file traces of 5/0, recognition 23/6 and a
four-hour search ending in seizure. Compare all 342 report bytes, the
campaign and the new password. `d7_migration.py 60` repeats the second
job from a V5 code with the same skills but original police records.
This time the crew keeps the Fiat. `d7_boundary.py 60 CODE` accepts the
printed **After Maloya** code and uses controlled RAM edits to exercise
forced rest, confession, pursuit loss and deadlock. Repeat both at 50 Hz.

## Residents and waiting

`python3 -B genesis/tests/desktop/residents.py` runs 29 German Profi SDL
cases with controlled person draws. `check.py` uses the same cases with
the cartridge's movement code and real generator. Compare the order of
people present, clock, two draws per time advance, arrivals and the
16-hour limit. The desktop wait compares occupancy after consecutive
hours. It requires a nonzero previous count, so a first-hour arrival
or someone entering a previously empty room does not trigger a notice.

Run `python3 -B genesis/tests/residents_ui.py --hz 60` and repeat at 50 Hz.
GX loads two V2 test codes, walks to Fat Man's and waits for Justin.
One route continues past his noon arrival until he leaves for the Walrus.
The other stops when he arrives at 00:30. Both check the rendered notice,
the complete ordered list and the next random state after a V3 cold boot.

## Looking around, talking and selling Marx's bones

`python3 -B genesis/tests/desktop/b4.py` compares the original German Profi
handlers against [three recorded traces](b4.json). It runs with dummy SDL
drivers, automates menu choices and controls resident and question draws.
The first two cases start after the kiosk, recruit Justin, observe Highgate,
load a plan and steal the bones. Matt meets Luthmilla before or after the
theft. Both runs pay £2,000 once in the hotel room (£1,240 at 62%). The
third checks Marc's office greeting, movement boundaries and cancellation.
The harness supplies the car, tool and organization selection; it skips
unrelated story interruptions. See `build/genesis/desktop/conversation/`
for the logs and plan files.

After building the cartridge, `python3 -B genesis/tests/check.py` compares
the compiled dialogue with the German text files and drives the street
menus at both rates. The pub test uses the same sympathy and offer choices
as SDL. It checks that knowing someone and having their file are separate.
Thomas Groul's ten choices test paging. The cartridge uses a copy of the
random state for the wording of questions.

`python3 -B genesis/tests/grave.py` plays GX at both rates using only the
pad. Start from the [B6 hotel password](../../HARDWARE.md) at 15:01.
Digits repeat the preceding button; S means Start.

1. `DA ADA4 D2A` takes Dan's free taxi to Highgate. `YA2 DA4 B` accepts
   Lucas Grull's 48% quote for two. The test also declines it on a separate
   run and checks the driver list after cold boots for both answers.
2. Press A to reach the grave at 16:01. `UA` starts **Beobachten**.
   At the first report press C to finish the watch, then A twice.
   Expect 19:00 the following day, knowledge 255 and strike 255.
   `DADA R2UA AAB` returns to the hotel. `UAR4 SA4 S` selects the grave,
   Fiat and Lucas.
3. `R28 CA` puts Matt at the car and switches to Lucas. Matt lacks combat
   skill here, so Lucas handles the crowbar and guard. Record
   `R98 U2 A U33 R57 U30 L126 U A2`, then wait 115 ticks with
   `CDR3A CDL2A CDLA CDA CDA CDLA`. Finish with `L3 A R3 D R126 D30 L57 D35 L80`.
4. Press Start to review, Start again for confirmation, then A to commit.
   The 27,153-minute charge takes the clock from 19:37 to 16:10 on day
   712917 before tick one. Hold C to accelerate. Expect 1,119 ticks
   (1,125 with Matt in SDL), no alarm and £1,300 in unsold loot.
   Matt's 52% preview becomes 46% after the crew gains skills.
   GX checks 373 seconds in RAM and on screen.
   At 17:27 expect suspicion 90 for the Fiat, 1 for Matt and 59 for Lucas.
   Press A seven times to reach the hotel at 17:46 with £110.

Continue with [hardware step 16](../../HARDWARE.md). GX checks the German
text on screen, keeps the bones if Talk is cancelled and verifies that a
greeting suffices for the sale. **Polen → Bierut** reveals the price but
adds no acceptance flag. At 21:55 Matt gets £920 of £2,000. The test
restores the 172-character and 185-character V7 passwords before and after
the sale. It checks Matt's locks, safes, electronics and lookout skills
(50, 30, 40, 60), Lucas's driving and combat (176, 101), and the visit
and milestone history. Returning at 22:08 leaves the balance at £1,030.

## Telephone and recruitment

After building the cartridge, run `python3 -B genesis/tests/desktop/b5.py`.
Four German Profi SDL cases cover 18 calls and 11 offer decisions. The
probe drives the original handlers with scripted menu and line choices.
It supplies locations, story triggers and car capacity. The `edges` case
also checks 43,776 cartridge quotes against `tcGetPersOffer` and 10,752
refusals against `CalcValue`. See `build/genesis/desktop/phone/` for logs.

`python3 -B genesis/tests/phone_ui.py` checks the displayed directory and
dialogue in GX. With the B6 kiosk checkpoint, Justin is busy at 15:05.
Declining at 15:09 changes sympathy from 24 to 20. Accepting at 15:13
unlocks the driver. Briggs is absent at 15:17; no line draw is consumed.
The test cold-restores all four calls and selects the Fiat and Justin.
`grave.py` instead meets Lucas at Highgate and checks the restored driver
list for both answers. `blastem.py` restores a phone hire before Tante Emma.

The cartridge lists known contacts by object ID, like its Information
menu. SDL lists the most recently acquired relation first; V3 passwords
retain membership only. A nonresident can join in person, as Marc does at
his office, but cannot answer a call. Organization leaves unselected
recruits available after settlement.

## Information

After `python3 -B genesis/tests/check.py`, run
`python3 -B genesis/tests/desktop/b7.py --panels build/genesis/check-information`.
The German Profi probe scripts menu choices and scrolls the original
presentations. It checks contact access, one minute and two resident draws
for `StdHandle(INFO)`, and free direct access at the Tower. It supplies
controlled draws to `tcGetBuildValues` for 28 buildings, 256 knowledge
levels and 255 draws each. The portable tests check each building's
accumulated results. The ROM draws from a copy of the gameplay sequence
on each Information visit. Paging leaves the current estimate unchanged.

The panel comparison checks the rendered text for 58 profiles, 113 skills,
57 descriptions and 49 individual loot records, allowing for glyph changes
and reflow. The desktop Information menu gives category totals. The port
also offers individual sheets using the desktop planner's `InitOneLootPresent`
fields. The test supplies synthetic inventory values and checks the original
names, weights and volumes. The GX tests check the actual font and controller
navigation, including Marx's bones before a sale.

## London animation

After building the cartridge, run `python3 -B genesis/tests/desktop/animations.py`.
For each of 38 animated locations, the probe runs the original `PlayAnim`
and `animator` alongside the host-compiled street renderer, with the same
cosmetic random draws. It compares the initial background and a full cycle
of each inset after conversion to the cartridge palettes. The 50 and 60 Hz
simulations cover skipped panel frames, VBlank counter wrap and the tile
and transfer limits. Static scenery outside the animated insets is excluded.

The same probe compares all 5,120 pixels of the hotel telephone to Profi
`gfxShow(175)` after Genesis RGB conversion, including the eight pixels at
palette index zero. It checks that the surrounding room stays unchanged and
that `gfxShow(173)` restores the original map and colors without a second
arrival. This exercises the renderer with simulated VDP transfers.

## Story pictures and timing

The [inventory](../../PICTURES.md) explains the picture numbers, scene
order and exceptions. After building, run `python3 -B genesis/tests/picture_banks.py`
to check the linked pointers, decompression, palettes and transparency.
`desktop/animations.py` compares the original Profi raster against the
cartridge renderer at knowledge 0, 1, 127, 128, 254 and 255 on 25 starting
floors (6,720,000 pixels). The SDL probe intercepts the story waits.

After `check.py` builds `check-story`, run `python3 -B genesis/tests/stills_ui.py --hz 60`
and repeat at 50 Hz. Six synthetic hotel checkpoints exercise the newspaper,
morning, dream, rainy evening, kiss, suitcase, Jaguar and family ending.
Check the sound buffers, first flash and return to dialogue. The intended
durations at 60 Hz are 10 frames per minute asleep, 180 for the kiss, 150
for the suitcase and 150 + 200 + 260 for the Jaguar. The test counts stable
frames; the burning car remains visible while the next panel loads.

## Interior maps

After `python3 -B genesis/tests/check.py`, run `python3 -B genesis/tests/desktop/maps.py`.
The German Profi probe loads all 38 floors directly with dummy SDL video
and sound. It traces `lsShowRaster` at knowledge 128 and calls
`tcShowObjectData` for each accessible object at 255. It compares all
1,467 objects in relation order, chained flags, 405 loot entries (IDs,
values, weights and volumes) and 341 outgoing alarm and power links.
It calls the original sheet initializers directly and skips the menus.

The test captures the 33 starts and 1,031 line segments from `grdDraw`,
aligns the half-size coordinates to the live guard pins, and compares
all 3,490 occupied tiles including junctions and viewport seams. The
cartridge clips links at the last known object even when SDL would expose
a hidden endpoint. For controller and pixel checks run
`python3 -B genesis/tests/maps_ui.py --hz 60 --tower` and repeat with `--hz 50`.
This checks the secret atlas, then enters the forced Tower plan at zero
knowledge. Check actor pins on both floors in the editor and live replay,
and at the car when review rewinds to tick zero.

## Building observation

After building the cartridge, run `python3 -B genesis/tests/desktop/observation.py`
with the same SDL dependencies. The test scripts timeouts and clicks in the
original Profi `StdHandle(INVESTIGATE)` and `Bubble`, bypasses story unlocks
and feeds identical strike draws to `invest.c` and the host-compiled
`observeBuilding`. It checks all 26 schedules and the Buckingham refusal
before and after the plans: 117 cases, 5,744 events and 117,891 draws. Each event in
`build/genesis/desktop/observation/desktop.log` records draws so far, day,
clock minute, knowledge, strike, displayed minute and German text. Comparison
allows the HUD glyph substitutions and reflow of the two untimed notices.
At Tante Emma from 14:52, the 15:15 patrol displays 15:14; clicking it ends
the search at 15:50. At the Tower later patrols can overwrite that first
click. This checks simulation and text, excluding pad input and retail RNG.

At Tante Emma from 05:30, stopping at report 12 gives 120 knowledge at
12:01. Report 13 gives 130 at 12:13 and permits planning. At the jeweller
from 07:30, reports 15 and 16 give 120 and 128. For both pairs the real
`tcCheckOrganisation` agrees with `campaignCheck` on refusal and eligibility.
The portable `observation_ui` test checks the three-entry log, A/Start, B during a
multi-patrol search, C through a full day, and the Palace warning before
and after the Downing Street plans arrive.

Run `python3 -B genesis/tests/observation_gx.py` for standalone six-button
checks at both rates. Fixed passwords bring Matt to London and Southampton.
The test reads the log, refusal and planning headings from screen pixels,
checks the campaign clock and RNG, restores a Tower watch and starts a
zero-knowledge Tower plan with Start, Start, A. B during live play leaves
the clock running.

The additional `tcDoneSouthhampton` probe intercepts `plPlaner` to check
that the forced Tower assignment permits planning even at zero knowledge.
It scripts Gehen and `StdHandle(INVESTIGATE)`, then returns to Southampton.
It supplies cartridge draws during the trip, with the report estimate and
street music omitted. Both journeys include the departing scene's minutes
(7 and 5), resident moves and the next interrupt scan. The V1 Crown route
arrives at 02:14, finishes at 02:40 the following day with 255 knowledge
and 219 strike, and returns at 12:39 on day 713523.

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
python3 -B genesis/tests/desktop/capture.py --hz 60 --cold-restore
python3 -B genesis/tests/desktop/compare.py --gx build/genesis/desktop/gx-60.json
```

Use `50` in both commands for PAL. For the other ending, add `--sabien`
to `capture.py` and use `sabien-gx-60.json` or `sabien-gx-50.json` for
the comparison. `capture.py` also accepts `--core`, `--rom`
and `--symbols`. With `--cold-restore`, the script re-enters every distinct
password displayed during the campaign on a fresh GX boot. It compares all
1,337 campaign bytes and the regenerated code. `validate.py` compares both
regions against the [E1 saves](../reference/checkpoints.json) captured on
`11e3ca0`, before picture and sound changes. The 15 solo and 14 Sabien
checkpoints share their first seven codes. This catches changes to the saved
gameplay RNG even when both regions agree. Omit `--cold-restore` for a faster
standalone capture.

The capture also samples work RAM after each GX frame, aggregating the
boots of a single route. The separate cold re-entry runs are excluded.
The minimum free heap includes fragmentation. Stack depth is estimated
from the deepest nonzero word in SGDK's initially empty reservation.
Zero writes or temporary allocations can escape detection. Queued DMA
uses VRAM bytes and CRAM/VSRAM words; immediate transfers aren't counted.
The size and entry peaks can occur on different frames.

The test runs longplay unchanged with a console subclass that reads
job state after frame batches. Its offsets depend on the 68000 layouts in `crew.h`,
`job.h`, `police.h` and `campaign.h`. It records the player tracks, starting
and final positions including guards, burglar walk/wait/work ticks, escape
report, and increase in unsold loot. The separate `police` records
track recognition, the actual vehicle, suspicion and seizure in GX.
Actions are `[type, ticks, target?, param?]`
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

## Seniorenheim interruption

Run `python3 -B genesis/tests/desktop/seniorenheim.py` after building the
cartridge. `--desktop-only` needs just the SDL prerequisites above. See
`build/genesis/desktop/seniorenheim/{short,delayed}/` for the plans and logs.
The delayed run also saves picture 217 as `217.rgb` (80×64, RGB24).

Both plans use job four from the main route. The fixed V3 Pink Villa
checkpoint reaches the editor on day 712899 at 05:06. After Matt returns,
the delayed plan adds **C, Down, Left twice, A** for a three-minute wait.
**Start, Start** opens review and confirmation without advancing the campaign.
**A** commits once, advancing 27,153 minutes to day 712918 at 01:39. The
SDL probe starts at that time and runs `tcBurglary`, `tcKarateOpa`, `gfxShow`
and `plSay`. It acknowledges `Bubble` after recording the lines, portrait
and timeout. Both games keep £311 and enter Fahndung. The usual route ends
at 384 ticks with `0x80`. The delayed run ends before the actors move on
tick 600, after 216 wait ticks, with `0x20` and no alarm. V3 starts
with original abilities. Both routes give Matt 55 in locks and Justin
121 in driving, with a 62% share for Matt.

GX at 50 and 60 Hz checks the edited tracks, playback, positions, individual
times, report, loot, job completion and restored campaign. It compares all
5,120 pixels at (20,61) after reducing the live SDL colors to Genesis
precision. Matt's lines wrap in the planner HUD. A fresh A, B or Start
continues to the escape pictures; held fast-forward cannot skip the message.
Both routes check the 80×64 crops against SDL. The delayed route adds
213 and 215 before 211 (80, 80 and 120 frames at 60 Hz; 67, 67 and 100 at
50 Hz). Normal escape shows just 211. The test presses buttons throughout
and checks the campaign is unchanged until the last picture clears.

## Late travel and story branches (E1)

Run `python3 -B genesis/tests/desktop/e1.py` to reproduce [the trace](e1.tsv).
The [probe](e1.c) loads German Profi data in the original SDL executable
with dummy video and audio. Four runs start `PlayStory` at a seeded ninth
result. They cover solo travel without the suitcase, leaving Sabien with
the suitcase, retiring with her, and failing Starford. The fifth run calls
individual handlers for the two dossiers, birthday, raid, Dart, sailor
and deadlock. Its locations are synthetic. Input, random draws, waits and
the two final `plPlayer` results are controlled. Speech and `Present` calls
are logged in place of interactive rendering. `done` records the event and
return IDs divided by 262144, day, minute **before** the scene duration,
duration and Jaguar ownership.

After building the ROM, `python3 -B genesis/tests/check.py` compares the
cartridge event stream with the recorded speech keys, portraits and story
files. `chapters.c` checks decisions, time, charges and state. **C** skips
marked prose up to a choice; **Start** also skips in the first job, call
and sailor exchanges. Only **A** confirms the sailor reply. Backing out
there repeats Gludo's approach without a second journey.

For a pad and pixel check run `python3 -B genesis/tests/story_ui.py --hz 60`
and repeat with `--hz 50`. `build/genesis/check-story --hotel` generates
its synthetic V7 password. The test visits both dossiers and reads the names
and greeting on screen before checking the committed guest placements.
Use `password_dense.py --hz 60` and `--hz 50` after the host suite to
exercise all 16 pages of a synthetic 2,177-symbol V7 password in GX.

## Measured route

The current [GX fixture](../reference/longplay_gx.json) uses the campaign's
saved random state. In both routes Matt leaves Justin's kiosk track
empty. The £190 register job finishes at tick 215. Save at 17:47 before
meeting the sailor. After denial Maloya offers £190; Matt keeps £117
and has £129 at 19:08. Rehire Justin by phone before each London job.
After Tante Emma, check Matt's locks at 70 and Justin's driving at 133.
Police seize the 1940 Fiat. Buy a £100 Ford Model T from Marc for jobs
three and four and pay £1 for grey paint. Sell the £439 cash and £20
household goods to Maloya, then sell the Ford for £79. Buy the £260 Fiat
from 1936 and pay £8 to repaint it grey. Both routes retain the 1936
Fiat and buy the Jaguar for job nine.
Matt observes each London target to full knowledge and returns to the hotel
before planning. Both routes use Justin's original 18 steps at Old Curiosity.
On the Sabien route visit the Walrus after the reunion, before job eight.
Read five greetings: Mary, Dan, Justin, Eric and Ben. The car's raw
suspicion after job eight is 255 with Sabien and 210 solo.

After job nine interrupt and resume in the room at 09:19, wait one hour
and travel to Cars & Vans. Enter the parking lot and check that only
the Jaguar is lost. With Sabien, visit Lisson Grove and confirm the first
answer. In Southampton open Information, save, return to title, restore
and resume. Cycle through walking, sleeping and fishing until Briggs arrives.
The solo route takes 2,260 minutes and the Sabien route takes 2,361.
On the solo route check the Tower watch and restore the earlier password.
With Sabien, sleep once more (269 minutes) to avoid a later radio alarm.
The zero-knowledge Tower plans start on day 713539 at 14:18 solo and day
713538 at 16:03 with Sabien. The capture samples the clock after
confirmation, before fast playback starts.

Linux arm64, glibc 2.41, SDL2 2.32.4, SDL2_image 2.8.8, seed 1. With
the E1 ROM `9a0e0751…`, GX gave identical job and police records at
50 and 60 Hz for each route. All 24 desktop object checks per route were in reach and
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
`Search.DeriTime` reached 63. The historical GX capture above had no
warning. The synthetic Southampton start in `tower.c` rolls once for Plan
and now gets two warnings at 136 and 387 (27 seconds of deviation).
Neither sequence causes an alarm or delays escape.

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
[lookout.py](../lookout.py) uses a separate V2 checkpoint and the cartridge
generator. Three Plan entries (new, resume, then new after discard) advance
the saved RNG from `000008c2` to `d7a5d753` without advancing the clock.
Matt waits 2,250 ticks and Briggs 1,620. Each actor rolls recovery
and checks the surroundings before the next acts. Matt's false reports at
617 and 2060 add 25 and 76 seconds of deviation. The guard raises the alarm
at 2160 and the team flees at 2175. [fatigue.py](../fatigue.py) changes
only Matt's exhaustion byte after the first step. The next live draw gives
one rest tick and recovery from 241 to 231 at condition 220.

### Simultaneous crew reports

Run `python3 -B genesis/tests/desktop/crew_reports.py` for German Profi
SDL and six-button GX at both rates, or add `--desktop-only`. Matt and
Briggs each walk left three ticks and right three. After tick 1 the test
sets both exhaustion values to 241. It controls the eight SDL rolls at
tick 2 and sets the cartridge job RNG to 3034447033. Both engines now
interleave recovery and lookout checks by actor. The eight draws leave
the job RNG at 2357890935. Neither engine receives scripted messages.

Expect Matt's rest, lookout and complaint, then Briggs's rest and lookout
at tick 2. Compare the German HUD pixels for all five entries newest first,
check that X freezes time and the RNG, then compare the actors' positions,
walking and waiting totals, two calls from lookouts, six seconds of deviation
and escape at tick 8. `lookout.py` separately checks a normal Tower run
without RAM injection, including the guard alarm and siren.

For a natural rest, run `python3 -B genesis/tests/rest_pad.py --hz 50`
and repeat at 60. The pad route starts from New Game, hires Frank Maloya
and records 230 ten-step trips out and back at the kiosk. Verify the
first real rest at tick 3479, Matt's complaint, the speed drop while C
remains held and acceleration after a fresh press.

Run `python3 -B genesis/tests/desktop/quiet_alarms.py` for a controlled
Tower replay. The port stops accelerating on a new alarm (D29). As in SDL,
radio interception, detection by a patrol, excess noise and timer expiry
do not announce detection. Matt reports the passing patrol separately.
X opens the last 32 crew reports. During fast playback release C on
**loslassen: x1**, then press it again, even if no message appeared.

## Tower with the Crown

```sh
python3 -B genesis/tests/desktop/compare.py --crown
```

This separate comparison uses [the Crown capture](../reference/crown_gx.json)
and defaults to seed 3 to reach the pickup on glibc. The nine-job command
uses seed 1. Logs for this route go to `build/genesis/desktop/crown-<seed>/`
and `crown-<seed>.json`.
To recapture from the V1 Southampton password with [crown.py](../crown.py):

```sh
python3 -B genesis/tests/desktop/capture.py --crown --hz 60
python3 -B genesis/tests/desktop/compare.py --crown --gx build/genesis/desktop/crown-gx-60.json
```

The route completes a Tower watch and restores its password before planning.
At 255 knowledge, X3 takes 150 ticks and the vault 1,734. The waits keep
the pickup and return aligned with the patrol despite the faster work.
GX 50 and 60 Hz gave identical tracks and results. The
second guard was knocked out, Briggs opened the vault, both panels were
disabled and Matt took £850,000 at tick 4890 (508043, 292,54). GX returned
all four to (104,232) at tick 5604 with a standard escape. `security` records
both guard states, alarm minutes and clock 420155 seconds: `[0,2,7,37]`.

The `practice` rows compare person, fight seconds, health and counts for
abilities 173–179 before leaving the job. Matt gets seven lock and three
electronics uses, Briggs one safe use and Mohammed one combat use. With
full knowledge chloroform takes 75 ticks (25 seconds). The forced job skips
ordinary skill gains. The [controlled combat cases](d3.md) use the same
approach with zero knowledge and a separately timed 87-tick action.

Selecting Plan after the watch rolls `actionTime` once (`3e3b33c7` →
`503c0326`). GX's two false reports at ticks 179 and 2621 add 105
seconds of deviation without delaying the plan. The SDL comparison keeps
`srand(3)` and normal hazard, duration, fatigue and patrol rolls. Compare
the recorded outcomes; the two generators can issue different warnings.
For spotlight checks, use a dark floor with contact-enabled Profi lamps.
The Tower's visible lights have no contact area. Sampling light positions
must preserve the job's draw order.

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
those updates too: 57 steps for Briggs and 101 for Mohammed, recorded
as `offscreen` rows in the desktop log. Compare all 31 interactions,
security, movement, loot and the `ST_25_OLD_0` and `KEN_PLAN` dialogue.
