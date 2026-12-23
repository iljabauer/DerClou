# Genesis screen diagnostic (SDL2)

Run from the repository root with Python 3.9+, a C11 compiler and SDL2
2.0.18+ development files (`sdl2-config` on PATH):

```sh
sh genesis/sdl/run.sh             # Victoria Station → Briggs → organization → settlement
sh genesis/sdl/run.sh --starford # radio practice
sh genesis/sdl/run.sh --check    # both routes, dummy video and an SDL virtual gamepad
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
Escape quits. Follow the [Goldberg route](../HARDWARE.md#six-button-route)
from Victoria to Briggs. Accept and read the letter in the hotel room. Return
to Fat Man's, hire Justin with Y and take a taxi to Watling Street. Buy a
crowbar from Mary. Go home to the hotel room and press B. This preview
opens kiosk organization directly. Choose Justin as driver and press Start.

`--check` plays from Victoria twice. From the police report (on cartridge,
press A at the result first), release between taps:

- **A ×9, Down, A ×5**: first job, Briggs's call, sailor response 1
  ("Ich weiss nicht, wovon Sie sprechen."), narration, Maloya sale, receipt,
  hotel, exit. The last A exits the hotel.
- **Start, Down, A ×5**: skip to the sailor decision, make the same choice
  and complete the sale.

Justin's initial quote leaves Matt 53% at 14:23 with £12. On day 712897
at 11:06, the police report shows Matt 26, Justin 15, Fiat 90 and Matt's
revised share of 62%. Both routes finish at 15:54. Maloya offers £190 for
the £190 cash. Justin gets £73 and Matt £117, leaving £129 and no loot.
The diagnostic checks the displayed evidence, payout and London handoff.

In Starford hold C for ×32 and call Ken once and Herbert twice **when prompted**
with A. B exits.

This is a 60 Hz panel diagnostic with static street art. It skips the intro,
investigation view, audio and campaign passwords. The kiosk uses the fixed 215-tick plan
through `missionPrepare` and `jobTick` without displaying the editor or replay.
Justin waits 214 ticks. The fixture requires a crowbar and a crew of two.
Use the cartridge to play the
axe and hammer route, open the safe or edit Justin's track. Returning to the
hotel without the job or leaving organization ends the preview. Starford runs
separately and exercises synchronization only.
