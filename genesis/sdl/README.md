# Genesis screen diagnostic (SDL2)

Run from the repository root with Python 3.9+, a C11 compiler and SDL2
2.0.18+ development files (`sdl2-config` on PATH):

```sh
sh genesis/sdl/run.sh            # Victoria Station → kiosk → Maloya → hotel
sh genesis/sdl/run.sh --starford # radio practice
sh genesis/sdl/run.sh --check    # full, skip and radio routes with a virtual SDL pad
```

For headless use with a **locally available** Docker image containing `cc`
and `sdl2-config`, only Python runs on the host:

```sh
SDL_IMAGE=localhost/clou-pc-check sh genesis/sdl/run.sh --check
```

The script regenerates the cartridge tables, including the 98 glyphs from
`MENU.FNT`, and compiles the shared screen sources into `build/genesis/sdl/preview`.
Run that executable directly from the repo root to skip rebuilding (inside the
same environment that compiled it). `--check` saves SDL's first rendered frame
as `build/genesis/sdl/station.bmp` and exits nonzero on route failure.

Use the arrows, Space (A), B, C, X, Y, Z and Return (Start). On an SDL pad
use the D-pad, A, B, X, left shoulder, Y, right shoulder and Start respectively.
Escape quits. Below, `U D L R` are directions, `S` is Start and a number
repeats the preceding tap. Release between taps.

## Kiosk and sale

1. Start at the Victoria street menu. Follow the [Goldberg route](../HARDWARE.md#six-button-route)
   through reception, Briggs's offer and the letter in the hotel room
   (`A4 D A10 U2 A23`). At 12:02, hire Justin at Fat Man's (`A U2A YD2A2DA4B`).
   Take the taxi, buy Mary's crowbar and go home (`ADA4R AD2A DA D3A2B UA DA D2A3B`).
2. The last B opens kiosk organization directly. `DAAS` selects Justin
   with the Fiat and starts the fixed register job. Matt has £12 and a
   53% share at 14:23 on day 712878. The preview commits immediately.
3. From **Fahndung**, choose either route to the sailor's question:
   - Full: `C R4 B` checks the pursuit, Matt, Justin, questioning and car
     search, then returns to the summary. `A6` closes it and reads the
     first job and Briggs's call. `A4` leaves the room and reads Gludo's lines.
   - Skip: `ASS` closes the summary and skips the two scenes. `AS` leaves
     the room and skips to the question. `CS` must leave the first reply
     highlighted. The preview opens the room's street menu automatically
     after the call; the cartridge first needs `DA` for **London erkunden**.
4. `DAA` picks “Ich weiss nicht, wovon Sie sprechen.” and reads Matt's
   reply. From Holland Street, `D3ADADA` visits Maloya, chooses **Handel**
   and asks for a bid. `A2` reads and accepts the £190 offer. `BUAAAB`
   leaves the shop, walks back to the hotel and exits from the room.

`--check` plays both routes against the [GX register checkpoints](../tests/cartridge.py).
It verifies the displayed panels, clock, gameplay RNG, contact order, police
records, learned skills and balances. On day 712897 the 15:00 report shows
£190 unsold, a 62% share and recognition 26/0 for Matt/Justin. The Fiat
stays with Matt after a three-hour search (suspicion 255). The cash remains
unsold at 17:47 after the call and through the 18:32 bid. The sale pays Matt
£117. Both routes return at 19:08 with £129, no loot and RNG `88a8ec34`.

## Scope

This 60 Hz diagnostic runs the cartridge's C panel loops with static street
art. It skips the intro, Victoria narration, investigation view, audio,
career menus and passwords. The kiosk uses `missionPrepare`, `missionCommit`,
`jobTick` and `missionFinish` with Matt's ten register actions and Justin's
track empty. It takes 215 ticks. The preview omits the editor and replay
display. Leaving organization or returning without the required crew of two
and crowbar ends the preview.

Starford is a separate synchronization exercise. Hold C for ×32. When
prompted, press A to call Ken, then Down to select Herbert. Call Herbert
twice with A, once per prompt. Check **3/3** and **Funkplan synchron**.
B exits.
