# Genesis campaign passwords

Press **C** at the hotel or a final job to show a password. Use Left/Right
to read additional pages. At the title, **C** opens entry. Type with the
D-pad and **A**, erase with **B**, and press **Start** to load. Enter the
letters and digits in order, ignoring the spaces between groups. There is
no battery save. Editor tracks and the title unlock are session-only.

## Compatibility

| Input | Restore behavior |
|---|---|
| V1 (`C` or `D` first) | Read the original compressed checkpoint, including its scripted history. Unrecorded answers stay unknown. Start the gameplay random sequence at its initial state. |
| V2 (`E` or `F` first) | Restore the saved visit counts, replies, room, taxi destinations and random state along with the campaign. |

The next password shown is always V2. Keep the V1 original for an older
ROM. Two routes with identical balances may now produce different codes.
For example, the Goldberg trip on foot leaves the free taxi ride available.
A V1 kiosk checkpoint may already have counted it.

## Format and tests

`src/password.c` shares one field order for encoding and decoding. The
alphabet excludes `I`, `O`, `0` and `1`. Fields run most significant bit
first, beginning with a four-bit version. The payload is zero-padded to
five-bit symbols, followed by two CRC-10 symbols. The decoder checks the
checksum, bounds, version, phase and padding in scratch storage before
replacing the live campaign. The maximum length including the checksum is
1,040 characters for V1 and 1,600 for V2.

V2 uses the scripted checkpoint as a compression reference. The history
stores every differing 16-bit counter, including counters cleared by play.
Small sets use sorted scene indices; larger sets use a presence bitmap.
Replies are one-based with zero reserved for unseen or unknown answers.
The dealer index records the actual kiosk sale. The 32-bit gameplay state
must be nonzero. Table order, compression defaults and field widths are
part of the format: version changes must retain a decoder for older codes.

The initial state is `0x9e3779b9`. Each gameplay draw advances xorshift32
once (left 13, right 17, left 5); the high word times the exclusive limit,
shifted right 16, gives the result. Even a limit of one uses a draw.
Burglary playback starts from a copy and commits it with the result, including
the police investigation. Viewing the report again, editing, listening to
music and comparing shop items leave the saved sequence intact. A dealer
visit rolls for each offered category, including categories the dealer refuses.
An older V2 code keeps its stored state; future outcomes follow the new rules.

When adding persistent state, update the size bound, codec, host
round-trip and invalid-input cases in `tests/chapters.c`, and the 68000
layout and pad routes in `tests/`. Test both refresh rates. A fresh game
and a pre-organization save are codec tests; the game menus determine
when the player can save.
