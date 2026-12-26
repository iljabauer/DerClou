# Der Clou! — cartridge verification

Use the patched `build/genesis/DerClou.bin`. Test both a 50 Hz and a 60 Hz
console. Emulator results are recorded in [SCRATCHPAD.md](SCRATCHPAD.md);
no console run has been recorded yet.

## Before flashing

On Linux with glibc, use `python3 -B genesis/tests/validate.py` from the
repository root. This rebuilds the ROM and requires the [desktop development
libraries](tests/desktop/README.md), `sdl2-config`, and local libretro cores at
`build/genesis/test/genesis_plus_gx_libretro.so` and
`build/genesis/blastem/src/blastem_libretro.so` ([build instructions](tests/blastem.py)).
Use `-j 1` for sequential tests. The printed log directory contains the
individual reports and, on success, `SHA256SUMS` for the ROM, symbols and
cores. Check the image on the flash cartridge against the ROM hash.

For the campaign, use the [measured route](tests/desktop/README.md#measured-route)
and [earned passwords](tests/reference/checkpoints.json). The `gx` and
`sabien-gx` lists are in capture order. For the unobserved Tower use the
first `phase: 3` entry (344 or 358 characters); solo also has a later
full watch. The last entry is Starford. Use just the `code` value. After each cold
boot compare the code shown with C, including the final page. Repeat on
the other region. Record mismatches separately from the shorter synthetic
checkpoints below. For both endings, check the 17 calls, the escape at
tick 6090, the different first two narration pages, the shared final page,
credits and return to the title.

## E2 — Pictures and timed stills

Run these independent checks on each console with a six-button pad in
port 1. Release Mode before power-on. Skip the intro with Start. At the
title press C, move with the D-pad, enter each character with A, correct
with B and submit with Start. At the hotel menu press C to check the code and
A to close it. Begin each route on the first row. Use a fresh boot for
each code. U/D/L/R are directions, S is Start, and a number repeats the
preceding press. Release between taps and let each page finish drawing.

### Story checkpoints

The numbered and BD passwords are synthetic hotel saves with competing
events marked as seen. They isolate scenes without editing console RAM.
To regenerate them after `python3 -B genesis/tests/check.py`, run
`build/genesis/check-story --pictures` and `build/genesis/check-story --hotel`
(birthday, BD). See [stills_ui.py](tests/stills_ui.py) and
[story_ui.py](tests/story_ui.py). Enter only the grouped characters,
including continuation lines. Omit the two-character labels and spaces.
PK is the [Pink Villa checkpoint](tests/desktop/seniorenheim.py); RG is a
hotel save with the passenger's ring.

```text
68 G2AJ WEAA AACE AABA AFAA AAAA AAAA ASJF AWAF LUXL FLXA SCAA AECS AAAA AAAA
   AAAA AAAA BUAK JAAA GJAA AAAS DUEJ 4VNG HTKW 8CWS BL2A YECH TV2N LJP6 ASQ
84 HJAJ S3AE AAAA CEAA BAAF AAAA AAAA AAAS JFAW AFKF LWLX LBAE AAAJ FAAA AAAA
   AAAA AAAA AADE AUSA AANS AAAA BAHE JTXG 2NRC VK6F KAC2 SJ8G RBTK BZSW F
87 HJAJ S3AE AAAA CEAA BAAF AAAA AAAA AAAS JFAW AFLT LWLX LBAE AAAJ FAAA AAAA
   AAAA AAAA AADE AUSA AANS AAAA BAHE JTXG 2NRC VK6F KAC2 SJ8G RBTK BZSU W
90 HJAJ S3AE AAAA CEAA BAAF AAAA AAAA AAAS JFAW AFLU WWLX LBAE AAAJ FAAA AAAA
   AAAA AAAA AADE AUSA AANS AAAA BAHE JTXG 2NRC VK6F KAC2 SJ8G RBTK BZSC S
95 HSAA AB9A SAAA AJSA AEAA WAAA AAAA AAAC BAWC SAXL LXJL XJEA SAAB AWAA AAAA
   AAAA AAAA AAAN SCLA AABU AAAA AEA6 TCGW 5BT6 LPHS XEAM CBD2 36GF EG8A CZ
79 HSAA AR9T SAAA AJSA AEAA WAAA AAAA AAAC BAWC SAXL LXJX LWCA JAAA SLAA AAAA
   AAAA AAAA AAAG JBFA AAA3 AAAA ACAQ JTDL PS28 FGV2 LUAF TAT6 N8DC UDRA WS
BD RSAA AD9A SAAA AJSA AEAA WAAA AAAA AAAC BAWC SAXL LXJX ABAE AAAJ FAAA AAAA
   AAAA AAAA AAU2 AUSA AANS ADAA BZEJ TWGA AAWR ACV2 NANA GEFD 2AAB T2WS 52AA
   AAAA AFVV MBRM DN
PK G2AK AGY7 TSD5 FAKA APQ2 V2AA 2EBA AAAA AF6A ALRA AF6Y ABJA ABAA AAAA SAAA
   AWBM B4KL J4D6 A7RS LKQA JJSC JAWE A98L 8EGQ UCF2 YPBN KMC4 5B9U CPHA E2DX
   FC54 XEE3 3GNP PCJL BW49 KE6H S34
RG GAEG VHX5 JJJU YAES ASPN 3E48 AAFV PE5W 6E7M HPHT LPQE ABEZ JDME ABAA BTEA
   WALC GFKC CXTB NJSL UBUZ JQGJ 88KA U7KK 7NXG 2XPL 2KD4 67EV SPH
```

### Time the visible pictures

After each lead-in below, tap **A once more**, release and wait. Time
from the first visible still with the text area clear until the next pose,
restored background or dialogue. Record synchronized video and audio if
possible. The targets are nominal seconds in either region. Allow for a
partial first frame and a few frames of panel loading at the end. Sleep
uses ten 60 Hz ticks per game minute; the times below depend on these saves.

| Code | Lead-in | Picture and sound | Seconds |
|---|---|---|---:|
| 84 | `DADAA` | Morning: feet and Zzz over the window, hotel music | 41 |
| 87 | `DADAA` | Dream: same sleep picture and music | 67⅓ |
| 95 | `DADA6` | Rain: same sleep picture and music | 107⅓ |
| 90 | `DAADAAUA4` | Walrus: Sabien kisses Matt, Sabien's theme | 3 |
| 79 | `A3` | Suitcase: **CRACKS** over the hotel room, hotel music | 2½ |

Check that the hotel or Walrus background returns cleanly. Listen for
dropouts, clicks or another arrival ring on restoration. Dialogue is
text-only. On a repeat, hold the triggering A for one second: the picture
must stay. Release, tap C during the still and check it stays. A fresh A,
B or Start should end the wait. C can shorten the surrounding dialogue.

**Continue 79 after the suitcase.** Press `A8` to Holland Street, then
`DA DA UA` for the taxi, Cars & Vans and parking. After Matt's narration
press A. Expect the yellow Jaguar for 2½ s, explosion for 3⅓ s, then
fire for 4⅓ s. The last two pictures sit higher and farther right; part
of the first car remains visible. Listen for the Cars & Vans score and
**one blast at the first flash**. The burning car stays behind the next
line. Check for no second blast there. On a repeat, skip the suitcase
with Start and follow the same route. During the initial Jaguar picture
press B: expect one blast and a direct cut to the burning pose. Skipping
after the flash must not replay it.

At the line after the fire press `A`, then `DA UA A C` to take the taxi
to Lisson Grove and shorten the confession. Check that the choice stays
open. `DAA` selects **Gut, dann gebe ich meinen Beruf auf.** and shows
the family. A adds **THE END**. Wait at least two seconds; only a fresh
advance should dismiss the card. Press A and check the title.

### Picture changes and restoration

- **68:** Tap A seven times, pausing on each page. At Victoria Station a
  newspaper reader appears in the centre on the first six pages. The
  seventh restores the station. The original picture record is empty;
  the cartridge uses the supplied newspaper art at an inferred position.
- **BD:** `DADAAA` opens the Buckingham Palace file, `B ADAAD3AC` the
  Tower file. `B UA` reaches the Walrus. Check **HAPPY BIRTHDAY** behind
  Justin White, Eric Pooly, Ben Riggley and Matt. Listen for applause at
  the banner and a cork after the guests. Advance with A after each;
  the banner should disappear. `ADADAAABB` returns to title.
- **RG:** `U2AUA2` selects **Der Ring des Abtes**. A shows the jewellery
  inset and £320 value. B should restore the room without a border or tint.
- **B6** (£110 at 15:01, code under [Six-button route](#six-button-route)):
  `DA ADA4 D4A A` enters Tante Emma. Expect a blank plan at knowledge 0.
  `DAB` opens **Umsehen** and returns. `UA UA A12 B A C5 DA` leaves,
  observes, waits and re-enters. Check partial walls at 130 knowledge.
  Repeat `DAB`: the same walls should return. In step 18 also check the
  repair and paint pictures over the Fiat. A after painting clears the
  worker and leaves the blue car. Watch for tile seams and palette changes.
  Check that the intro and Baker Street (steps 1 and 14) still animate.

### Escape pictures at the Seniorenheim

From **PK**, use `DA ZA D6A` to call Justin. A clears Ben's busy message;
`ZA D6A A5B BU` hires her and returns. `DAADA U6A UA` starts observation.
Press C, wait for the full watch, then `AA UA R4UA AABU` to return home.
`A R2 S` opens **Organisation**. Check the grey room, then `A4 S` to
start planning. Use `CA R18 CA` for Justin. For Matt enter
`R105 UA R5 U9 L15 U34 L6 D2 A2 R21 D31 L15 D9 L58`. Check 02:07 and £311.

1. Press Start twice, A to commit. At 02:08 expect the central **VROM**
   picture (211) alone for 2 s, then **Fahndung** with £311. Time escape
   pictures separately from playback, including in the kiosk timing test.
2. Reload PK and repeat, adding `CDL2A` before review. Hold C during
   playback. At 03:20 check
   [the interruption](#seniorenheim-interruption). B replaces the left
   Karate-Opa (217) with runners (213). After 1⅓ s add feet on the right
   (215); after another 1⅓ s add 211 in the middle for 2 s. The earlier
   runners and feet remain. Expect 80/80/120 frames at 60 Hz or 67/67/100
   at 50 Hz. Holding C must not shorten these waits. Listen for audio
   gaps, check for missing sprite strips and verify all pictures clear
   before the £311 report.

These routes sample the art and successful building escapes. They do
not cover every picture or the surrounded and failed escape variants.
Record console observations separately from emulator frame counts.

## Planner spotlights

Use the two unmasked synthetic passwords from `build/genesis/check-spots --trace`
(`case 509106 0` and `case 509102 0` respectively). Release each button
before the next press. S means Start, digits repeat
the preceding press. Wait for previews to finish after actions.

* Tate: `ALSA4S`, then `L44D7LDLD2L14`. Check the moving red/gold
  square under Matt at 23 seconds. `CDRA` adds a wait. The square should
  move left without leaving pixels on the panel. Undo with B and wait for
  the preview to finish. Use `CDLZUA` for the six-tick test wait. Press
  Start to review, then Start and A to commit. Check the same movement
  in playback. At tick 77 wait through the emergency escape pictures
  before checking the report.
* Madame Tussaud: `AL2SA4S`, then `R6U3RUR11U37A`. Check six red
  outlines. Use A to cut the power, then A to restore it. Check the
  stationary lights disappear and return, and the moving one changes
  position. The red boundary includes the last dangerous pin coordinate.
* Tower: use [Southampton](tests/crown.py). The dashed white squares
  carry no photo risk in Profi. Check the small one near the left guard
  steps upward after six seconds. Watch for missing pieces, flicker,
  displaced pins and remnants after changing floor. After leaving the
  planner, use the title atlas in step 5 to recheck the X/Y overlays.

## Seniorenheim interruption

Use the Pink Villa password and route in [the Seniorenheim test](tests/desktop/seniorenheim.py).
Finish the watch, plan the job and return Matt to the car. Play once
without a wait. At 02:08 (tick 384) the pins should clear and a picture
should appear in the centre for two seconds. Check £311 on the report.
Restore the password and repeat, adding **C, Down, Left twice, A** before
review. Confirm and hold C. At 03:20 (tick 600) check the picture on the
left, Matt's warning about the Karate-Opa and the absence of actor pins.
Keep C held: the message should stay up. Release C and tap B once.
Runners replace the warning picture. After 1⅓ seconds, feet appear on
the right. After another 1⅓ seconds, the centre picture joins them for
two seconds. Button presses cannot shorten these waits.
Check £311 and the return to London. Save and cold-load at the hotel.

## Six-button route

Cold boot once with a three-button controller in port 1. Expect the
German request for a six-button pad on Anschluss 1. A, B and Start
must leave the message visible. Power off, connect a six-button pad
and release Mode before switching on. Use that pad for all steps below.
In short input sequences, U/D/L/R are directions, S means Start and a
number repeats the preceding button. Release between taps and wait for
each screen to finish drawing. **Hotelzimmer** shows the clock; C here
waits an hour. B opens the hotel menu, which shows the balance and lets
you view a password with C. To check a hotel time, read the clock before
pressing B or choose **London erkunden** and check it in the room. When
you return with B, the cursor stays on **London erkunden**. Press Up
to return to the first row before continuing a sequence from there.

For steps 7, 9, 13, 14, 16, 17 and 18 use this earlier B6 checkpoint
(£110 at 15:01):
`GJAH CH5H BRFA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA KZBJ 5WV6 NK8A EBKF 2ALU AFRC BPY5 VUSX 3GKS E4EK BPNQ L6TV 4XGH RPVL TM2G SDKQ GUK2 RAYJ`.

1. Use unbanked ROM mode with backup RAM disabled. Check cold
   boot, bells, title music, German text and both neo Software notice lines.
   Listen for six bells, then music. Read the captions in the last three
   reels, including the short reactions and the three-part handkerchief
   exchange. Replay and skip with Start. Check overscan. Listen for
   the kick and arpeggio as **TITLE** opens. Leave the menu idle and
   compare the opening and first repeat (about 2:02 from the music
   start) with the desktop recording. See the [score notes](tests/MUSIC.md).
2. Verify Left and Right do nothing on either title option. Down and A
   should replay the intro. Start a game, take the Goldberg route in
   step 4 and refuse Briggs. Check the whisky picture, then take the
   first reply at the monastery to return to the title. Start again and
   follow step 4 through hiring Justin, buying the crowbar and starting
   the plan.
   Record Matt's [register route](tests/desktop/README.md#kiosk-editor-and-playback):
   Right ×23, Up ×5, A, Up ×32, Right ×5, A, A, Left ×5, Down ×37, Left ×23.
   Check for £190 at 01:11. Press B to undo the last step. Wait for
   **Vorschau ...** to clear before pressing Left to put it back.
   Press C, A to select Justin, then C, A to return to Matt.
   Check the pins and both tracks.
3. Switch to Justin with `CA`. Enter `CDL3ZU11RA` for a 214-tick wait.
   Hold Start for a second. Expect **Vorschau** at zero. Release, then
   `AY2` shows Matt's 45-tick crowbar action. Press Z, then X three
   times, letting the floor settle after each press. Expect £190 at
   tick 149, £0 one tick left and £190 one tick right. Press B to
   return to Justin and B again to undo only the wait. Switch to Matt.
   Press Start twice. Check the 18 days, 20 hours and 33 minutes charge.
   B cancels to review. Press Start, then A. Hold C, release it while
   opening the door and press B. Check normal speed and continued playback.
   Press Start to pause for flight, then B to resume. On a separate run
   time normal playback from the confirming A until the pins clear:
   about 72 seconds in either region (215 ticks). The centre escape
   picture stays up for another two seconds, even at 32×.
   Wait for the report. Expect £190, 71 seconds and a successful escape.
   Check that review and cancellation leave the music alone. Listen
   for **BRUCH1** on commitment and **BRUCH2** at tick 43 (about 00:14
   at normal speed). The crowbar, door, till and loot should be silent.
   After the escape picture, listen for one **FLUCHT** car sample over
   **OK**. Leave the report open: the music should change to **FAHNDUNG**
   after five seconds while the sample finishes. On a repeat, advance
   early with A to bring the change forward.
   Power off and play through to the kiosk again.
   Expect an empty plan.
4. Take the [Goldberg route](tests/desktop/README.md#victoria-station-and-briggs).
   At Victoria, read all five pages, wait on a page and backtrack.
   Check for music gaps during page turns and text clipping on the TV.
   Walk to Holland Street, then the hotel. Choose the reservation and
   Mark Goldberg. After the call, walk back to Holland and enter Fat Man's.
   At Briggs's question, highlight refusal, press B and read the last
   line again. Accept. Press B and verify the answer stands. Read both
   records and Matt's comment. Walk back through Holland and reception
   to your room. Pause on the letter for three knocks. After the credits
   check 12:02. From the room
   press `A U2A YD2A2DA4B` to hire Justin at Fat Man's. Take the taxi,
   buy a crowbar from Mary and go home (`ADA4R AD2A DA D3A2B UA DA D2A3B`).
   Press C at the hotel and copy the 117-character V7 code. Expect £12 at 14:23:
   `QAGT GDHE SFAB AAES DNBK ATA4 KUUP RAAD KYUP 4QCW 46JA APRS GGJA PASL KQAB LJSX 6JMC EGRQ BKBH JKPX FPFN UFEX 3JKB RDCK T332 W36A AAA3 QWVY AUYU Z`.
   Power off, restore at the title with C, then use `A2 DAAB` to select
   Justin and cancel. Use `DA` to check 21:46, then `BC` to check the
   changed code ending in `AUYX B`.
   Restore the original 14:23 checkpoint. `A2 DAAS` confirms Justin
   with the sole Fiat. Record step 2's route with Justin's track empty.
   Press Start twice, then A to commit.
   If accelerating, release C during the escape picture. At **Fahndung**
   check 71 seconds, £190 unsold and Matt 62%. Tap C to open the details.
   Page right through pursuit, suspicion 26/0, questioning and the Fiat
   search (three hours, car retained, suspicion 255). Check wraparound.
   Press B to return to the same summary. A continues; Start skips the
   first-job speech and Start again skips the call (`ASS`). Listen
   for the incoming ring as Briggs calls. Check 17:47.
   The hotel menu hides the clock. Save with C before entering the room.
   Use Right and Left to check both pages
   (164 characters, page two starts `JHUQ`); A closes the display.
   Press `DA` from the first hotel row to check 17:47 in the room, then
   `AS` to reach his question. Try C and Start separately: neither should
   answer. `BS` replays the approach and stops at the same question.
   On one run confirm the first reply with A. Read Gludo's response,
   prison and monastery with A through to the title.
   Restore, press `DAAS`, then `DAA` to deny. Use `D3ADADA` at
   Maloya, check the £190 offer and £117 share, then `A2 BUAAAB` to
   sell and return at 19:08. Press C in the hotel menu.
   Copy both pages of the V7 code (150 characters, page two starts `LZLK`):
   `QJAG ELT5 BWFA KAAN SD2A AYAW SJSP E2W3 MGZS ACE5 KG7H BJFJ KLPQ EAK2 9BAK 8AGS JFEZ AAX6 JFZJ MDFX ZEQY 5U28 W3XE LPJY 4N6E 7RZX LFAX WEPF A4KH B6BA BZD2 WD3H RECA DJF5 9UBX LZLK 5AKM WY`.
   Press A to close. Move the hotel cursor; check for flashes or repeated
   ringing. Power off. On a cold boot press C at the title, select characters
   with the D-pad and enter with A. Add a wrong final character and press Start;
   expect an error. B deletes it. Correct it and press Start. Verify £129,
   one burglary and the same password. Open **Information** and check
   Matt's locks at 55 under **Allgemeines** (page 3) and Justin's driving
   at 121 under **Bekannte** (page 2 of her file). Check the crowbar and
   Fiat under **Eigene Werkzeuge** and **Eigene Autos**. Restore the
   19:08 code again after using Information, which costs a minute.
   Hire Justin by telephone (`DA ZA D6A A5B`). Check the room returns
   at 19:12. Press `BU` for the first hotel row, then take the taxi
   (`DA ADA D4A`). At Tante Emma press `UA` for **Beobachten**, C to
   finish, then `AA` and `UA R2UA AABU` to return home at 22:58 the
   next day. Choose the Fiat and Justin (`A6S`).
   Enter `R3 CACDA CX`. Back at the hotel menu (06:21), press C to copy
   the 156-character code ending in `KHNB FN8J`. Close with A and reopen
   the draft with `AAS`:
   Justin should have a one-second wait and Matt three steps right.
   Cancel discard with `CYB`, then leave with X. Reopen with `AAS`
   and confirm discard with `CYA`. Use `A6S` and verify both tracks
   are empty. Cold-load the code copied after `CX` on the other console.
   `A6S` should still show empty tracks.
   Restore the 19:08 Maloya code. Repeat the hire and watch through `A6S`.
   For [Tante Emma](tests/cartridge.py), use `CA CDR3A CA` to give Justin
   a 30-second wait and switch back to Matt. Record
   `R19 U4 A U2 R10 U9 A2 D L10 D14 L19`. Check £128 and **Am Auto** at
   00:57. Press Start twice, then A. Hold C to accelerate. Release and
   hold C again if a warning stops fast playback.
   Release C when the centre picture appears (tick 173). Wait two seconds
   for the report. Press C again and page right to check recognition
   26 → 23 and 0 → 6, the four-hour search and Fiat seizure. B returns
   to the summary. Press A seven times through the dialogue. At 01:04
   save both pages (174 characters, page two starts `ACGF`), power off and
   check the missing car, £129 and £128 unsold after restoring.
   Separately load `CJAE 8BG5 6EBH 2ASF EZAA KT` from V1. Check £129,
   the crowbar and Fiat, and an 86-character V3 code with legacy history.
5. From the title press **C → A ← A ↑** three times, releasing each
   button. The first C opens password entry. Only the last Up should
   unlock the two additional title controls. Try incomplete and wrong
   codes first; C again cancels. Press Left to browse buildings. Pan, change floor and cycle
   targets with A and Left+A. Check wraparound in both directions, stale tiles
   and sprite flicker. At the kiosk safe press Z. Check the £100 cigars,
   Right for £90 cash, then B. Press Start seven times for the Villa.
   Check X for the alarm and Y for patrols. Check both again upstairs
   with C. At Kenwood, X cycles power, two alarms and off. Press B.
   Right from the title opens Extras. Select **Starford: Musterplan**
   with Up, A. Check that **FINAL** plays throughout the example.
   Hold C. At the warnings at ticks 3776 and 3868, check
   **loslassen: x1**, release C and hold it again. At tick 5805 expect
   another slowdown with normal crew status. Press X, check for no alarm
   entry, then B to resume. Release and hold C again. At tick 6090 the
   example goes straight to **Ziel erreicht!** with three guards down and
   17 calls. Check Start to restart and B to exit. In the campaign, expect
   the emergency escape pictures before the ending. From the title press
   Right, Down, A for **Abspann ansehen**. Let both Starford pages and
   the **COMING** picture advance automatically. Check music without
   speech, fades, credits, both notices and return to title. Power off and
   check that Left and Right are locked again.
6. Enter the [V2 Southampton lookout password](tests/lookout.py) at the title.
   Use this same V2 code for step 8:
   `FSMC AB5G SAAA J2JA AAAA UP4S LSUT 4W4X C3L3 U4L5 L6JJ CSPS GTFL 6Z2Q W3BE DCN6 5999 9UEQ JTEJ AGLC JBZC GEYT 4A9J UAFE YAWS H9AX AH92 ZKG2 6RUV K5FK CC2T J7GR HX7B 7AUL`.
   Go straight to **Einbruch planen** once. Opening the plan or Information
   changes the next random draw. Use C → Warten to give Matt four 3-minute waits
   and one 30-second wait. Switch to Herbert Briggs and give him three
   3-minute waits. Press Start twice, confirm with A and hold C. While
   following Briggs, check Matt's warnings at ticks 620 and 2060. Expect
   mood 158 at the first warning and 132 at the second.
   Release C after the first and press it again. Keep C down after the
   second: the clock should run at normal speed even after the text
   clears. Check mood 93 at 11:30 (tick 2070). X pauses for
   **Meldungen**. Scroll with Down/Up, check Matt's **Warnruf**, then B
   to resume. Neither warning should sound the siren. Release C and
   hold it again for 32×. At 12:00 check **Alarm!** and **Wache**,
   another return to 1× and one siren on the next tick (2161).
   Release and press C again. At 12:05 (tick 2175), keep C held:
   Matt's flight dialogue should stay up. Release C and tap A once.
   B or Start also works.
   Wait for the left, right and centre pictures to build up as in the
   Seniorenheim emergency escape (about 4⅔ seconds). The Starford briefing
   follows automatically, without a car sample or the London result
   music. Press C to skip the prose, then C again at the
   Starford menu to check the 235-character V7 code (page two starts
   `2MCV`). The [draft test](tests/lookout.py) enters the plan
   three times (new, resume, discard and start over); its first warning
   comes at tick 617. The second still comes at 2060.
   Separately, load the [V1 Crown checkpoint](tests/crown.py):
   `DSMC AB5G VYBZ JCSP SGTF L23B EDCN 6599 99UE QJTE JAGL CJBZ CGEY T4A9 JUAF EYAW JB96 34ZS EM`.
   Confirm you can plan at zero knowledge. Reload and use `D3A` to open
   **Zeit verbringen**. Check **Spazieren gehen**, **Schlafen**, **Fischen**
   and **Nachdenken (Information)**. B cancels. `DAB` opens and closes
   Information without advancing time. `UAD2A` goes fishing and returns
   to the Tower menu.
   Reload the V1 checkpoint again and select **Tower beobachten** directly.
   Press C to finish the watch, then A once. Check **02:40**, knowledge
   255 and suspicion 219 on the report. Press A to return. The Tower menu
   hides the arrival time (12:39). Press C and copy the 232-character
   V3 code (page two starts `HWQ2`), power off and restore before planning.
7. Restore the original B6 code above (£110 at 15:01). Select
   **London erkunden** and press Start.
   From the hotel room press A, Down, A for a taxi, advance
   Dan's three pages, then Down ×4, A for Tante Emma. Check 15:49.
   Press Up, A for **Beobachten**. At Bobby's 15:50 report press B, A.
   Check 15:51 and 10 knowledge. Press Down, A, A to enter and leave.
   Check 16:03. Press C twice: at 18:03 expect **Geschlossen**.
   A should leave the menu and clock
   unchanged. B stays outside. Take the taxi to Holland Street and
   walk home (`DA R2UA AAB`). Meeting Dan on the free ride adds a new
   contact to the old save. At 18:39 verify the V7 password
   `QJAH G6VB UCFA KAAP NUNC 2AAA AAAA XDUS AWAA ASAA AAAJ AAAA K2Z2 5WV6 NK8A EBKF 2AS2 LAJX 6JFZ EPBV DHC4 S4JC PJNR RMTP YZE2 YXLN Q3XJ X6DJ BW4K HB6A AAAF JDL`
   and restore it on the other console.
8. Restore the Southampton checkpoint from step 6. Give Matt one 30-second
   wait. Press Start twice, A and then Up. Check **Funken an alle** and a frozen
   clock. B cancels without adding a call. Press Up, Down, A, then Up,
   Right, Down twice, A to send the Gludo remark to Herbert Briggs. If both
   calls went out before 00:05, expect two calls and mood 158 → 140 at
   00:05. Check the recipient, long message and bottom row for clipping.
   Let the short plan finish. Expect just the two-second centre picture
   before the Starford briefing.
9. Start again from B6 at 15:01. Press `DA`, tap C 23 times in the room, then use
   `ADA4 D4A UA` to start observing Tante Emma at 14:49. Check
   the patrol at 15:14. A advances to Bobby at 15:50. Press A and Start.
   Check 17:17, 16:16 and 15:50 in newest-first order. Press C to finish,
   A twice to close the reports and `UA R2UA AAB` to go home. At 16:26
   check the V7 password
   `QJAE N3EN 9KFA KAAP NUNB AAAA AAAF J6WA FAAA EAAA AACA AAAC X7WG 7E9D CRSB ALKQ AEH9 98FR CBPX RJKN X72X WUCD XLJW 2XCS VHDJ G5PV CQ8W A28Q PGUK 2RAA AABL AYA`.
   Restore it after a cold boot.
   Take the taxi again (`DA ADA D4A`). Press A to enter and Down, A for **Umsehen**.
   Expect 83 objects and 19 targets. Left+A then A should return to the door.
   A ×12 selects the £128 register. B, Up, A leaves at 17:35.
10. From the street press Left for **Information**. Up twice, A twice
    opens the building record: knowledge 255, suspicion 254, police 700 s.
    Check the £630 estimate after Right, Left, B, A. Press B three times to return
    to the street at 17:36. Check that the selected exit has not changed.
    Press `L D2AA` for Briggs's description in **Bekannte**, then `B U2AR`
    for Justin's full file (**Autos 110**). This save has no hired driver.
11. Restore step 4's 14:23 code. Press `A2 DA` and check **Aufpassen**
    and **Kampf** in Justin's driver list entry. Press `AS` to select
    her and start planning with the Fiat. In the planner press
    Right ×23, Up ×5, A, Up ×39, A. Check X 90, Y 86 and the cigar box.
    Press Z. Check the cigar box, cash and **Schliessen**. B cancels.
    Press Z, Right, A to take £90, then A for the cigars.
    Down ×7, Right ×5, A twice takes the register cash. Verify £380.
    Left ×5, Down ×37, Left ×23 returns Matt to the car. C, A selects
    Justin. Press C, Down, Left ×3, A for a one-minute wait. Press Start twice, A and
    hold C to replay. Release C when the two-second centre picture appears
    (tick 271). Check 90 seconds, £380 unsold (£280 cash and £100 in
    cigars) and 63% on the report. Press C, then Right twice to check
    Matt's and Justin's suspicion (27 and 10). B returns to the summary.
    `ASS` returns to the hotel at 14:48.
    `DAAS DAA D3ADADA AA ADA BUA AAB` denies, accepts £261 for the
    cash, keeps the cigars and returns home at 16:09 with £176.
    Copy the V7 code **after** the sale (167 characters, page two starts
    `K53B`). Restore
    `QJAG Y4HN S6FA KAAN SD2A AYAW SJSP E2W3 MGZS ACE5 KG7H BJFJ KLPQ EAKZ UKNF AECU UH6A 4BAW U6AU S3AS BC9F RCBP 55JM KFYY WQY8 PXLB YGTA VJCJ 3U5L SLP2 W3NY HL8U K2RA JAQ2 8FA8 K53B AA5V SWC6 YTA4 XMXE 7SEX S3C`
    and open **Information → Beute → Einzelposten**. Select the £100
    cigar box with A. Check its picture appears and B clears it.
12. Try [the handoff](tests/desktop/README.md#kiosk-editor-and-playback).
    Repeat step 11 through taking the cigars. Close and reopen the safe
    (`CU3AA`), empty the register (`D7 R5 A2`) and drop the cash (`CU2RA`).
    Return with `L5 D37 L23`. For Justin use `CA CDL3A R13 U33`, then
    `CDL3ZD2A` to wait three seconds. `A D33 L13` collects the bag and
    returns her to the car. Check the bag marker at drop and pickup.
    Commit with `SSA`. Expect 99 seconds, £380 unsold and 63% (tick 298).

    On a fresh step 4 run, replace `D3A2B` at Mary's with `DA2UA2B`
    to buy the axe and hammer. Return home with £11 and press `A2 DAAS`.
    Check the full editor opens directly. Give Matt a minute's wait
    (`CDL3A`). With Justin, close and reopen the door and register
    after using the tools:
    `CA R13 U5 ZA CU3AA U32 R5 ZA CU3AA A L5 D37 L13`.
    Commit with `SSA`. Expect 98 seconds, £190 unsold and 61% (tick 294).
    On both runs check the two-second centre picture before the report.
13. Restore B6. `DA ADA4 RD2A D2A DA` opens Mary's purchase list. Start, A
    twice should show the lock pick and **Schlösser 100**. Right shows
    **Mauertor 00:20**. `BB UA DA UA UA UA A` opens Marc's list. Start shows
    the £1,010 Jeep. **CARS** opens with drums; listen for the first
    pitched notes about 10½ seconds into the track. The music should
    continue through previews. B, Up, Start shows the Fiat truck.
    Press A for its condition, then B. Check the parking lot for leftover
    tiles and the bottom row for clipping. The balance should still be £110.
14. Restore B6 again. Down, A opens street travel.
    Hold C through 16 hours, release it at Matt's warning and press A.
    Check 07:01, press B, C for
    `GJAG AUHT 25FA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA LDKJ 5WV6 NK8A EBKF 2ALU AFRC BPWQ R2UV 3KXX GXPF TJG6 6YQK TCNR EPLN Q85G X6DP GUK2 RA7W` and restore
    it after power off. Open street travel again. From the room, press A,
    Down, A ×4, Down three times, A to take a taxi to Baker
    Street. Watch a full animation cycle for flicker or stray tiles.

15. Load the [overnight test](tests/residents_ui.py) from V2:
    `EJAE AACB DQAA AAAE VQWC WEXG ZCAE 69AS GM6H L9AC AWU6 AJD9 SLSD 6EMW VNQH 3KW7 UWTB L2SY ELHK V36N JRJ8 5`.
    Press `DAA U2A`. At Fat Man's, hold C
    from 21:30. Check that the arrival message at 00:30 stays up while
    holding C. Release C and press B once. Expect the pub menu at 00:30.
    Walk home (`A3B`). At 00:56 press C. Nobody was introduced during
    the wait, so expect a 118-character V3 code ending in `4VHS MW`.
    Restore it after power off.
16. From B6 at 15:01 play the [Lucas route](tests/desktop/README.md#looking-around-talking-and-selling-marxs-bones).
    When the centre picture appears (tick 1119), wait two seconds for the
    report. Check 373 seconds and £1,300 unsold. Alternatively, restore
    the [V7 Highgate checkpoint](tests/grave.py) with the bones unsold:
    `QSBS FYAK RUSF AKAA PRAA C3GA ABUA AAAA LT3J ALAA AJAA AAAE AAAA K6FJ P4K8 GEZA FKNC UMSC UJFC TGR9 93AH 92YX M2SZ W8UE MCMP KZEU 8QJ7 W4CL XMUF M2KG CFZY 4GGE 4SJH DY3M 43WU QD2C ADEH TJHT 7NDF BAAB RDYC 6YSK 6WPX`.
    Check 172 characters. Page two starts with `QD2C`.
    At 17:46 press `DA`, tap C three times,
    then `XB DAA XB AD4A`. At Fat Man's, press `XB` twice.
    At 21:21 use X to read **Umgebung** and **Leute → Luthmilla Nervesaw**
    (fourth row). On page two, **Genug gesehen.** is below John Gludo.
    Leave **Umsehen** at 21:22. Press Y, choose Luthmilla and ask about
    the police, England, **Polen** and Bierut in order. Check that B on
    page two of the offer goes back one page. Leave with **Bis bald.** at 21:29.
    Take the first exit three times to reach the room at 21:55. Check
    the sale dialogue, press B to leave the room and C to copy the
    185-character V7 password. Page two starts with `5J22` and ends
    with `F6WF Z`. Reboot, restore and press `DADAA`.
    At 22:08 press `BDAA` to check the £1,030 balance after just one
    £920 payment. `BUAR` shows the second **Beute** page. Check £0 total.
17. From B6 at 15:01, press Down, A.
    Listen for **HOTEL**. Entering the room and making these outgoing
    calls should produce no incoming ring. Press Z. Check the telephone
    stays over the room. Advance with A, check both pages with Right
    and Left, then choose Justin White (`D5A`). Check the busy message
    at 15:05. Press A and check the room is restored. Redial (`ZAD5A`):
    the same telephone should return. At 15:09 ask about a job for two
    and accept 38% (`A5`). Press B to hang up. Check the room again, then
    press B to leave and C for the password. Justin is already known in
    B6: expect a 117-character V3 code ending in `S8AN R`.
    Cold boot, restore and verify Justin is the only driver after a full
    watch at Tante Emma. Repeat from B6, declining the first quote.
    She should remain unavailable until you accept on the next call.
    Then call Herbert Briggs (`ZAA`). Expect no answer. Dismiss with A
    and check the telephone disappears. At 15:17 leave the room
    with B and check the separate 118-character V3 code ending in `UQD2 7H`.
18. Restore B6. Press `DA ADA4 RDA D2A`. Expect **Cars & Vans Werkstatt**
    at 15:54. Press Up, A to service the Fiat. Choose body, tyres and engine
    in turn. Check the repair picture over the car. The initial charge
    buys no improvement; each half second adds one point. Press B after
    three increases on each part (73, 93, 83). Check the picture clears
    each time. Approve the £8 repaint and pick **Blau**. Let the paint
    picture clear after three seconds or tap A to clear it early. Check
    the blue Fiat, then press B to leave the service menu. Check 18:56.
    Return to the hotel (`DA DA RUA AAB`) at 19:49, check £78, copy the
    131-character V7 password, power off and restore.
    Press `DA`, tap C 12 times in the room, then `ADA RDA UA UA`
    for the parking lot and **Handel** at 08:32. Sell to Marc for £437
    (`DAAA`). Press A to browse his stock, select the Fiat and press
    Start. Check blue paint and £550. Press A for condition 83, body 73,
    tyres 93, engine 83 and conspicuousness 61.

### Sound on the console

Record the console revision and audio connection. Compare the opening
phrase, bass, percussion and first loop with the German Profi game. The
[score table](tests/MUSIC.md) gives loop lengths for all 31 pieces.
Visit several streets and special façades. Any of the three ordinary
street tracks may repeat. On a **Taxi rufen** row alternate **A** (walk
to the taxi) with **Start** (call it). Only calls can produce the taxi
sound, and most calls are silent. Check for hanging notes, gaps during
picture uploads and doubled attacks when skipping. One FM part can drop
out during a sample; listen for its return and check that the other
parts keep time.

## Run record

Keep one record per console and ROM. For any mismatch record the last input,
visible timer, password and an image of the screen.

```text
Date / tester:
ROM SHA-256:
Console model / revision / region / display:
Flash cartridge / firmware / settings:
Controller:
Earned saves and cross-region restores, solo and Sabien endings:
1. Cold boot, notices, overscan and sound:
Audio connection, TITLE loop, street tracks, taxi and sample overlap:
2. Pub choices, editor and C:
3. Kiosk timing, speed, effects and power cycle:
4. Hotel, invalid entry, cold restore and other region's code:
5. Atlas, Starford and credits:
6. Tower warning, alarm, flight and briefing:
7. Street travel, taxi, observation, closing time and restore:
8. Live radio pause, cancel, recipient, calls and mood:
9. Timed observation, full knowledge password, register and exit time:
10. Building information, page changes, time and return to street:
11. Safe, register, sale and cigars after cold restore:
12. Bag markers, handoff and axe/hammer route:
13. Mary and Marc, pictures, page changes, price and lot restoration:
14. Overnight wait, cold restore and Baker Street animation:
15. Arrival notice, stop at 00:30 and restore:
16. Look, Talk, offer pages and one sale:
17. Telephone, busy line, refusal, acceptance and restored roster:
18. Garage timing, repaint, cold restore, sale and Start preview:
Spotlights. Beam positions, colors, flicker, power and contact:
E2. Sleep 84/87/95, kiss, suitcase (times, skips, music, restoration):
E2. Jaguar (three times, blast timing/count), choice, family card and title:
E2. Newspaper, birthday, loot, interior, garage, intro and street animation:
E2. Seniorenheim normal/delayed (times, sprites, sound, report):
Issues and evidence:
```
