# Mac launcher controls

Run `./Play\ Genesis.command` from the repository root on Apple Silicon.
The launcher uses the keyboard as a six-button Mega Drive pad on port 1.

| Mac key | Mega Drive | Genesis Plus GX RetroPad |
|---|---|---|
| Arrow keys | D-pad | D-pad |
| A or Space | A | Y |
| B or Delete (⌫) | B | B |
| C | C | A |
| X | X | L |
| Y | Y | X |
| Z | Z | R |
| Return or keypad Enter | Start | Start |

Y and Z follow the letters on both German QWERTZ and US QWERTY layouts.
M toggles audio and Escape quits. Switching away from the window releases
all buttons.

## Native Apple Silicon check

Quit any running copy. Build the candidate with `./build-genesis.sh` first:
the launcher reuses an existing ROM. With Apple Command Line Tools installed,
run these commands from the repository root. For offline use, put the arm64
`genesis_plus_gx_libretro.dylib` matching the script's SHA-256 in
`build/genesis/test/` before running the check.

```sh
uname -sm
sw_vers
xcrun --show-sdk-version
shasum -a 256 build/genesis/DerClou.bin
./Play\ Genesis.command --check
```

Require `Darwin arm64`, the intended ROM hash in both outputs, exit status
zero and `OK: GX video, PCM, keyboard taps, invalid password, hotel restore,
title and untouched legacy save`. Keep the output with the date, tester,
Mac model, keyboard and audio device. The script verifies the local signature,
core digest and linked path. The signed player loads its bundled ROM and
checks synthetic Cocoa taps, the A/B/C/X/Y/Z/Start chord, partial release and
focus loss against GX. A separate smoke test checks the bitmap, both PCM
channels and a V1 hotel restore in a temporary directory.

Launch normally with `./Play\ Genesis.command` and record each result:

1. Check activation and resize the window. Listen for six bells and music.
   Toggle M twice: drawing and input should continue while muted, and audio
   should resume without a restart. Skip with Return. Check both neo Software
   lines at the bottom of the title and watch for cropping or color errors.
2. Press C and tap Space, then Return. Expect invalid input. Delete removes
   the character. Hold A and Space together; release one, then the other.
   Check for one entry, delete it with B and cancel with C. Switch apps while
   holding an arrow, release it elsewhere, return and check the next fresh tap.
   Record any combinations the physical keyboard fails to register.
3. Use the [six-button route, step 4](../../../genesis/HARDWARE.md#six-button-route)
   to restore the 117-character £12 checkpoint at 14:23. Press A, A, Down, A,
   A, Return. Record Right ×23, Up ×5, A. Press Return for **Vorschau**, then
   Y, Z and X, waiting for **Ist** after each: 0 → 23 → 73 → 28. Repeat with
   both US and German input sources, following the letters. Try keypad Enter
   if available. B returns to editing.
4. Quit with Escape. Relaunch, test the window close button and check for a
   clean exit each time. If **Audio unavailable** appears, verify that play
   continues and record missing audio separately. Repeat with working audio.

## Linux GX regression

On Linux with a local Genesis Plus GX core, a C11 compiler and the matching
ROM and symbols, run `python3 -B genesis/tests/launcher_gx.py`. This checks
the player's C callbacks against GX, including quick taps, overlapping keys,
the German Y/Z layout during kiosk review, RGB conversion, both title notices,
restored password pages and stereo PCM. It runs the player's default region
and forces 50 and 60 Hz. It feeds key codes directly and uses memory buffers.
Cocoa events, on-screen display, signing, audio output and keyboard rollover
still need the native checks above.
