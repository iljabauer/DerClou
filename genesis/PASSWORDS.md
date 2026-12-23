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
| V3 (`G` or `H` first) | Also restore where people are and their exact order in the Talk list. |
| V4 (`J` or `K` first) | Also restore changed car condition and paint, including vehicles sold back to Marc. |

V1 and V2 lack movement history. Both start people at the scripted checkpoint
positions without advancing the clock or consuming gameplay draws. V1–V3
start every car at its factory values. The game writes V3 while every car
matches those values and V4 as soon as any car differs. Reverting all cars
to factory condition and color restores V3 output. Keep the original code
for an older ROM.
Two routes with identical balances may produce different codes.
For example, the Goldberg trip on foot leaves the free taxi ride available.
A V1 kiosk checkpoint may already have counted it.

## Format and tests

`src/password.c` shares one field order for encoding and decoding. The
alphabet excludes `I`, `O`, `0` and `1`. Fields run most significant bit
first, beginning with a four-bit version. The payload is zero-padded to
five-bit symbols, followed by two CRC-10 symbols. The decoder checks the
checksum, bounds, version, phase and padding in scratch storage before
replacing the live campaign. The maximum length including the checksum is
1,040 characters for V1, 1,600 for V2, 1,680 for V3 and 1,960 for V4
(14 pages of 140).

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

V3 retains V2's fields and appends a bit after the contact list terminator,
before padding. Zero keeps the checkpoint placements. One introduces a
six-bit count (at most 57) and that many eight-bit tokens, newest first.
Each token (1–214) indexes a person/location pair from `convert_residents.py`.
Fill the remaining array slots with zeros. Reject zero or unknown tokens,
duplicate people, missing initially placed people and redundant explicit
copies of the checkpoint list. A person's position is independent of the
`livesIn` bit in the contact list. The extension adds at most 463 bits;
the conservative total payload bound is 8,277 bits before padding and CRC.

V4 appends a nonempty list after the V3 placements, before padding. A one
bit introduces each record: a five-bit zero-based car index (0–26), then
four bytes for overall condition, motor, body and tyres, and four bits for
paint (0–9, `enum_ColorE`). A zero bit ends the list. Indices must increase
strictly. Reject any explicit copy of a factory record. Stock and ownership
remain separate from the car data. Store overall condition independently:
in `TCMAIN.DAT` cars 4, 6 and 10 differ from the truncated mean of their
parts. The extension adds at most 27 × 42 + 1 = 1,135 bits, for a total
payload bound of 9,412 bits before padding and CRC.

`tests/reference/passwords.tsv` lists exact migrations. Each nonempty V1
or V2 cell must produce the V3 password on that row. `tests/passwords.c`
checks them alongside all placement tokens, Talk order, subsequent movement,
all ten paint colors, invalid input with recomputed checksums and a dense
synthetic campaign (1,652 characters in V3; 1,879 with all 27 cars changed).

When adding persistent state, update the size bound, codec, host
round-trip and invalid-input cases in `tests/chapters.c`, and the 68000
layout and pad routes in `tests/`. Test both refresh rates. A fresh game
and a pre-organization save are codec tests; the game menus determine
when the player can save.
