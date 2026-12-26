# Der Clou! — what changes on Genesis / Mega Drive

See [Genesis port decisions](PORT-DECISIONS.md) for the design choices
and [the checklist](TASKS.md) for verification status.

This compares the German six-button cartridge with the
**German Profi game built from [the desktop SDL source](../src/)** using
[this repository's data](../gamedata/). That is the port's gameplay reference.
This comparison doesn't establish how the original DOS, Amiga, base-game
or other language editions behave. **Story and ending spoilers follow.**

The biggest changes for a returning player:

- **Bring a six-button pad.** X, Y and Z handle conversations, calls,
  map overlays and target selection. Speech appears as German text.
- **Write down a campaign password.** You can keep one unfinished plan
  in work RAM. Powering off loses it, even with a password.
- **Recruit a driver before the kiosk.** Walk or take taxis, shop and
  meet people from Victoria Station onward. The kiosk uses the same
  organization and crew planner as other London jobs.
- **Review before committing.** You can seek through each track and
  correct it. Once the job starts, even an empty plan counts. Live risks
  and the [campaign's random sequence](#simulation-differences-that-can-affect-the-result)
  can change the outcome.

The sections below describe differences found in the implementations and
assets. The [verification notes](#verification-and-limits) identify actual
playback comparisons. A match on a particular route says little about
untried choices, other random draws or a different campaign history.

## Starting, controls and saving

| Desktop SDL | Genesis / Mega Drive |
|---|---|
| Startup menu, game files, keyboard, mouse and optional joystick. | A six-button pad is required in port 1 throughout play. A missing or three-button pad brings up a German prompt. Connect a six-button pad and release the buttons to continue. |
| Game and presentation options in the executable and `cosp.cfg`. | German Profi data and text are compiled into the ROM. No in-game edition/language selection, display configuration, separate volume controls, desktop cheats, debug or design modes. Emulator scaling, key mapping and mute belong to the host. |
| Begin a game, load a save or return to the desktop. | Start a new game, replay the intro or press C for password entry. The kiosk is campaign-only. The atlas and Extras are locked at power-on. |
| Save and reload a named game with scene, location, time, database and relations. The planner also reads and writes `.PLN` files. | Passwords restore a campaign menu. No battery RAM, automatic save, PC save/plan import or player plan export. Emulator save states are external to the game. |

**Unlocking the previews.** Starting at the title, press `C → A ← A ↑`
three times, releasing each button before the next press. The first C opens
password entry; finish the sequence there.
Until power-off, Left at the title opens the 28-building atlas and Right
opens Extras: the Starford radio exercise, example plan and solo ending preview.

**Checkpoint rules.** At the hotel menu (including before the kiosk),
during an interrupted journey or at a final job, choose **Passwort anzeigen**
or press C. At the title press C, enter the groups without spaces and
press Start. Long codes span pages. Two check characters help detect errors.

Codes preserve visits, replies, contacts, resident locations and order,
taxi stops, clock, cash, share, inventory, stock, unsold loot, building
knowledge, pending events and gameplay randomness. The game writes V3–V7
depending on cars, skills, police memory and introductions. It also reads V1
and V2; [older codes](PASSWORDS.md#compatibility) lack some history.
The current walk, draft and live playback stay out of passwords.

Sources: [desktop startup](../src/base/base.c), [save/load](../src/gameplay/loadsave.c),
[pad check](src/panel.c), [title](src/main.c), [unlock](src/unlock.c),
[career menus](src/career.c), [password format](src/password.c)
and [entry screen](src/password_ui.c). See also the [controller guide](../README.md#genesis--mega-drive).

## Victoria Station, Briggs and the kiosk

### Getting the job

- From Victoria use the ordinary streets and taxis. Visit the hotel and
  take Mami's call before meeting Briggs at Fat Man's. B lets you revisit
  dialogue before confirming an answer. Confirmed replies stand.
- **Accept** gives Matt the Fiat, £15 and full kiosk knowledge. After
  Matt's comment you're back at the pub. Return to the hotel for the
  letter and credits. Press B in the room for the hotel menu.
  The [Goldberg walk](tests/desktop/README.md#victoria-station-and-briggs)
  reaches it at 12:02 with £18 and the free taxi ride still available.
- **Decline** leads to the monastery choice: retire or return to London
  with a £320 ring and no free Fiat. Pooly's call has dialogue if Matt
  has the ring.

### Organizing and planning

Hire a driver. You can buy tools at Mary's or trade the Fiat at Marc's.
Choose **Objekt planen** at the hotel. If you own only one car, the kiosk
menu selects it automatically. The [first checkpoint](PASSWORDS.md#before-the-first-job)
keeps recruits and confirmed crew membership. After a cold restore, select
the driver again if several crew members qualify.

The [crew planner](#planning-and-carrying-out-a-burglary) opens directly.
Each burglar has a track. Leaving the driver's track empty produces
different waiting evidence from recording a wait at the car. The £6
crowbar opens the door, register and safe. An axe and hammer suffice for
the door and register. The register holds £190; the safe holds £90 and
£100 in cigars. You can take the items separately or leave a bag for a
partner. The [seven SDL comparisons](tests/desktop/README.md#kiosk-editor-and-playback)
use supplied equipment, Justin and controlled draws for the host replay.

### Inquiry and sale

The kiosk uses the ordinary chase, investigation and share calculation.
In the [GX cases](tests/settlement_ui.py), Matt's register route with
Justin idle ends at tick 215 with a 62% share. Justin's axe and hammer
route ends at 294 with 61% for Matt. Both leave £190 in stolen cash.
Matt empties both containers in the third case: 271 ticks and 63%.

Press A on the summary to continue. Start skips through the first job's
dialogue and Briggs's call. You can save at the hotel before the sailor's question
on Holland Street. Start stops at the choice. Showing him the goods leads
to prison. Deny it and you can keep the cash and cigars or sell either
or both. Stolen cash only reaches the wallet through a sale. The campaign
keeps the actual visits, replies and [accepted sale](PASSWORDS.md#after-the-kiosk).

Sources: [desktop story](../src/story/story.c), [organization](../src/organisa/organisa.c),
[opening](src/opening_events.c), [Briggs](src/narrative.c), [crew and trade](src/agency.c),
[settlement](src/mission.c) and [chapter transition](src/chapters.c).

## London, people and money

| Activity | What changes on the cartridge |
|---|---|
| Travel | **London erkunden** resumes travel from the hotel room. Street menus combine exits, opening hours and activities. Closed doors cost no time. Return to the room to open the hotel menu with B. In a taxi, B returns to the pickup after 20 minutes. Destinations use fixed story order because passwords record membership only. |
| Waiting and residents | Residents move as time passes. Where available, tap C for an hour or hold for up to 16. As in SDL, an arrival notice requires an increase from a nonzero count at the previous hourly check. Press C again to keep waiting or B to stop. |
| Look and Talk | X inspects the scene or people present (1 minute). Y opens conversation (7 minutes). A greeting establishes acquaintance. Available questions depend on the person and their sympathy for Matt. |
| Telephone | Z in the hotel room charges 4 minutes before opening the directory, even if cancelled. Known contacts appear in object ID order; SDL lists newer contacts first. Only London residents can answer, and their lines can be busy. |
| Recruiting | Offer a **Job** in person or by phone. Declining a share counts as an offer and can lower sympathy. Only people who agreed appear in organization. Rehire participating partners after the job; unused recruits stay available. |
| Organization | Choose the target, car, driver and up to two helpers. The picker shows all seven skills, including **Aufpassen**. Seats limit crew size. The ninth job's Jaguar requirement takes precedence over the Abbey's Fiat truck rule. A draft recalls valid selections. |
| Information | Paged numbers replace desktop bars. Contacts have descriptions; a file reveals stats and skills. **Beute** adds individual item sheets to SDL's category totals. Building estimates use knowledge and a local random draw on opening; changing pages keeps the estimate. Entry costs 1 minute at the hotel or via Left/Right on eligible single-page street menus. Final job menus are free. |
| Shops | Start previews a tool or car on purchase lists. Browsing leaves gameplay randomness intact. Asking Mary for a firm resale offer consumes draws even if Matt declines. Marc's prices reflect the current car condition. |
| Garage | **Werkstatt** offers overhaul, body, tyre and engine repair, and repainting. Pay once up front and again at each half-second repair interval. Repainting costs money before color selection. Condition and paint persist through sale and repurchase. |
| Fencing | Dealers roll once per nonempty category on each request, including refusals. Sales can affect sympathy before the next category is quoted. Items within a category use ID order because the inventory omits acquisition order. Matt's cut is rounded down per item. |

### Organization and the clock

Ordinary London organization, including the kiosk, costs **443 game minutes**
if you leave without starting a job, even when keeping a draft. Committing
costs **27,153 minutes** instead. SDL charges before its plan file picker.
The cartridge charges once on final confirmation. Editing, seeking and
cancelling the confirmation are free. The Tower and Starford skip both
charges. See the [organization and commitment cases](tests/desktop/README.md#kiosk-organization-and-the-first-checkpoint).

Sources: [desktop actions](../src/gameplay/gp_app.c), [clock](../src/gameplay/gp.c),
[phone and waiting](../src/scenes/scenes.c), [dialogue](../src/dialog/dialog.c),
[garage](../src/scenes/cars.c), [dealer](../src/scenes/dealer.c),
[walk](src/walk.c), [residents](src/residents.c), [conversations](src/conversation.c),
[businesses and crew](src/agency.c), [prices](src/market.c), [repairs](src/garage.c),
[information](src/information.c) and [time charges](src/mission.c).

## Reconnaissance and maps

- **Beobachten** outside a target follows the original schedules. SDL's timed
  bubbles become a three-entry log. A or Start advances, B requests a stop,
  C completes the watch. The first search can still run to a scheduled
  event before stopping. In SDL a later patrol can override an earlier
  stop request during that search; the pad remembers B through the search.
- Ordinary jobs require access and at least **128 knowledge**. Observation
  takes game time and risks raising suspicion. The title atlas grants no
  campaign knowledge. Buckingham Palace refuses observation even after
  Matt gets its plans from Downing Street.
- The assigned Tower plan opens at zero knowledge. **Tower beobachten**
  charges two journeys of 560–829 minutes each plus scene departures of
  seven and five minutes. Starford starts fully known. See the
  [observation comparisons](tests/desktop/README.md#building-observation).
- **Umsehen (19 Min.)** inside an open target gives no knowledge.
  The map reveals `floor(object count × knowledge / 255)` entries including
  scenery. Only accessible revealed objects can be selected. SDL's initial
  selection can reach one entry beyond this limit.
- Z shows individual contents, X cycles known alarm and power panels,
  Y toggles guard routes and C changes floors. The cartridge omits links
  to unknown objects from both lines and counts. Lines use an eight-pixel
  grid; pins keep their position within each tile. See the
  [map comparisons](tests/desktop/README.md#interior-maps).

Sources: [desktop search](../src/scenes/invest.c), [interior](../src/scenes/inside.c),
[guard drawing](../src/planing/guards.c), [observation](src/observation_ui.c),
[maps](src/investigate.c), [Tower travel](src/chapters.c) and [access rules](src/campaign.c).

## Planning and carrying out a burglary

One tick is **⅓ second** in both games. A normal step moves two pixels.
Changing the displayed burglar can affect collision and alarm checks for
other floors in both versions.

| Feature | Difference from desktop |
|---|---|
| Editing | The D-pad records steps directly. X/Y select the previous/next nearby target. A records the suggestion; Z lists legal actions, tools and loot. B undoes a step or action. C opens crew commands. |
| Draft | C then X keeps one [session draft](tests/draft_ui.py), even through a return to the title. B on an empty track also leaves, keeping the other tracks. Resume with the same building, crew, driver and car, retaining all prior tools. Extra purchases and repairs are fine. C then Y asks to discard. Replacing recorded tracks also needs confirmation. |
| Review | Start opens **Vorschau** at tick zero. A changes tracks. X/Y seek by action, Left/Right by tick and Up/Down by second. C rewinds; Z jumps to the selected track's end. B resumes editing the original burglar. Rewinding or switching tracks rebuilds the preview and can take time on long plans. |
| Capacity | SDL budgets 25 KiB for linked actions. Editable tracks share **8,064 bytes** of compact records, with runs of steps combined. The byte counts don't translate directly to equivalent plan lengths. Guard and mandatory partner tracks live separately in ROM. |
| Timing and radio | SDL lets you dial a wait in whole seconds. The pad offers ⅓, 1, 5, 10, 30, 60 or 180 seconds; press Z to adjust by seconds or ticks. Planned signals and waits are distinct from the five live morale messages. With a radio, Up pauses playback to call the team or an individual. |
| Commitment | Start in review asks for confirmation. B/C cancels; A consumes the draft and starts at zero. B cannot undo live play. Even a blank plan spends a committed London job. |
| Playback | A changes the followed burglar, including fixed partners. Hold C to request 32×. Busy scenes can run slower; the display can combine several steps while simulation still processes each tick. X pauses for the last 32 reports; scroll with Up/Down and resume with X or B. |
| Flight and failure | Start pauses for confirmation. B, C or Start resumes; A triggers emergency flight on the next tick. Low mood or finishing away from the car can force flight. Police can catch the crew. |

### Simulation differences that can affect the result

- **Randomness.** Travel, residents, observation, trade, burglary and police
  share a [saved xorshift32 sequence](PASSWORDS.md#format-and-tests).
  Editing and review suppress live draws. The job starts with a copy and
  returns the updated state at settlement. SDL uses its platform's random
  generator, so identical plans can give different warnings, injuries or bids.
- **Work and injury.** Live work rolls for danger and duration. The recorded
  time is a minimum, so a discount alone cannot shorten a matching plan.
  Injury or losing a fight can end a burglar's track. Damage changes health
  and the condition used for fatigue. The injury warning comes 29 ticks
  after the injury if play is still running.
- **Learning.** The burglar who uses a tool gets the practice even if a
  partner takes the loot. Existing skills can improve even for idle crew. Health
  and panic reset between jobs. SDL can carry reduced panic into the next
  job, changing [later tool times](#measured-differences).
- **Seniorenheim.** Review can go past 200 seconds. If still running at
  tick 600, live play shows picture 217 and Matt's message before forced
  flight. Press A, B or Start to continue. Holding C cannot skip it.
- **Reports.** Alarms, injury warnings, lookout calls and forced rests end
  fast-forward. Release C and press again to accelerate. The panel gives
  priority to audible alarms, then injuries, lookout calls and rests. The
  history retains [simultaneous reports](tests/desktop/README.md#simultaneous-crew-reports)
  with ticks and speakers. Quiet detections slow playback without announcing
  the alarm.
- **Moving spotlights.** Red and gold squares can leave photo evidence in
  darkness. Dashed white squares carry no photo risk. Contact is checked
  once a second before movement, even for burglars who finished their tracks.
  Cutting power disables connected lights. Masks reduce photo evidence.
  Pins can obscure a beam. See the [dark-floor tests](tests/desktop/README.md#moving-spotlights).

The 12 nonempty [`.SPO` files](../gamedata/DATA/) declare **115 paths**.
Five Tate paths lack a controller and one Natural Museum path is empty.
Of the [109 drawable paths](tests/spots.c), 31 can register contact.

| Building | Spots | Building | Spots |
|---|---:|---|---:|
| Kenwood House | 3 | British Museum | 15 |
| Natural Museum | 9 | National Gallery | 16 |
| Victoria & Albert Museum | 3 | Bank of England | 6 |
| Tower of London | 15 | Starford Kaserne | 12 |
| Madame Tussaud | 6 | Tate Gallery | 10 |
| Buckingham Palace | 14 | Bulstrode | 6 |

Sources: desktop [planner](../src/planing/planer.c), [action storage](../src/planing/system.c),
[player](../src/planing/player.c), [tool and combat calculations](../src/data/dataappl.c),
[spot movement](../src/landscap/spot.c) and [contact test](../src/landscap/landscap.c);
cartridge [editor](src/editor.h), [planner](src/planner.c), [work](src/job.c),
[crew](src/crew.c), [lookouts](src/lookout.c), [reports](src/reports.c),
[random draws](src/random_game.h) and [building conversion](../tools/genesis/convert_buildings.py).

## Escape, police and long-term progression

- **Car capacity.** SDL can prompt for loot to leave behind. The cartridge
  preserves old holdings, prioritizes the document and then takes the most
  valuable remaining items that fit. This difference is **unreachable with
  normal Profi data**: volume is counted once per distinct loot ID. All 49
  total 536,614 units; even the smallest car holds 900,000.
- **Chase and inquiry.** The cartridge calculates the chase from speeds
  and the final gap, avoiding SDL's possible signed overflow on a quiet job.
  Press C on the summary for pursuit details. After escaping, page through
  seven traces per burglar, questioning and the car search. The report
  shows the resolved results, so reading a page again costs no time or draws.
- **Police memory.** Recognition follows the person; suspicion follows the
  vehicle, even through sale or seizure. Paint, condition and time can
  affect a search. The game saves the underlying suspicion separately
  from those adjustments. V1–5 imports start with original police values.
  The scripted Tower and Starford jobs have no London investigation.
- **Training and relationships.** Actual tool use develops individual
  abilities. Health and panic reset between jobs. The final missions
  apply their own crew adjustments. Sympathy, Matt's popularity, job offers, crew
  availability and dealer relationships can still change. **Sympathy**
  (`Known`) is distinct from **police recognition** (`KnownToPolice`).

Sources: [desktop evidence and chase](../src/scenes/evidence.c),
[learning](../src/data/dataappl.c), [mission preparation and loot](src/mission.c),
[police report](src/police.c), [campaign settlement](src/campaign.c)
and [capacity check](SCRATCHPAD.md#escape-car-capacity--2026-12-22).

## Story progression and endings

- The cartridge uses converted scene conditions and scripted handlers.
  Following a job it can run linked scenes or offer **Reise fortsetzen**.
  **C Kürzen** skips dialogue until a choice. On paths with a confirmed
  reply, going back through the remaining text cannot change that answer.
  Different clocks, encounters and visit histories can change which
  events you see.
- **Marx's bones:** meeting Luthmilla Nervesaw in conversation unlocks
  the £2,000 hotel sale. The [Highgate route](tests/grave.py) hires Lucas,
  takes the bones, meets Luthmilla at Fat Man's and checks that Matt gets
  his 46% share once, even after a password restore.
- **Dossiers:** exchanging the Downing Street document at the hotel grants
  full Palace knowledge and 5 suspicion. The police disguise gives 175
  Tower knowledge without assigning the job. Both dossiers open for free.
- **Walrus:** the raid depends on Matt's badge. The birthday uses eligible
  acquaintances in order, newest first. V1–6 imports lack this order, so
  older acquaintances follow new ones in person ID order. SDL moves each
  guest before the greeting. The cartridge applies attendance and movement
  together at the end so cancellation preserves the random sequence.
- After job nine, choose exits, taxis and waits during flight. Parking
  still has opening hours. Sabien's route depends on the earlier walk.
  B in the hotel room pauses the journey for a password. In Southampton,
  walking, sleeping or fishing costs 180–299 minutes. Information consumes
  an action draw without advancing time. Resuming the stay doesn't charge
  for arrival again.
- The Tower menu adds passwords and a crew preview. Observation charges
  two journeys of 560–829 minutes each plus scene and watch time. The
  assignment also permits planning immediately. Starford starts fully
  known and viewing it is free. Both menus offer Information.
- The Crown is optional and changes the briefing. Starford still uses three
  mandatory partner tracks, with Matt's plan editable. The final jobs bypass
  ordinary London inquiries as in SDL. Solo and Sabien victories have distinct
  narration, a shared last picture and scrolling credits. The pad can advance
  or skip the epilogue and speed up or leave the credits. Prison, deadlock,
  monastery, Dart and family outcomes include their original dialogue
  before returning to the title.

Sources: [desktop story](../src/story/story.c), [meeting people](../src/dialog/dialog.c),
[contact flags](src/market.h), [recruitment](src/agency.c), [scene handling](src/narrative.c),
[chapters](src/chapters.c), [later dialogue](src/followup.c),
[final conditions](src/campaign.c) and [credits](src/ending.c).

## Picture, text and sound

| Area | Cartridge presentation |
|---|---|
| Screen | The desktop's 320×200 indexed presentation becomes a 320×224 tile display. Main 320×140 pictures retain their width. Each 8×8 tile uses one of four 16-entry palettes with three bits per color component. Expect different shading, transparency edges, padding and fades. Large changes can take several frames. |
| London | The building interiors use 25 floor maps, revealed according to what Matt knows. The kiosk keeps its façade. All 38 animated street locations have converted insets (207 poses). Similar static tiles can be merged to fit. Matching inset pixels doesn't establish an identical background or random animation sequence. |
| Burglary | The full planner uses a scrolling map and colored pins for burglars, guards, bags and targets in place of the desktop character animations. Art snaps to tile boundaries; markers and collision tests retain finer coordinates. |
| Text | German text is reflowed into fixed pages, portrait panels and controller prompts. Labels and names can be shortened, and some glyphs change, e.g. `ß` to `ss`. The portrait converter uses Neil's available cell for picture 74 because the listed row lies outside `FACES2`. |
| Intro and illustrations | The five ANIM reels use precomputed tile and map updates, with a skip hint. The Walrus kiss, sleep transitions and Jaguar explosion use timed stills. Press A, B or Start to advance. The family end card waits for input. Escape pictures retain their fixed delays. |
| Speech | All dialogue appears as German text. The 148 source WAVs remain available for the SDL game. The cartridge keeps the intro captions visible through short fades and divides the Victoria narration into five pages. |
| Music | The [31 arrangements](tests/MUSIC.md) split FM channel 3 to play up to seven parts and use PSG for harmony and drums. One loop of each score covers 28,974 FM and 63 PSG pitched attacks and 853 slides. Simultaneous hits on one drum channel share an accent. Patches approximate OPL instruments. TITLE opens at tick 8 and loops after 2,217 tracker ticks (about 122 seconds). |
| Cue selection | All three street tracks rotate, with repeats allowed. Music and effect draws use separate generators and do not change saved gameplay draws. London and Tower planning use `HOTEL`. `BRUCH1` starts at commitment and changes to `BRUCH2` just past 20% of the longest track. After the escape pictures a successful London chase plays `OK` then `FAHNDUNG` after five seconds or on early advance. A lost chase plays `FAILED`. The Tower and Starford bypass ordinary result music. Starford keeps street music through planning and uses `FINAL` on commitment. |
| Effects | Six intro bells use a separate 11,025 Hz sample. Thirteen original VOC effects play at 6 kHz, including the dart, birthday, WC and taxi. **Start** calls a taxi where offered (one chance in ten of a sample); **A** walks to it silently. Kiosk work is silent. The first knock or ring accompanies the page; SDL also waits before that first attack. Leaving early can interrupt repeats. Alarms take priority over incidental sounds on the single DAC. |
| Mixing | DAC playback temporarily masks the sixth FM part (echo); the score continues. One effect can replace another, especially during fast playback. Console listening remains outstanding. |

The [picture inventory](PICTURES.md) maps all 253 records, including
duplicate printed numbers. After job three the cartridge shows the supplied
newspaper at an inferred position; the corresponding SDL record is empty.
Gludo's office uses the cracks and portrait overlays, and the suitcase
appears before the ninth-job call. The garage uses tile-aligned poses.
The police panel summarizes the chase in place of SDL's animated distance
bars. See [the picture checks](tests/desktop/README.md#story-pictures-and-timing).

Sources: [art](../tools/genesis/convert_art.py), [streets](../tools/genesis/convert_streets.py),
[portraits](../tools/genesis/convert_portraits.py), [intro](src/intro.c),
[desktop cues](../src/gameplay/gp_app.c), [cartridge cues](src/streets.c),
[music](../tools/genesis/convert_music.py), [FM driver](src/audio.c),
[effects](../tools/genesis/convert_effects.py) and [subtitle checks](tests/subtitles.py).

## Measured differences

- **Panic and tool times.** After Tante Emma and Pink Villa in the
  [controlled two-job test](tests/desktop/d3.md#skill-persistence-and-the-d35-difference),
  Matt's lock skill reaches 70 in both games. For his next job his panic
  is 52 in SDL and resets to 80 on cartridge. With full knowledge, the
  [hand brace on a steel door](../src/data/tcdata.h) then takes 106 seconds
  in SDL and 108 in the [host-compiled cartridge code](tests/d3.c).
  This timing check supplies all tools.
- **Tower without the Crown.** With glibc `srand(1)`, Matt gives a false
  `PLAYER_WATCHDOG` warning at tick **1718**. The 63 seconds added to the
  deviation score affect morale, without delaying escape at **2120**.
  The [lookout trace](tests/desktop/README.md#measured-route) reproduces
  the warning in the host code by supplying SDL's draws.
- **Seniorenheim, resolved difference.** The [extended wait test](tests/desktop/seniorenheim.py)
  uses a fixed Pink Villa password. After Matt's last step in job four,
  add three minutes with **C, Down, Left twice, A** before **Start, Start, A**.
  German Profi SDL and GX at 50/60 Hz both interrupt after 216 waiting
  ticks for emergency flight at **600** (`0x20`). Without the extra wait,
  both escape normally at **384** (`0x80`). Both routes retain £311.

## Verification and limits

- **Build identification:** see the [work log](SCRATCHPAD.md) for
  each milestone's image digest. The [December 23 validation](SCRATCHPAD.md#cartridge-validation--2026-12-23)
  covers the earlier three-button build with recorded speech.
- **Rechecked for this comparison:** GX opening, choices, kiosk, sale,
  password and Tante Emma at 50/60 Hz; both regional campaigns through
  the solo and Sabien credits, alternate endings and the Crown route;
  isolated SDL replays of both campaigns' nine scenes and the Crown variant, plus
  the extended Seniorenheim case. The standard routes matched the checked
  interactions, times, positions, loot and escape results. SDL used seed 1
  for the main route and 3 for the Crown (£850,000 at 4890, escape at 5604).
  GX continued the main campaign through Starford, credits and title.
- **Audio rechecked:** the [register comparison](tests/music.py) uses the
  desktop player and host-compiled cartridge driver. [GX playback](tests/music_gx.py)
  selects each linked stream in RAM to measure its loop and stereo output.
  [Cue checks](tests/cues.py) trace gameplay music and samples. Console
  listening remains open.
- **Other recorded checks:** [desktop comparisons](tests/desktop/README.md)
  cover kiosk variants, navigation, animation, equipment and observation.
  Some supply stock, access or identical random draws. The desktop burglary
  probe starts each scene separately; it doesn't replay prior training,
  later investigations or a whole SDL campaign. The [SDL panel diagnostic](sdl/README.md)
  runs cartridge logic and is a separate test.
- Untested combinations of actions, all possible event orders and every
  individual text or pixel difference remain outside this inventory.
  [Physical console checks](HARDWARE.md) are still pending.
