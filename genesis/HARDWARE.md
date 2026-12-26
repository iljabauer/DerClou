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

## Planner spotlights

Use the two unmasked synthetic passwords from `build/genesis/check-spots --trace`
(`case 509106 0` and `case 509102 0` respectively). Release each button
before the next press. S means Start, digits repeat
the preceding press. Wait for previews to finish after actions.

* Tate: `ALSA4S`, then `L44D7LDLD2L14`. Check the moving red/gold
  square under Matt at 23 seconds. `CDRA` adds a wait. The square should
  move left without leaving pixels on the panel. Undo with B, enter the
  wait again and press Start to review. Press Start again and A to commit
  and see the same movement in playback.
* Madame Tussaud: `AL2SA4S`, then `R6U3RUR11U37A`. Check six red
  outlines. Use A to cut the power, then A to restore it. Check the
  stationary lights disappear and return, and the moving one changes
  position. The red boundary includes the last dangerous pin coordinate.
* Tower: use [Southampton](tests/crown.py). The dashed white squares
  carry no photo risk in Profi. Check the small one near the left guard
  steps upward after six seconds. Watch for missing pieces, flicker,
  displaced pins and remnants after changing floor. Check the X/Y survey
  overlays again after leaving the planner.

## Seniorenheim interruption

Use the Pink Villa password and route in [the Seniorenheim test](tests/desktop/seniorenheim.py).
Finish the watch, plan the job and return Matt to the car. Play once
without a wait. Expect a normal escape at 02:08 with £311. Restore the
password and repeat, adding **C, Down, Left twice, A** before review.
Confirm and hold C. At 03:20 check the picture on the left, Matt's
warning about the Karate-Opa and the absence of actor pins. Keep C held:
the message should stay up. Press B to continue. Check the emergency
escape, £311 and the return to London. Save and cold-load at the hotel.

## Six-button route

Cold boot once with a three-button controller in port 1. Expect the
German request for a six-button pad on Anschluss 1. A, B and Start
must leave the message visible. Power off, connect a six-button pad
and release Mode before switching on. Use that pad for all steps below.
In short input sequences, U/D/L/R are directions, S means Start and a
number repeats the preceding button. For steps 7, 9, 13, 14, 17 and 18
use this earlier B6 checkpoint (£110 at 15:01):
`GJAH CH5H BRFA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA KZBJ 5WV6 NK8A EBKF 2ALU AFRC BPY5 VUSX 3GKS E4EK BPNQ L6TV 4XGH RPVL TM2G SDKQ GUK2 RAYJ`.

1. Use unbanked ROM mode with backup RAM disabled. Check cold
   boot, bells, title music, German text and both neo Software notice lines.
   Listen for six bells, then music. Read the captions in the last three
   reels, including the short reactions and the three-part handkerchief
   exchange. Replay and skip with Start. Check title music and overscan.
