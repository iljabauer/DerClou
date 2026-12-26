# Genesis campaign passwords

Press **C** at the hotel or a final job to show a password. Use Left/Right
to read additional pages. At the title, **C** opens entry. Type with the
D-pad and **A**, erase with **B**, and press **Start** to load. Enter the
letters and digits in order, ignoring the spaces between groups. There is
no battery save. Editor tracks and the title unlock are session-only.

In the campaign planner, press **C**, then **X** to leave with a draft.
Select the same building again. Organization recalls the car and crew if
still available. Start planning with that same driver, car and crew and
all the equipment you had when you left. New equipment is fine. Press
**C**, then **Y** to discard; **A** confirms and **B** cancels. Starting
an incompatible plan also asks before replacing recorded tracks. Returning
to the title or entering a password leaves the in-memory draft alone.
Powering off loses it. The draft uses up to 8,064 bytes of actions shared
among editable tracks. Fixed Starford partners stay on the cartridge.

Leaving London organization advances the clock by 443 minutes even when
you keep a draft. The password records that time and the residents' moves.
Press Start in review and confirm with A to commit instead. That consumes
the draft and charges 27,153 minutes once. The Tower and Starford are
scripted jobs and skip both London charges.

## Compatibility

| Input | Restore behavior |
|---|---|
| V1 (`C` or `D` first) | Read the original compressed checkpoint, including its scripted history. Unrecorded answers stay unknown. Start the gameplay random sequence at its initial state. |
| V2 (`E` or `F` first) | Restore the saved visit counts, replies, room, taxi destinations and random state along with the campaign. |
| V3 (`G` or `H` first) | Also restore where people are and their exact order in the Talk list. |
| V4 (`J` or `K` first) | Also restore changed car condition and paint, including vehicles sold back to Marc. |
| V5 (`L` or `M` first) | Also restore learned abilities by person, including driving, lookout and combat. |
| V6 (`N` or `P` first) | Also restore recognition per person and raw police suspicion per vehicle. |
| V7 (`Q` or `R` first) | Also restore the order Matt met his acquaintances for the Walrus birthday. |

V1 and V2 lack movement history. Both start people at the scripted checkpoint
positions without advancing the clock or consuming gameplay draws. V1–V3
start every car at its factory values. V1–5 start police memory at the ROM
values. V1–6 keep known contacts but lack their order of introduction.
New introductions come first, newest first. Older contacts follow in
ascending person ID order. A repeat meeting keeps the original position.
The game writes V7 when it has recorded an introduction. Otherwise it
writes V6 for police changes, V5 for learned abilities, V4 for modified
cars or V3 for factory cars.
V1–4 preserve the old offer totals. They have no individual skill
history, so each person starts with ROM skills until their first new job.
That investigation recalculates their offer total from the new values.
Health and panic start fresh on every job. Keep the original code for an older ROM.
Two routes with identical balances may produce different codes.
For example, the Goldberg trip on foot leaves the free taxi ride available.
A V1 kiosk checkpoint may already have counted it.

## Before the first job

Kiosk organization uses the ordinary London campaign with zero burglaries
and no pending milestone. The current room visit is still open. Restore the
menu without repeating the arrival scan, charging time, issuing Briggs's
gifts again or applying the completed kiosk's Justin/Maloya defaults.
The code preserves recruits and their crew flags. It has no separate
fields for a driver, a highlighted car or an editor draft.

The historical V3/V4 codes in `tests/passwords.c` start at the room menu after Pooly's
call and the credits. The German Profi routes use day 712878 and the shared
gameplay sequence; the garage variation uses the portable repair functions.

| Route | Time | Cash | RNG | Symbols |
|---|---:|---:|---|---:|
| Goldberg on foot, no driver, free ride unused | 12:02 | £18 | `a2b5c4aa` | 76 |
| Observe Postzug from Victoria before its taxi unlock | 13:22 | £18 | `d1a06405` | 85 |
| Hire Frank, take a taxi, buy crowbar, hammer, axe and gloves | 13:39 | £3 | `25154169` | 97 |
| Take Gludo's badge and Danner's £20, pay for the key, buy the same tools | 16:22 | £13 | `fcd385a3` | 112 |
| Hire Frank, sell the Fiat, no replacement yet | 15:18 | £439 | `93d21a1e` | 90 |
| Hire Frank, repair a tyre, repaint and trade the Fiat for car 14 (V4) | 18:20 | £169 | `d9b7b6a6` | 103 |

With zero jobs and a recorded Briggs reply, both directions check that
Matt has the key, Mami and Briggs have each occurred once, and neither
the investigation, first milestone, sailor reply nor kiosk sale has
occurred. Acceptance requires the kiosk, full knowledge, strike at least
five and taxi stop 10. Only the refusal route can have monastery and
ring dialogue. A sale can remove the gift car before organization.

## After the kiosk

The police summary shows the escape result and, after an escape, the
crew's unsold loot and Matt's share. Press **C** for pursuit details.
After an escape, **Left/Right** also cycle through each burglar's traces
and recognition before and after the job, questioning and the car search.
**B** or **Start** returns to the summary. **A** there continues.
Reviewing the report costs no time and cannot repeat the investigation.

