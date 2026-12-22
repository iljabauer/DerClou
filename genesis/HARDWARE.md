# Der Clou! — cartridge verification

Use the patched `build/genesis/DerClou.bin`. Record the ROM SHA-256, console
revision, region, flash cartridge and firmware, controller and date with each
run. Test both a 50 Hz and a 60 Hz console. Emulator results are recorded in
[SCRATCHPAD.md](SCRATCHPAD.md); no console run has been recorded yet.

1. Back up existing saves. Configure battery-backed SRAM if the cart needs a
   manual override: 32 KiB, odd bytes `$200001` through `$20FFFF`. Check cold
   boot, bells, title music, German text and both neo Software notice lines.
   Replay the intro and use Start to skip. Check overscan on the bottom row.
2. With a three-button pad on port 1, use Down and A for the pub shortcut.
   Check both answers, then enter the kiosk. Record the [reference route](SCRATCHPAD.md#phase-2--kiosk-reference-and-verification).
   Press C away from an interaction, select slot 3 and confirm with A.
3. Follow the flash cartridge's normal save/flush procedure, then power down.
   Cold boot, skip to the title, select C, Up, A. Check that the restored plan
   shows the correct step count and replays with Start. Expect £190, 01:11
   and a successful escape. Listen for tool, door, till, loot and car sounds.
   Repeat with Start+C. Release C while opening the door to check the progress
   bar, countdown and return to normal speed. B should restore the saved plan.
4. Take the London route, accept the job, recruit Justin, then finish the job
   and sell to Maloya. Press Start at the hotel and save the campaign in slot 2.
   Move the hotel cursor; check for flashes or repeated ringing. Repeat the
   power cycle. Check £129 and 14:52 in slot 2 and the unchanged slot 3 plan.
   Edit a Tante Emma plan, save via C → Up → Down, choose slot 2, then load it
   with the same crew and tools. Check that the campaign still loads separately.
5. From the title press Left to browse buildings. Pan, change floor and cycle
   targets with A and Left+A. Check wraparound in both directions, stale tiles
   and sprite flicker. Right from the title
   opens Extras. Select the Starford example, hold C to accelerate, and check
   for three guards down, 17 calls and success at tick 6090. Check Start
   restart, B exit, ending fades, credits and return to the title.

For any mismatch record the last input, visible timer, slot and an image of
the screen. Retain the original SRAM backup until all power-cycle checks pass.