2. Verify Left and Right do nothing on either title option. Down and A
   should replay the intro. Start a game, take the Goldberg route in
   step 4 and try the refusal branch. Start again and follow step 4 through
   hiring Justin, buying the crowbar and starting the plan.
   Record the [reference route](SCRATCHPAD.md#phase-2--kiosk-reference-and-verification):
   Right ×23, Up ×5, A, Up ×32, Right ×5, A, A, Left ×5, Down ×37, Left ×23.
   Check for £190 at 01:11. Press B to undo the last step, then Left
   to put it back. Press C, A to select Justin, then C, A to return to
   Matt. Check the pins and both tracks.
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
   time normal playback from the confirming A to the result: about 72
   seconds in either region (215 ticks). Expect £190, 71 seconds and a
   successful escape. Listen for tool, door, till, loot and car sounds.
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
   to your room. After the letter and credits check 12:02. From the room
   press `A U2A YD2A2DA4B` to hire Justin at Fat Man's. Take the taxi,
   buy a crowbar from Mary and go home (`ADA4R AD2A DA D3A2B UA DA D2A3B`).
   Press C at the hotel and copy the 117-character V7 code. Expect £12 at 14:23:
   `QAGT GDHE SFAB AAES DNBK ATA4 KUUP RAAD KYUP 4QCW 46JA APRS GGJA PASL KQAB LJSX 6JMC EGRQ BKBH JKPX FPFN UFEX 3JKB RDCK T332 W36A AAA3 QWVY AUYU Z`.
   Power off, restore at the title with C, then use `A2 DAAB` to select
   Justin and cancel. Check 21:46 and a changed code ending in `AUYX B`.
   Restore the original 14:23 checkpoint. `A2 DAAS` confirms Justin
   with the sole Fiat. Play the reference route with Justin's track empty.
   At **Fahndung** check 71 seconds, £190 unsold and Matt 62%. Press C.
   Page right through pursuit, suspicion 26/0, questioning and the Fiat
   search (three hours, car retained, suspicion 255). Check wraparound.
   Press B to return to the same summary. A continues; Start skips the
   first-job speech and Start again skips the call (`ASS`). Check 17:47.
   Save with C before the sailor. Use Right and Left to check both pages
   (164 characters, page two starts `JHUQ`); A closes the display.
   `DAAS` reaches his question. Try C and Start separately: neither should
   answer. `BS` replays the approach and stops at the same question.
   On one run confirm the first reply with A. Read Gludo's response,
   prison and monastery with A through to the title.
   Restore, repeat `DAAS`, then `DAA` to deny. Use `D3ADADA` at
   Maloya, check the £190 offer and £117 share, then `A2 BUAAAB` to
   sell and return at 19:08. Press C in the hotel menu.
   Copy both pages of the V7 code (150 characters, page two starts `LZLK`):
   `QJAG ELT5 BWFA KAAN SD2A AYAW SJSP E2W3 MGZS ACE5 KG7H BJFJ KLPQ EAK2 9BAK 8AGS JFEZ AAX6 JFZJ MDFX ZEQY 5U28 W3XE LPJY 4N6E 7RZX LFAX WEPF A4KH B6BA BZD2 WD3H RECA DJF5 9UBX LZLK 5AKM WY`.
   Press A to close. Move the hotel cursor; check for flashes or repeated
   ringing. Power off. On a cold boot press C at the title, select characters
   with the D-pad and enter with A. Add a wrong final character and press Start;
   expect an error. B deletes it. Correct it and press Start. Verify £129,
   one burglary, the crowbar, Fiat and the same password. Check Matt's
   locks at 55 and Justin's driving at 121 in their files. Restore the
   19:08 code again after using Information, which costs a minute.
   Hire Justin again by telephone. Expect 19:12. From the first hotel
   row take the taxi (`DA ADA D4A`). At Tante Emma press `UA` for
   **Beobachten**, C to finish, then `AA` and `UA R2UA AABU` to return
   home at 22:58 the next day. Choose the Fiat and Justin (`A6S`).
   Enter `R3 CACDA CX`. At 06:21 copy the 156-character hotel code
   ending in `KHNB FN8J`. Reopen with `AAS`:
   Justin should have a one-second wait and Matt three steps right.
   Cancel discard with `CYB`, then leave with X. Reopen with `AAS`
   and confirm discard with `CYA`. Use `A6S` and verify both tracks
   are empty. Cold-load the code copied after `CX` on the other console.
   `A6S` should still show empty tracks.
   Restore the 19:08 Maloya code. Repeat the hire and watch, then play
   [Tante Emma](tests/cartridge.py) without the draft exercise. Release
   and hold C again if a warning stops fast playback.
   On the report use C and Right to check recognition 26 → 23 and 0 → 6,
   the four-hour search and Fiat seizure. B returns to the summary.
   Continue with A through the dialogue. At 01:04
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
   Right from the title
   opens Extras. Select the Starford example and hold C. Each time you see
   **loslassen: x1**, release C and hold it again. Expect warnings at 3776
   and 3868. At tick 5805 expect normal crew status and no alarm entry
   in X. Expect three guards down, 17 calls and
   success at tick 6090. Check Start
   restart and B exit. From the title press Right, Down, A for **Abspann
   ansehen**. Check the automatic page turn and music without speech. Check ending
   fades, credits, both notices and return to title. Power off and
   check that Left and Right are locked again.
6. Enter the [V2 Southampton lookout password](tests/lookout.py) at the title.
   Use this same V2 code for step 8:
   `FSMC AB5G SAAA J2JA AAAA UP4S LSUT 4W4X C3L3 U4L5 L6JJ CSPS GTFL 6Z2Q W3BE DCN6 5999 9UEQ JTEJ AGLC JBZC GEYT 4A9J UAFE YAWS H9AX AH92 ZKG2 6RUV K5FK CC2T J7GR HX7B 7AUL`.
   Go straight to **Einbruch planen** once. Opening the plan or Information
   changes the next random draw. Use C → Warten to give Matt four 3-minute waits
   and one 30-second wait. Switch to Herbert Briggs and give him three
   3-minute waits. Press Start twice, confirm with A and hold C. While
   following Briggs, check Matt's warnings at ticks 620 and 2060. Expect
   mood 158 at the first warning, 132 at the second and 93 just after it.
   Release C after the first and press it again. Keep C down after the
   second: the clock should run at normal speed even after the text
   clears. X pauses for
   **Meldungen**. Scroll with Down/Up, check Matt's **Warnruf**, then B
   to resume. Release C and hold it again for 32×. At 12:00 check **Alarm!**
   and **Wache**, another return to 1× and the siren. Release and press
   C again. Expect Matt's flight dialogue at 12:05. A continues to the
   Starford briefing. Press C to skip the prose, then C again at the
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
   Press C to finish the watch and A twice to return. Check knowledge
   255, suspicion 219 and 12:39 after the return trip. Save the 232-character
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
    In **Bekannte** compare Briggs's description with Justin's full file
    (**Autos 110**). Check **Aufpassen** and **Kampf** in crew selection.
11. Restore step 4's 14:23 code and press `A2 DAAS` for Justin and
    the Fiat. In the planner press
    Right ×23, Up ×5, A, Up ×39, A. Check X 90, Y 86 and the cigar box.
    Press Z. Check the cigar box, cash and **Schliessen**. B cancels.
    Press Z, Right, A to take £90, then A for the cigars.
    Down ×7, Right ×5, A twice takes the register cash. Verify £380.
    Left ×5, Down ×37, Left ×23 returns Matt to the car. C, A selects
    Justin. Press C, Down, Left ×3, A for a one-minute wait. Press Start twice, A and
    hold C to replay. Expect 90 seconds, £280 in cash and £100 in cigars.
    Check 63%. Press C, then Right twice to check Matt's and Justin's
    suspicion (27 and 10). B returns to the summary. `ASS` returns
    to the hotel at 14:48.
    `DAAS DAA D3ADADA AA ADA BUA AAB` denies, accepts £261 for the
    cash, keeps the cigars and returns home at 16:09 with £176.
    Copy the V7 code **after** the sale (167 characters, page two starts
    `K53B`). Restore
    `QJAG Y4HN S6FA KAAN SD2A AYAW SJSP E2W3 MGZS ACE5 KG7H BJFJ KLPQ EAKZ UKNF AECU UH6A 4BAW U6AU S3AS BC9F RCBP 55JM KFYY WQY8 PXLB YGTA VJCJ 3U5L SLP2 W3NY HL8U K2RA JAQ2 8FA8 K53B AA5V SWC6 YTA4 XMXE 7SEX S3C`
    and check **Information → Beute → Einzelposten** for the £100 cigars.
12. Try [the handoff](tests/desktop/README.md#kiosk-editor-and-playback).
    Check the marker when Matt drops the bag and when Justin collects it.
    Repeat with the axe and hammer, skipping the crowbar. Confirm that the
    full editor opens directly and Justin can use both tools.
13. Restore B6. `DA ADA4 RD2A D2A DA` opens Mary's purchase list. Start, A
    twice should show the lock pick and **Schlösser 100**. Right shows
    **Mauertor 00:20**. `BB UA DA UA UA UA A` opens Marc's list. Start shows
    the £1,010 Jeep. B, Up, Start shows the Fiat truck. Turn pages, then
    press B. Check the parking lot for leftover tiles, the bottom row for
    clipping and the music for gaps. The balance should still be £110.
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
16. From B6 at 15:01 play the [Lucas route](tests/desktop/README.md#looking-around-talking-and-selling-marxs-bones)
    or restore the [V7 Highgate checkpoint](tests/grave.py) with the bones unsold:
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
    At 22:08 check for an empty inventory and just one £920 payment
    (£1,030 balance).
17. From B6 at 15:01, press Down, A.
    Press Z in the room. Advance with A, check both pages with Right and
    Left, then choose Justin White. Check the busy message at 15:05.
    Press A to dismiss it and redial (`ZAD5A`). At 15:09 ask about a
    job for two and accept 38%.
    Leave the conversation and the room with B twice. Press C. Justin
    is already known in B6: expect a 117-character V3 code ending in `S8AN R`.
    Cold boot, restore and verify Justin is the only driver after a full
    watch at Tante Emma. Repeat from B6, declining the first quote.
    She should remain unavailable until you accept on the next call.
    Then call Herbert Briggs. Expect no answer. At 15:17 leave the room
    with B and check the separate 118-character V3 code ending in `UQD2 7H`.
18. Restore B6. Press Down, A twice, Down, A four times,
    Right, Down, A, Down twice, A. Expect **Cars & Vans Werkstatt** at
    15:54. Press Up, A to service the Fiat. Choose body, tyres and engine
    in turn. Each should improve by one every half second; B stops work.
    Stop after three increments each and approve the £8 repaint. Pick
    **Blau**, then leave the service menu. Check £78 and 18:56. Return to
    the hotel (`DA DA RUA AAB`), copy the password, power off and restore.
    Wait 12 hours in the room. Enter the parking lot at 08:32 and sell to Marc
    for £437. Preview the Fiat with Start and check blue paint, £550,
    condition 83, body 73, tyres 93, engine 83 and conspicuousness 61.

## Run record

Keep one record per console and ROM. For any mismatch record the last input,
visible timer, password and an image of the screen.

```text
Date / tester:
ROM SHA-256:
Console model / revision / region / display:
Flash cartridge / firmware / settings:
Controller:
1. Cold boot, notices, overscan and sound:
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
Issues and evidence:
```
