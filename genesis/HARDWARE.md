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

## Six-button route

Cold boot once with a three-button controller in port 1. Expect the
German request for a six-button pad on Anschluss 1. A, B and Start
must leave the message visible. Power off, connect a six-button pad
and release Mode before switching on. Use that pad for all steps below.

1. Use unbanked ROM mode with backup RAM disabled. Check cold
   boot, bells, title music, German text and both neo Software notice lines.
   Listen for six bells, then music. Read the captions in the last three
   reels, including the short reactions and the three-part handkerchief
   exchange. Replay and skip with Start. Check title music and overscan.
2. Verify Left and Right do nothing on either title option. Down and A
   should replay the intro. Start a game, take the Goldberg route in
   step 4 and try the refusal branch. Start again, accept, buy the
   crowbar, recruit Justin, select the Fiat and press Start.
   Record the [reference route](SCRATCHPAD.md#phase-2--kiosk-reference-and-verification):
   Right ×23, Up ×5, A, Up ×32, Right ×5, A, A, Left ×5, Down ×37, Left ×23.
   Press C and wait for the full plan to show £190 at 01:11. Press C, Up,
   A to clear Matt's track, then B. Check the original zoomed route
   still shows £190 at 01:11.
3. Replay with Start. Time normal playback from the start of the replay to
   the result: about 72 seconds in either region (215 ticks). Expect £190,
   01:11 and a successful escape. Listen for tool, door, till, loot and car sounds.
   Repeat with Start+C. Release C while opening the door to check the progress
   bar, countdown and return to normal speed. B should return to the editor
   with all steps intact. Power off and play through to the kiosk again.
   Expect an empty plan.
4. Take the [Goldberg route](SCRATCHPAD.md#current-build--2026-12-22).
   At Victoria, read all five pages, wait on a page and backtrack.
   Check for music gaps during page turns and text clipping on the TV.
   Accept the job, press B on Matt's closing comment and confirm the last
   Briggs page returns. Continue through the letter and credits. Buy the
   crowbar, recruit Justin, select the Fiat and play the reference route
   in the zoom editor.
   At the police report, press Start and verify the sailor still asks
   what Matt has with him. Choose the second reply and sell to Maloya.
   Press Start to enter London, then C in the hotel menu.
   Copy the password. Move the hotel cursor; check for flashes or repeated
   ringing. Power off. On a cold boot press C at the title, select characters
   with the D-pad and enter with A. Add a wrong final character and press Start;
   expect an error. B deletes it. Press Start and verify £110, one burglary,
   the crowbar, Fiat and the same password. Hire Justin again (step 17).
   Survey Tante Emma, edit a plan,
   leave and re-enter the planner. Check that the new plan is empty. Repeat
   password entry on the other region's console. For the reference route
   the V3 password is
   `GJAH CH5H BRFA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA KZBJ 5WV6 NK8A EBKF 2ALU AFRC BPY5 VUSX 3GKS E4EK BPNQ L6TV 4XGH RPVL TM2G SDKQ GUK2 RAYJ`.
   Also load `CJAE 8BG5 6EBH 2ASF EZAA KT` from V1. Check £129, the
   same equipment and a new V3 code with legacy history.
5. From the title press **C → A ← A ↑** three times, releasing each
   button. The first C opens password entry. Only the last Up should
   unlock the two additional title controls. Try incomplete and wrong
   codes first; C again cancels. Press Left to browse buildings. Pan, change floor and cycle
   targets with A and Left+A. Check wraparound in both directions, stale tiles
   and sprite flicker. Right from the title
   opens Extras. Select the Starford example, hold C to accelerate, and check
   for three guards down, 17 calls and success at tick 6090. Check Start
   restart and B exit. From the title press Right, Down, A for **Abspann
   ansehen**. Check the automatic page turn and music without speech. Check ending
   fades, credits, both notices and return to title. Power off and
   check that Left and Right are locked again.
6. Enter the [Southampton lookout test password](tests/lookout.py) at the title:
   `FSMC AB5G SAAA J2JA AAAA UP4S LSUT 4W4X C3L3 U4L5 L6JJ CSPS GTFL 6Z2Q W3BE DCN6 5999 9UEQ JTEJ AGLC JBZC GEYT 4A9J UAFE YAWS H9AX AH92 ZKG2 6RUV K5FK CC2T J7GR HX7B 7AUL`.
   Choose the Tower plan and use C → Warten to give Matt four 3-minute waits
   and one 30-second wait. Switch to Herbert Briggs and give him three
   3-minute waits. Start the job and hold C. Expect Matt's warning while
   watching Briggs, mood 158 → 121, a guard alarm around 12:00 and Matt's
   flight dialogue at 12:05. Listen for the siren. A continues to the
   Starford briefing. See [the emulator route](tests/lookout.py).
7. Restore the £110 checkpoint from step 4. Select **London besuchen** and
   press Start. From the hotel room press A, Down, A for a taxi, advance
   Dan's three pages, then Down ×4, A for Tante Emma. Check 15:49.
   Press Up, A to survey, B to close the map, then Down, A, A to enter
   and leave. Check 17:01. Press C twice: at 19:01 expect **Geschlossen**.
   A should leave the menu and clock
   unchanged. B returns to the hotel. Verify the password
   `GJAF P5WR 9RFA KAAP NUJL AAAA AAAL DLSA WAAA SAAA AAJA AAAK 27J5 WV6N K8AE BKF2 AS6A AXM2 SMPJ LBT4 MLU8 TEMM TPZH L7GC EKBP KDLV DYPM 2GSD KWUQ D2PL`
   and restore it on the other console.
8. Restore the Southampton checkpoint from step 6. Give Matt one 30-second
   wait. Start playback and press Up. Check **Funken an alle** and a frozen
   clock. B cancels without adding a call. Press Up, Down, A, then Up,
   Right, Down twice, A to send the Gludo remark to Herbert Briggs. If both
   calls went out before 00:05, expect two calls and mood 158 → 140 at
    00:05. Check the recipient, long message and bottom row for clipping.
9. Restore step 4 and press A, C at the hotel to observe Tante Emma. Check
   the patrol at 15:14. A advances to Bobby at 15:50. Press C to finish,
   A twice to close the reports and B to leave the target list. Expect
   `GJAF WEEF NKFA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA LHPS 5WV6 NK8A EBKF 2AS9 95XL JAX6 JFYY WTKB HYUS E3XK MUZN VTNR HBET F7LV D2HH 5NX3 GLKH B6GP`.
   Restore it after a cold boot.
   Take the taxi as in step 7. Press A to enter and Down, A for **Umsehen**.
   Expect 83 objects and 19 targets. Left+A then A should return to the door.
   A ×12 selects the £128 register. B, Up, A leaves at 17:09.
10. From the street press Left for **Information**. Up twice, A twice
    opens the building record: knowledge 255, suspicion 221, police 700 s.
    Check the £630 estimate after Right, Left, B, A. Press B three times to return
    to the street at 17:10. Check that the selected exit has not changed.
    In **Bekannte** compare Briggs's description with Justin's full file
    (**Autos 110**). Check **Aufpassen** and **Kampf** in crew selection.
11. Repeat step 4 with the crowbar and Justin. At the kiosk press C, then
    Right ×23, Up ×5, A, Up ×39, A. Check X 90, Y 86 and the cigar box.
    Press C+A together, Right, A to take £90, then A for the cigars.
    Down ×7, Right ×5, A twice takes the register cash. Verify £380.
    Left ×5, Down ×37, Left ×23 returns Matt to the car. C, A selects
    Justin. Press C, Down, Left ×3, A for a one-minute wait. Start and
    hold C to replay. Expect 90 seconds, £280 in cash and £100 in cigars.
    A, Start, Down, A ×4, Start answers the sailor, sells the cash and enters
    London. Restore `GJAF Z4QF 2GFA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA KY7T JW8J U38A EBKF 2BFB UCWS BM2S MPJG 3MWS XKTZ CUCZ JBCM GYWD ZXW6 7GN8 CPKU YU8H WUQD 2ZL`
    and check **Information → Beute → Einzelposten** for the £100 cigars.
12. Try [the handoff](tests/desktop/README.md#kiosk-editor-and-playback).
    Check the marker when Matt drops the bag and when Justin collects it.
    Repeat with the axe and hammer, skipping the crowbar. Confirm that the
    full editor opens directly and Justin can use both tools.
13. Restore step 4. Down, A twice opens Mary's purchase list. Start, A
    twice should show the lock pick and **Schlösser 100**. Right shows
    **Mauertor 00:20**. B twice, Down, A twice opens Marc's list. Start shows
    the £1,010 Jeep. B, Up, Start shows the Fiat truck. Turn pages, then
    press B. Check the parking lot for leftover tiles, the bottom row for
    clipping and the music for gaps. The balance should still be £110.
14. Restore step 4 again. Down twice, A, Start opens street travel.
    Hold C through 16 hours, release it at Matt's warning and press A.
    Check 07:01, press B, C for
    `GJAG AUHT 25FA KAAN SDNB ECE2 E2W4 3HBJ FJKL PQEA LDKJ 5WV6 NK8A EBKF 2ALU AFRC BPWQ R2UV 3KXX GXPF TJG6 6YQK TCNR EPLN Q85G X6DP GUK2 RA7W` and restore
    it after power off. Open street travel again. From the room, press A,
    Down, A ×4, Down three times, A to take a taxi to Baker
    Street. Watch a full animation cycle for flicker or stray tiles.

15. Load the [overnight test](tests/residents_ui.py) from V2:
    `EJAE AACB DQAA AAAE VQWC WEXG ZCAE 69AS GM6H L9AC AWU6 AJD9 SLSD 6EMW VNQH 3KW7 UWTB L2SY ELHK V36N JRJ8 5`.
    Press Down twice, A, Start, A, Up twice, A. At Fat Man's, hold C
    from 21:30. Check that the arrival message at 00:30 stays up while
    holding C. Release C and press B once. Expect the pub menu at 00:30.
    Press B and C to copy the V3 password. Restore it after power off.
16. Use the [Highgate checkpoint](tests/grave.py) from a successful burglary:
    `GSBS HMDR ZMUF AKAA NSDE BECE DELE 2E2W 45G7 HBJF JKLP QEAK 3FJ5 WV6N KXAL U2FE ZAFE SLFB AH9U ZTBR K7EB PYHP C3QJ KY7R E427 FXJM QQLC ZEJU ETV4 XFRA 4APG UK2R A4C`.
    At 19:33, press Down twice, A, Start, X, B, A, Down four times, A. At Fat Man's
    use X to read **Umgebung** and **Leute → Luthmilla Nervesaw**. Leave
    **Umsehen** at 19:53. Press Y, choose Luthmilla, ask about Poland
    (**Polen**) and Bierut, and read both pages of the offer. Check B on
    page two goes back one page. Leave with **Bis bald.** at 20:00.
    Take the first exit three times to reach the room at 20:26. Check
    the sale dialogue, £1,170 balance and empty inventory. Copy the
    password, reboot, return to the room and check for duplicate payment.
17. From the 15:01 checkpoint in step 4, press Down twice, A, Start.
    Press Z in the room. Advance with A, check both pages with Right and
    Left, then choose Justin White. Check the busy message at 15:05.
    Redial immediately. At 15:09 ask about a job for two and accept 38%.
    Leave the conversation and the room with B twice. Read the password,
    cold boot, restore and verify Justin is the only driver after two
    surveys of Tante Emma. Repeat from 15:01, declining the first quote.
    Check that she is unavailable until you agree to a subsequent offer.
    Calling Herbert Briggs should give no answer.
18. Restore step 4. Press Down twice, A, Start, A, Down, A four times,
    Right, Down, A, Down twice, A. Expect **Cars & Vans Werkstatt** at
    15:54. Press Up, A to service the Fiat. Choose body, tyres and engine
    in turn. Each should improve by one every half second; B stops work.
    Stop after three increments each and approve the £8 repaint. Pick
    **Blau**, then leave the service menu. Check £78 and 18:56. Return to
    the hotel, copy the password, power off and restore. Sell to Marc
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
7. Street travel, taxi, survey, closing time and restore:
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
