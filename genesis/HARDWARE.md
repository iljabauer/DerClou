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

## Three-button route

1. Use unbanked ROM mode with backup RAM disabled. Check cold
   boot, bells, title music, German text and both neo Software notice lines.
   Replay the intro and use Start to skip. Check overscan on the bottom row.
2. With a three-button pad on port 1, use Down and A for the pub shortcut.
   Check both answers, then enter the kiosk. Record the [reference route](SCRATCHPAD.md#phase-2--kiosk-reference-and-verification):
   Right ×23, Up ×5, C, Up ×32, Right ×5, C, C, Left ×5, Down ×37, Left ×23.
   Press C away from an interaction; the plan should stay on screen.
3. Replay with Start. Expect £190, 01:11
   and a successful escape. Listen for tool, door, till, loot and car sounds.
   Repeat with Start+C. Release C while opening the door to check the progress
   bar, countdown and return to normal speed. B should return to the editor
   with all steps intact. Power off, then repeat the shortcut. Expect an empty plan.
4. Take the [Goldberg route](SCRATCHPAD.md#current-build--2026-12-22),
   accept the job, recruit Justin, then finish the job
   and sell to Maloya. Press Start to enter London, then C in the hotel menu.
   Copy the password. Move the hotel cursor; check for flashes or repeated
   ringing. Power off. On a cold boot press C at the title, select characters
   with the D-pad and enter with A. Add a wrong final character and press Start;
   expect an error. B deletes it. Press Start and verify £129, one burglary,
   the crowbar, Fiat and the same password. Survey Tante Emma, edit a plan,
   leave and re-enter the planner. Check that the new plan is empty. Repeat
   password entry on the other region's console. For the reference route
   the password is `CJAE 8BG5 6EBH 2ASF EZAA KT`.
5. From the title press Left to browse buildings. Pan, change floor and cycle
   targets with A and Left+A. Check wraparound in both directions, stale tiles
   and sprite flicker. Right from the title
   opens Extras. Select the Starford example, hold C to accelerate, and check
   for three guards down, 17 calls and success at tick 6090. Check Start
   restart, B exit, ending fades, credits and return to the title.
6. Enter the [Southampton password](tests/crown.py) at the title:
   `DSMC AB5G VYBZ JCSP SGTF L23B EDCN 6599 99UE QJTE JAGL CJBZ CGEY T4A9 JUAF EYAW JB96 34ZS EM`.
   Choose the Tower plan and use C → Warten to give Matt four 3-minute waits
   and one 30-second wait. Switch to Herbert Briggs and give him three
   3-minute waits. Start the job and hold C. Expect Matt's warning while
   watching Briggs, mood 158 → 121, a guard alarm around 12:00 and Matt's
   flight dialogue at 12:05. Listen for the siren. A continues to the
   Starford briefing. See [the emulator route](tests/lookout.py).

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
Issues and evidence:
```
