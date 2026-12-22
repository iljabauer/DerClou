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

Use the arrows, Space (A), B, C and Return (Start), or an SDL controller's
D-pad, A, B, X and Start. Escape quits. For the checked route, go to Holland
Street, claim the hotel reservation as Mark Goldberg, call home, then visit Fat
Man's Pub. Accept Briggs's offer. Buy the crowbar, back out of the shop, hire
Justin White, choose the Fiat and press Start. The driver plays the kiosk
fixture and enters `aftermath` directly with the resulting game and plan.

`--check` plays from Victoria twice. From the police report (on cartridge,
press A at the result first), release between taps:

- **A ×9, Down, A ×5**: first job, Briggs's call, sailor response 1
  ("Ich weiss nicht, wovon Sie sprechen."), narration, Maloya sale, receipt,
  hotel, exit. The last A exits the hotel.
- **Start, A ×3**: skip dialogue, sell, dismiss receipt and exit hotel.

Justin's initial quote leaves Matt 53% at 13:39 with £12. On day 712897
at 10:22, the police report shows Matt 26, Justin 15, Fiat 90 and Matt's
revised share of 62%. Both routes finish at 14:52 with £190 sold (£73 to
Justin, £117 to Matt), £129 cash and no loot. The clock comes from game
state; the diagnostic checks evidence and payouts against the text plane.

In Starford hold C for ×32 and call Ken once and Herbert twice **when prompted**
with A. B exits.

This is a 60 Hz panel diagnostic with static street art. It skips the intro,
investigation view, audio and campaign passwords. The kiosk uses the fixed 215-tick plan
through `plan.c` without displaying the editor or replay. A loadout without
a crowbar ends the preview at organization. Use the cartridge to play the
axe and hammer route, open the safe or edit Justin's track. Canceling the trip,
declining the offer or leaving organization ends the preview. Starford runs
separately and exercises synchronization only.