The wallet changes when you accept an offer. After the call, save in the room to
keep the sailor's question open. Returning to London through Holland
Street triggers the question. Backtracking there repeats his approach
without another room departure. Showing him the goods leads to prison.

The password stores the actual scene counts, reply and unsold quantities.
The dealer field records the last accepted cash or cigar sale after the
kiosk and before the next burglary. A refusal leaves that field unchanged.
After another job, cash from different sources shares an inventory slot.

## Flight and Southampton

After the ninth job you can walk, wait and take taxis. **B** in the room
returns to the journey menu for a password. In Southampton, **B** at the
first activity menu also lets you save. Continuing resumes that stay
without another arrival charge. **Information** costs no time there,
but uses a gameplay draw. At the Tower menu choose **Zeit verbringen**
to walk, sleep or fish again. Those activities advance the clock without
repeating the first stay's events.

## Format and tests

`src/password.c` shares one field order for encoding and decoding. The
alphabet excludes `I`, `O`, `0` and `1`. Fields run most significant bit
first, beginning with a four-bit version. The payload is zero-padded to
five-bit symbols, followed by two CRC-10 symbols. The decoder checks the
checksum, bounds, version, phase and padding in scratch storage before
replacing the live campaign. The maximum length including the checksum is
1,040 characters for V1, 1,600 for V2, 1,680 for V3, 1,960 for V4 and
2,240 for V5–7 (16 pages of 140).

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

V5 keeps V4's car list, allowing just the terminator for factory cars. Then
write a five-bit count of trained profiles, including Matt, at most one plus
three per completed burglary. For counts 1–9, each profile begins with a
strictly increasing six-bit person index (0–57). For larger counts, scan all
58 people and write one presence bit per person. In either form immediately
follow each selected person with one byte per existing German Profi ability,
in order 173–179. Zero in the RAM array selects the original value and is
never a valid saved gain. Do not write counts of tool uses, injuries, panic,
exhaustion or pending warnings.

The decoder checks membership, minimum gains, possible first increments,
passive driving and lookout progression, and the offer total (one plus
abilities 173–178). These checks cannot reconstruct the exact sequence of
past tool uses. All 113 ability bytes plus the count and largest index
representation add at most 967 bits. The conservative bound is 10,379 bits
or 2,078 symbols including CRC.

V6 keeps the V5 prefix and permits zero trained profiles. Append two groups:
recognition in person order (six-bit count, 58 slots), then raw strike in
vehicle order (five-bit count, 27 slots). Only values differing from ROM
are recorded. For fewer than ten people or six cars, write strictly increasing
zero-based indices at the corresponding count width, each followed by a byte.
Otherwise write one bit per slot, immediately followed by a byte for each set
bit. At least one group must be nonempty. The maximum extension is
11 + 9 × 85 = 776 bits, for 11,155 payload bits or 2,233 symbols including CRC.
Sold and seized cars retain their raw strike. The one-job effective strike,
individual traces, questioning report and playback warning history are transient.

V7 changes the contact list indices and the end of the V6 payload.
After the building terminator, write one selector bit. Zero keeps the
original sparse indices and terminator for 0–8 changed contacts. One
uses 58 interleaved presence bits for 9–58 changes, without a terminator.
Contact data, including the independent resident toggle, stays the same.
Both police groups may now be empty. After them comes a six-bit count
(1–57) and exactly that many six-bit indices (person ID minus 9801),
newest introduction first. Omit the zero tail and all contacts with
unknown acquisition order. Reject Matt, out-of-range indices, duplicates
and people without `MARKET_KNOWS`.

The old contact index budget was 7 × 58 + 1 = 407 bits. The V7 selector
and indices need at most 1 + max(7 × 8 + 1, 58) = 59. The resulting 348
bits cover the count and all 57 introductions. Both V6 and V7 fit
**11,155 payload bits**, or **2,233 symbols** including the checksum.
The existing limit leaves 35 payload bits. This bound includes all
113 skill bytes, even though a nine-job team can train fewer.

`tests/reference/passwords.tsv` lists exact migrations. Each nonempty V1
or V2 cell must produce the V3 password on that row. `tests/passwords.c`
checks them alongside all placement tokens, Talk order, subsequent movement,
all ten paint colors, invalid input with recomputed checksums and a dense
synthetic campaign (1,652 characters in V3; 1,879 with all 27 cars changed).
The V5 dense stress case adds 28 profiles (83 abilities) for 2,022 characters.
All police changes bring it to 2,177 symbols. Adding the maximum acquaintance
list in V7 keeps that length. The host test also drives all 16 pages, fills
the input buffer, repairs an invalid entry and loads the original code.
After `check.py`, run `python3 -B genesis/tests/password_dense.py --hz 60`
and repeat at 50 Hz for the GX pixel and re-encoding checks.
`tests/d3.c` compares controlled work and training with `tests/desktop/d3.tsv`,
including a password between the two jobs.

When adding persistent state, update the size bound, codec, host
round-trip and invalid-input cases in `tests/chapters.c`, and the 68000
layout and pad routes in `tests/`. Test both refresh rates. A fresh game
and a save before the credits remain codec tests; the game menus determine
when the player can save.
