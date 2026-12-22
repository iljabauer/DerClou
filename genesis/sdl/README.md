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
Justin White, choose the Fiat and press Start. Sell to Maloya (£104 balance).
In Starford hold C for ×32 and call Ken once and Herbert twice **when prompted**
with A. B exits.

This is a 60 Hz panel diagnostic with static street art. It skips the intro,
investigation view, audio and saves. The kiosk uses the fixed 215-tick plan
through `plan.c` without displaying the editor or replay. Canceling the trip,
declining the offer or leaving organization ends the preview. Starford runs
separately and exercises synchronization only.
