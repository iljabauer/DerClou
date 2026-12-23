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

With the ROM built, `./Play\ Genesis.command --check` sends synthetic key
events to the signed player and checks which buttons Genesis Plus GX reads.
It covers short taps, holding A/B/C/X/Y/Z and Start together, releasing X
and losing focus. Also check the physical keyboard in a normal launch:
some keyboards cannot register every combination of held keys.
