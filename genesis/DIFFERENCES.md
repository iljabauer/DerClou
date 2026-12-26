# Der Clou! — what changes on Genesis / Mega Drive

See [Genesis port decisions](PORT-DECISIONS.md) for the agreed changes to
this build and the differences to keep.

This compares the German cartridge `a900a88b` (23 December 2026) with the
**German Profi game built from [the desktop SDL source](../src/)** using
[this repository's data](../gamedata/). That is the port's gameplay reference.
The Profi buildings and story events are part of the baseline. This comparison
doesn't establish how the original DOS, Amiga, base-game or other language
editions behave. **Story and ending spoilers follow.**

The biggest changes for a returning player:

- **Write down a password before leaving the campaign.** Plans disappear
  when you leave a job. There are no disk saves or cartridge save slots.
- **London takes less legwork.** You can still walk and take taxis, but the
  hotel also offers direct visits, shopping, recruitment and fast surveys.
  You lose free-form conversations, phone calls and garage work.
- **The kiosk has two editors.** Use the full one for the safe or to give
  the driver a plan. The zoom view teaches the register route.
- **The same plan can have different consequences.** Time charges, retries,
  training, police memory, spotlights and some scripted events differ.
  [Two measured examples](#measured-differences) show where this matters.
- **The intro and Victoria Station are voiced.** Later dialogue and endings
  are text-only. Music, graphics, menus and animation have been adapted.

The sections below describe differences found in the implementations and
assets. The [verification notes](#verification-and-limits) identify actual
playback comparisons. A match on a particular route says little about
untried choices, other random draws or a different campaign history.

## Starting, controls and saving

| Desktop SDL | Genesis / Mega Drive |
|---|---|
| Startup menu, game files, keyboard, mouse and optional joystick. | Three-button pad in port 1. D-pad moves or selects; A confirms, B backs out or undoes. C and Start change meaning with the screen. The footer shows the available actions. |
| Game and presentation options in the executable and `cosp.cfg`. | German Profi data and text are compiled into the ROM. No in-game edition/language selection, display configuration, separate volume controls, desktop cheats, debug or design modes. Emulator scaling, key mapping and mute belong to the host. |
| Begin a game, load a save or return to the desktop. | Title adds **Direkt zum Pub**, **Intro ansehen**, a free atlas of all 28 buildings (Left), password entry (C) and Extras (Right). Extras include a Starford radio exercise, a successful example plan and a solo ending preview. These can reveal solutions before the campaign does. |
| Save and reload a named game with scene, location, time, database and relations. The planner also reads and writes `.PLN` files. | V1 passwords restore a campaign menu. No battery RAM, automatic save, PC save/plan import or player plan export. Older prototype `.srm` files are ignored. Emulator save states are external to the game. |

**Checkpoint rules.** At the hotel, during an interrupted journey or at a
final job, choose **Passwort anzeigen** or press C. No checkpoint during the
opening, kiosk, practice or a live burglary. Codes preserve the clock, money,
share, inventory and shop changes, unsold loot, building access and surveys,
contacts, story choices and pending events. They omit ordinary visit counts,
menu selection, the current walk, editor tracks and replay progress. They
encode differences from scripted defaults, including the common Justin/Maloya
outcome. Longer campaigns can require several pages. Two check characters
detect transcription mistakes. At the title use C, enter the groups without
spaces and press Start.

Sources: [desktop startup](../src/base/base.c), [save/load](../src/gameplay/loadsave.c),
[title](src/main.c), [career menus](src/career.c), [password format](src/password.c)
and [entry screen](src/password_ui.c). See also the [controller guide](../README.md#genesis--mega-drive).

## Victoria Station, Briggs and the kiosk

### Getting the job

- **New game** uses a separate opening trip. It offers exits, waiting, a
  small taxi list and specific encounters. It gates the pub meeting on the
  hotel sequence and Mami's call. The taxi prize, Gludo's badge and loan,
  Jim Danner's gift and room payment can affect the outcome. Backtracking
  can cancel the trip or reverse a dialogue choice before it is committed.
- **Accept** gives Matt the Fiat, £15 and full kiosk knowledge. The campaign
  shows Matt's closing comment, then goes straight to organization. **Decline**
  can still lead to retirement or London with the £320 ring and no free Fiat.
  B can back out even during the refusal sequence.
- **Direkt zum Pub** skips the trip, closing comment and organization, lends
  a crowbar and lets Matt practice alone. It bypasses the driver requirement
  and returns to the title. Neither branch starts a continuing career.
- The campaign uses a dedicated kiosk menu. Matt must keep Briggs's Fiat and
  select one of **Justin White, Frank Maloya or Dean Esters**. SDL uses
  the normal organization checks and people Matt can actually recruit.
  The cartridge shows driving ability and shares, suggests tools and can
  reset unsuccessful shopping decisions. With the Fiat and driver, Start
  can confirm a plan even without the suggested equipment.

### What the two editors allow

| | Zoomed kiosk | Erweiterter Plan |
|---|---|---|
| Entry | With a crowbar, including solo practice. | C copies the current zoom route. Without a crowbar the campaign enters here directly. |
| Crew | Record Matt only. In the campaign the driver waits at the car. | Independent Matt and driver tracks in the campaign. Practice stays solo. An empty driver track and an explicit wait yield different waiting evidence. |
| Actions | Up to 1,024 commands: movement, force door, force register, take £190. Fixed work times of 45, 30 and 9 ticks. | The regular crew editor, including waits, alternative tools, closing, taking individual items, dropping bags and handing loot to the other burglar. No early radio. |
| Safe | Unavailable. | The safe holds £90 cash and £100 in cigars. A crowbar works on all three locks. An axe and hammer suffice for the door and register. |
| Exit | Undo, replay, retry an incomplete escape or return to title. | B on an empty track abandons all crew edits. If imported, the original zoom plan is intact. Failed kiosk results allow replanning. |

SDL uses its general planner for the kiosk. Its three selectable objects,
including the safe, are available in the full cartridge editor. See the
[seven compared plans](tests/desktop/README.md#kiosk-editor-and-playback)
for exact routes, times and loot.

### Inquiry and transition to London

- Zoom reconstructs evidence from fixed work, Matt's walk and a waiting
  driver. The full editor passes both actors' actual walk, wait, work,
  position, alarm and mood data. It checks escape, arrest and loss of the
  Fiat before committing the job. A failed check can send you back to plan.
- The kiosk investigation uses a recorded sequence of random draws with a
  midpoint fallback. The share calculation assumes two crowbar uses by Matt
  even if the driver did the work, other tools were used or nobody took loot.
  On the reference route Matt's share rises from 53% to 62%; Maloya pays
  Matt £117 on £190, leaving £129 after the £6 crowbar.
- Start at the police report skips the call and sailor exchange, keeps their
  time charges and proceeds on the non-prison branch. Playing the exchange
  normally still allows the bad answer.
- If you have stolen cash you must sell it to continue. The three dealers
  offer fixed quotes here. Cigars stay in inventory for London. With only
  cigars or no loot, there is no cash sale. **Start** continues from the
  summary; **A** exits to title once the cash is gone.
- The cartridge recreates opening events and a prescribed visit history
  from the tutorial result, including the Pooly call and letter events.
  Those events can be recorded without showing their dialogue. It infers
  the dealer from the payout, favoring Maloya if trades obscure the match.
  Money and time come from the tutorial. SDL carries the live game forward.

Sources: [desktop story](../src/story/story.c), [organization](../src/organisa/organisa.c),
[trip](src/travel.c), [kiosk setup and sale](src/organize.c), [zoom](src/plan.c),
[full result](src/kiosk_result.c), [inquiry](src/aftermath.c), [police](src/police.c)
and [chapter transition](src/chapters.c).

## London, people and money

| Activity | What changes on the cartridge |
|---|---|
| Travel | **London besuchen → Start** starts a walk from the hotel. Street menus combine exits and available activities, show opening times and page through taxis. B returns directly to the hotel without retracing the journey. Taxi cancellation returns to the departure point. The destination order is reconstructed from story unlocks. |
| Direct visits | The hotel also offers nine short-visit destinations. A charges 10 minutes, C an hour, then checks story events. The hotel target and trading lists bypass the intervening streets and door checks. Story conditions still apply, including frightened dealers and Sabien's availability. |
| Waiting and residents | On eligible streets tap C for one hour or hold for up to 16. The cartridge keeps residency and story arrivals, but advancing the clock doesn't move the population from place to place. No passing people or arrival announcements while waiting. |
| Talk, look and call | SDL lets Matt inspect the scene and people, choose someone present, ask context-dependent questions, make or decline offers and call known contacts at the hotel. The cartridge has scripted conversations and shopping/recruitment lists. No general **Talk**, street **Look** descriptions, telephone directory, busy lines or unanswered calls. Scripted calls and building interiors remain. |
| Recruiting | The hotel lists eligible London residents with a job or join flag, skills and shares. The picker shows six skills, omitting lookout ability. Select a driver and up to two helpers. Confirming recruits the team together; no need to locate or interview each person. Cancelling a draft doesn't model rejected conversations, their sympathy changes or offer counts. This can change later betrayal risk. |
| Organization | Choose the target first, then fill a fresh car and crew form. SDL remembers previous selections and separates planning from starting the burglary. The cartridge checks seats, driver, access and at least 128 knowledge for ordinary jobs. The Abbey's Fiat truck rule and the ninth job's overriding Jaguar rule remain. |
| Information | All six categories remain. Paged numbers replace desktop bars and detailed presentations. Contacts without a file get a generic message, loot is totaled by category, and building values are fixed instead of varying with knowledge and a random draw. Information costs one minute at the hotel or on eligible single-page street menus; the final job menus are free. |
| Shops | Buy/sell lists and Start previews replace much of the conversation. Mary's 26 explanations, the 28 tool records and Marc's 27 car overlays are included. Tool resale quotes use the clock or kiosk preparation time and stay stable during browsing. |
| Garage | You can reach the garage and inspect car condition elsewhere. There is no overhaul, body, tyre or engine repair, or repaint menu. Cars use their stored model values with scripted final-job overrides. |
| Fencing | After the kiosk, choose individual loot entries in either direction. The game draws once per nonempty category on arrival using day, minute and dealer. It fixes the rate when first quoted. Sales still affect dealer sympathy and Matt's cut. Revisiting at another time can change the offer. |

### Where the clock diverges

These are **game minutes**, separate from elapsed play time. They affect
opening hours, story encounters and the cartridge's random draws.

| Action | SDL reference | Cartridge |
|---|---|---|
| Talk / general Look / make a call | 7 / 1 / 4 minutes in `StdHandle`. | These commands are absent. Later team selection has no separate interview charge. |
| Prepare kiosk | Travel, dialogue and business actions actually taken. | A fixed route allowance including seven minutes for recruitment, plus successful trades. The usual one-purchase route takes 159 minutes from 11:00 to 13:39. |
| Commit or leave ordinary organization | `StdHandle(PLAN)` adds **27,153** on commitment or **443** on returning from organization without a job. | The kiosk defers 27,153 plus the departing room time until escape. Later London jobs omit both organization charges. Investigation delays and story time still apply. |
| Use the hotel shop shortcuts | Travel to each business and use its scene commands. | Allow 9 minutes for tools or cars, 7 extra for a car purchase prompt, 108 for a car sale, 11 for a dealer and 17 extra if empty. No journey between businesses. |

Sources: [desktop actions](../src/gameplay/gp_app.c), [clock](../src/gameplay/gp.c),
[phone and waiting](../src/scenes/scenes.c), [dialogue](../src/dialog/dialog.c),
[garage](../src/scenes/cars.c), [dealer](../src/scenes/dealer.c),
[walk](src/walk.c), [hotel](src/career.c), [businesses and crew](src/agency.c),
[prices](src/market.c), [time constants](src/market.h), [kiosk clock](src/game.c)
and [information](src/information.c).

## Reconnaissance and maps

**Six-button update (D-1):** The one-hour visit described below is gone.
Use **Beobachten** outside the target or in the Tower menu. Ordinary jobs
require 128 knowledge. The assigned Tower plan opens at zero knowledge.
A Tower visit charges both trips and the seven- and five-minute scene
departures. See the [observation tests](tests/observation_gx.py).

**Six-button update (D-2):** Interior maps now show individual contents,
alarm and power connections, and patrol routes. Matt can inspect only
accessible objects he knows about. The map omits links to unknown objects,
including their contribution to the connection count. Lines use an
eight-pixel grid. Guard and burglar pins keep their position within each
tile. See the [map comparisons](tests/desktop/README.md#interior-maps).

**Three-button baseline:**

- **Beobachten** follows the original schedules. SDL's timed bubbles become
  a three-entry log that waits for input. A advances, B requests a stop,
  C completes the watch. The first search can still run to a scheduled
  event before stopping. In SDL a later patrol can override an earlier
  stop request during that search; the pad remembers B through the search.
  The cartridge generates its own suspicion draws.
- **Besichtigen** adds a shortcut: one hour buys 128 knowledge and 5 points
  of building suspicion (`Strike`), capped at 255. One visit can qualify
  a fresh target for planning. It shows the full map, as does the free
  title atlas. Buckingham Palace refuses observation and needs the plans
  from Downing Street. Tower travel is charged separately.
- **Umsehen** inside an open target costs 19 minutes and gives no knowledge.
  The map reveals `floor(object count × knowledge / 255)` entries including
  scenery. Only accessible revealed objects can be selected. The cartridge
  stops at the last known entry; SDL's cursor can reach one beyond it.
- SDL can present each object's contents, draw alarm/power connections and
  trace guard routes. The cartridge shows flags and a short detail such as
  the first loot link, stairs or a clock period. Guard counts and starting
  pins replace the route drawing. Guards still follow patrols during a job.
  The survey also marks entrances, alarms and valuables and can display
  microphone limits.

Sources: [desktop search](../src/scenes/invest.c), [interior](../src/scenes/inside.c),
[guard drawing](../src/planing/guards.c), [observation](src/observation_ui.c),
[maps](src/investigate.c) and [access rules](src/campaign.c).

## Planning and carrying out a burglary

One tick is **⅓ second** in both games. A normal step moves two pixels.
Changing the displayed burglar can affect collision and alarm checks for
other floors in both versions.

| Feature | Difference from desktop |
|---|---|
| Editing | The pad records steps directly. A takes the suggested action; C+A cycles usable tools or loot on that target. The game chooses among nearby objects in a fixed order. Close takes the first reachable open object. SDL has separate verbs and object lists, so overlapping targets may require a different approach on the pad. |
| Review and correction | B removes one step or action; C offers track switching and clearing. Editing rebuilds the preview from recorded tracks. There is no separate desktop notebook, plan review/seek menu or prompt to save a changed plan. B on an empty editable track can discard the whole crew plan. |
| Capacity | SDL budgets 25 KiB for linked actions. Editable tracks share **8,064 bytes** of compact records, with runs of steps combined. The byte counts don't translate directly to equivalent plan lengths. Guard and mandatory partner tracks live separately in ROM. |
| Timing and radio | SDL lets you dial a wait in whole seconds. The pad offers ⅓, 1, 5, 10, 30, 60 or 180 seconds; combine them for other durations. Planned signals and waits are distinct from the five live morale messages. With a radio, Up pauses playback to call the team or an individual. |
| Playback | Start runs the plan directly. A changes the followed burglar, including fixed partners. Hold C to request 32×. Busy scenes can run slower; the display can combine several steps while simulation still processes each tick. B abandons a live attempt and returns to editing, discarding live calls and their consequences. |
| Finishing | For an ordinary job, finishing away from the car or without loot reopens editing. SDL can force emergency escape for an unfinished plan or consume a job on an empty escape. In the full campaign kiosk, a nonblank plan ending at the car can spend the job even empty. Two blank tracks do not. Tower and Starford resolve separately. |
| Flight and failure | Start pauses for confirmation; A commits emergency flight. Low mood can force flight, and police can catch the crew. Once resolved, those outcomes can end a career. The kiosk has extra retry protection. |

### Simulation differences that can affect the result

**Six-button update (D-3):** Live work now rolls for danger and duration.
The recorded time is a minimum, so a discount alone cannot shorten a
matching plan. Injuries and fights change health and fatigue during the
job. The campaign keeps each person's learned abilities; health and
panic reset between jobs. See the [controlled SDL traces](tests/desktop/d3.md)
and [V5 passwords](PASSWORDS.md).

**Six-button update (D-4):** The planner shows the contact area for
each moving light. Red and gold squares can leave photo evidence.
Dashed white squares mark lights with no contact area in Profi. The
game samples each burglar once a second before movement, including
anyone who finished a track. Power switches stop the connected lights;
masks reduce the photo evidence. See [the two dark-floor tests](tests/desktop/README.md#moving-spotlights).

**Three-button baseline:**

- **Randomness.** SDL draws from the running game's random sequence. The
  cartridge seeds missions from day, minute and building, with separate
  lookout and fatigue sequences. Planning suppresses mission draws. Visits,
  observations and dealers also use local sequences. Identical clock and
  setup can repeat outcomes. Patrols, intercepted calls, false warnings,
  morale, police searches and prices can diverge from SDL.
- **Work and injury.** Tool choice, knowledge, skill and noise matter.
  The tool screen still lists injury risk (`Verletzungsgefahr`).
  Playback recomputes a deterministic minimum duration. It omits SDL's
  additional random `tcGuyUsesToolInPlayer` adjustment and `tcGetDanger`
  injury roll. A failed fight can alert a guard and stop the burglar, but
  doesn't apply SDL's health loss. Exhaustion and forced rest exist; the
  condition used for fatigue stays fixed for the job.
- **Warnings.** Simultaneous events are evaluated from tick snapshots.
  With multiple simultaneous senders the first in slot order is used for
  interception timing. The display prioritizes a lookout over exhaustion
  and shows one speaker at a time. Much of SDL's per-action commentary is
  condensed into status text, time, mood and alarm indicators.
- **Moving spotlights are missing.** SDL loads `.SPO` paths, switches
  lights with their controllers and tests contact in darkness. Contact can
  add photo evidence and amplify other traces. The cartridge has a field
  for contacts in the police calculation, but missions never populate it.
  A mask therefore can't reduce spotlight photos in normal play. Guards,
  microphones, wired objects, clocks and power alarms remain separate risks.
- **Seniorenheim.** The baseline lacked the timed `tcKarateOpa`
  interruption. D-5 restores it: see the [extended replay](#measured-differences)
  and [current comparison](tests/desktop/README.md#seniorenheim-interruption).

The 12 nonempty `.SPO` files declare **115 spotlights**. These are counts
from the [source data](../gamedata/DATA/), not counts of contacts on a route.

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
[crew](src/crew.c), [lookouts](src/lookout.c) and [building conversion](../tools/genesis/convert_buildings.py).

## Escape, police and long-term progression

- **Car capacity.** SDL can prompt for loot to leave behind. The cartridge
  preserves old holdings, prioritizes the document and then takes the most
  valuable remaining items that fit. This difference is **unreachable with
  normal Profi data**: volume is counted once per distinct loot ID. All 49
  total 536,614 units; even the smallest car holds 900,000.
- **Chase and inquiry.** The cartridge calculates the chase from speeds
  and the final gap, avoiding SDL's possible signed overflow on a quiet job.
  It summarizes the outcome instead of presenting the pursuit, seven traces
  per burglar, questioning and car search step by step. A normal report
  shows duration, loot, suspicion against Matt and whether the car was
  seized. The kiosk shows both recognition scores, Fiat suspicion and share.
- **Police memory.** SDL writes recognition back to each person and updates
  the car's suspicion. The cartridge calculates both for the report but
  starts subsequent ordinary missions with the ROM values. Reusing the
  same car or crew won't accumulate that history. Confiscation and removal
  of fugitives or prisoners from London do persist.
- **Training and relationships.** SDL records actual tool use and develops
  individual abilities. The cartridge adjusts aggregate capability for
  shares after the kiosk. Later jobs reload base skills, health and panic,
  with specific final-job overrides. Panic changes used during questioning
  don't become permanent. Sympathy, Matt's popularity, job offers, crew
  availability and dealer relationships can still change. **Sympathy**
  (`Known`) is distinct from **police recognition** (`KnownToPolice`).

Sources: [desktop evidence and chase](../src/scenes/evidence.c),
[learning](../src/data/dataappl.c), [mission preparation and loot](src/mission.c),
[police report](src/police.c), [campaign settlement](src/campaign.c)
and [capacity check](SCRATCHPAD.md#escape-car-capacity--2026-12-22).

## Story progression and endings

- The cartridge uses converted scene conditions and scripted handlers.
  Following a job it can run several linked scenes in succession or offer
  **Reise fortsetzen**. A short Lisson Grove visit can enter Sabien's flat
  when eligible; the walking route keeps the two stops separate. Different
  clocks, encounters and visit histories can change which events you see.
- **Marx's bones:** the special £2,000 hotel sale appears unreachable in
  normal cartridge play. SDL lets Matt meet Luthmilla Nervesaw in conversation.
  On the cartridge she moves to London after job one, but her `TalkBits`
  value of 4 excludes her from recruitment. No scripted introduction sets
  the required acquaintance flag. The [campaign test](tests/campaign.c)
  sets that flag directly to exercise the sale. This finding comes from
  the source and converted person record.
- **Downing Street:** the hotel still exchanges the document for full
  Palace knowledge and 5 suspicion. The cartridge shows Matt's message
  and skips SDL's automatic building information screen. Similarly, the
  disguised police visit shows a Tower backdrop in place of its dossier.
- **Walrus:** the raid still depends on Matt's badge. At the birthday
  party the cartridge draws from eligible acquaintances in person ID order
  and shows their greetings. SDL uses the acquaintance list order, moves
  the guests to the pub and displays a party overlay.
- After the ninth job, the cartridge follows prescribed stops through Holland
  Street, the Jaguar and, where applicable, Sabien. SDL leaves travel and
  waiting to the player during flight. The first Southampton stay offers
  walking, sleeping or fishing in 180–299 minute steps; SDL also offers
  Information during this wait.
- The Tower menu adds passwords, roster and quick inspection alongside
  timed observation. Both visits charge two journeys of 560–829 minutes
  each. The quick survey adds an hour. Starford starts fully known and
  viewing it is free. The information browser is available at both jobs.
- The Crown is optional and changes the briefing. Starford still uses three
  mandatory partner tracks, with Matt's plan editable. The final jobs bypass
  ordinary London inquiries as in SDL. Solo and Sabien victories have distinct
  narration, a shared last picture and scrolling credits. The pad can advance
  or skip the epilogue and speed up or leave the credits. Prison, deadlock,
  monastery, Dart and family outcomes use shorter dialogue/return paths.

Sources: [desktop story](../src/story/story.c), [meeting people](../src/dialog/dialog.c),
[contact flags](src/market.h), [recruitment](src/agency.c), [scene handling](src/narrative.c),
[chapters](src/chapters.c), [later dialogue](src/followup.c),
[final conditions](src/campaign.c) and [credits](src/ending.c).

## Picture, text and sound

| Area | Cartridge presentation |
|---|---|
| Screen | The desktop's 320×200 indexed presentation becomes a 320×224 tile display. Main 320×140 pictures retain their width. Each 8×8 tile uses one of four 16-entry palettes with three bits per color component. Expect different shading, transparency edges, padding and fades. Large changes can take several frames. |
| London | Some interiors reuse exterior art. All 38 animated street locations have converted insets (207 poses). Twelve scenes merge 400 similar static tiles in total to fit the display budget. Matching converted inset pixels doesn't establish an identical background or random animation sequence. |
| Burglary | The full planner uses a scrolling map and colored pins for burglars, guards, bags and targets in place of the desktop character animations. Art snaps to tile boundaries; markers and collision tests retain finer coordinates. The zoomed kiosk has separate enlarged art and a moving Matt sprite. |
| Text | German text is reflowed into fixed pages, portrait panels and controller prompts. Labels and names can be shortened, and some glyphs change, e.g. `ß` to `ss`. The portrait converter uses Neil's available cell for picture 74 because the listed row lies outside `FACES2`. |
| Intro and illustrations | Five ANIM reels become precomputed tile and map updates, with a skip hint. Story pictures are shown with dialogue: the Walrus kiss accompanies Matt's narration instead of a separate timed pause. The Jaguar explosion has a sound cue without the timed animation. |
| Speech | The source contains 148 mono 16-bit, 22,050 Hz WAVs, including unused files. Only `INTRO_02`–`INTRO_23` and `ST_30_OLD` are packed: **23 clips, 98.386 seconds**, unsigned 8-bit PCM at 14,700 Hz. `INTRO_11` plays continuously across the later markers. Victoria narration continues across text pages and stops on leaving. The desktop itself has no Briggs voice recordings. |
| Music | All 31 `.BK` scores are converted from the desktop HSC/OPL arrangement to six YM2612 FM parts with different instrument patches and PSG percussion. One loop of each score gives 25,648 mapped attacks and **3,390 omitted**. Detuning and pitch slides are supported. TITLE first sounds at tick 8 and loops after 2,217 **music** ticks at about 18.2 Hz. |
| Cue selection | SDL periodically picks one of three street tracks at random. The cartridge fixes Victoria to `STREET3`, defaults ordinary streets to `STREET1` and assigns special locations their own cues. `STREET2` is converted but unused by this selector. Planning plays `HOTEL`; ordinary crew replay changes `BRUCH1` to `BRUCH2` just past 20% of the longest track. Starford uses `FINAL`. The `OK`/`FAILED` result music is used at the kiosk; later ordinary jobs go straight to the report or ending. |
| Effects | Six intro bell triggers use a separate 11,025 Hz sample. Eleven 6 kHz cues are cut from the VOC library. The kiosk adds tool, door, till and loot sounds made from other recordings. Taxi and room entry trigger taxi and ring sounds; SDL randomizes the taxi sound and ties ringing to calls. No `DARTH`, `BIRTHD1`, `BIRTHD2` or random `WC` sample. |
| Mixing | Speech lowers the music. DAC playback temporarily masks the sixth FM part (echo); the score continues. One effect can replace another, especially during fast playback. Emulator measurements show small regional drift and sidebands during transfers. Console listening remains outstanding. |

Several **scripted picture changes** also disappear even though the dialogue
survives. In the [desktop story](../src/story/story.c) the third job cuts
to the newspaper (166), Gludo's office scene changes pictures twice (162
and 153), and the ninth job briefly overlays cracks (174) before the call.
The [cartridge scripts](src/narrative.c) and [later scenes](src/followup.c)
omit those transitions. The beautiful morning, dream and rainy evening
advance the clock without SDL's `Sleep` animation.

Sources: [art](../tools/genesis/convert_art.py), [streets](../tools/genesis/convert_streets.py),
[portraits](../tools/genesis/convert_portraits.py), [intro](src/intro.c),
[desktop cues](../src/gameplay/gp_app.c), [cartridge cues](src/streets.c),
[music](../tools/genesis/convert_music.py), [FM driver](src/audio.c),
[effects](../tools/genesis/convert_effects.py), [speech](../tools/genesis/convert_voice.py)
and [audio measurements](SCRATCHPAD.md#intro-and-victoria-station-pcm--2026-12-23).

## Measured differences

| Same recorded plan, different result | German Profi SDL | Baseline Genesis Plus GX, 60 Hz |
|---|---|---|
| Seniorenheim, append a three-minute wait to Matt's normal return | At tick **600** (200 s), `tcKarateOpa` shows picture 217 and `PLAYER_ACTION_1` forces emergency flight (`0x20`). Matt waits 216 ticks. | The wait runs all 540 ticks. Standard escape (`0x80`) at **924** (308 s). Both games keep £311 and the same final positions. The usual 384-tick route ends too early to show this difference. |
| Tower without the Crown | With glibc `srand(1)`, Matt gives a false `PLAYER_WATCHDOG` warning at **1718**. It adds 63 seconds to the deviation score, affecting morale. | No warning on this route. Both escape quietly at **2120**. The deviation isn't an extra 63 seconds of elapsed time. The cartridge can issue warnings on other plans. |

For the first case, follow [job four](tests/longplay.py), then after Matt's
last step use **C, Down, Left twice, A** from the default wait selection
before **Start, Start, A**. The [desktop player probe](tests/desktop/play.c) now calls
`tcBurglary` directly. D-5 matches the 600-tick interruption and 384-tick
standard escape at both refresh rates. For the second, the
[lookout trace](tests/desktop/README.md#measured-route) also shows how to
reproduce the SDL warning by supplying its random draws to the host code.

## Verification and limits

- **Current image:** SHA-256
  `a900a88ba9c41131be2ee5863d36b3e210668477e4c1d8872dccca51b9dc51d6`.
  [Validation log](SCRATCHPAD.md#cartridge-validation--2026-12-23).
  Earlier scratchpad entries refer to different builds, including SRAM
  prototypes and a superseded 145-recording speech experiment.
- **Rechecked for this comparison:** GX opening, choices, kiosk, sale,
  password and Tante Emma at 50/60 Hz; fresh 60 Hz main and Crown captures;
  isolated SDL replays of the nine main scenes and the Crown variant, plus
  the extended Seniorenheim case. The standard routes matched the checked
  interactions, times, positions, loot and escape results. SDL used seed 1
  for the main route and 3 for the Crown (£850,000 at 4890, escape at 5604).
  GX continued the main campaign through Starford, credits and title.
- **Audio rechecked:** [music test](tests/music.py) compares openings and
  loops with the desktop player and host-compiled cartridge driver at both
  rates. [Voice test](tests/voice_codec.py) checks the linked PCM against
  the WAVs. Neither measures perceived sound quality on a console.
- **Other recorded checks:** [desktop comparisons](tests/desktop/README.md)
  cover kiosk variants, navigation, animation, equipment and observation.
  Some supply stock, access or identical random draws. The desktop burglary
  probe starts each scene separately; it doesn't replay prior training,
  later investigations or a whole SDL campaign. The [SDL panel diagnostic](sdl/README.md)
  runs cartridge logic and is a separate test.
- Untested combinations of actions, all possible event orders and every
  individual text or pixel difference remain outside this inventory.
  [Physical console checks](HARDWARE.md) are still pending.
