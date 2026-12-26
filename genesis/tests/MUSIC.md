# E3 music comparison

Run `python3 -B genesis/tests/music.py` for all 31 `.BK` files, or append
names such as `TITLE STREET3 BRUCH2`. The test renders each score with the
desktop `mxr_hsc.c` and `fmopl.c`, recording the OPL settings as they reach
the chip. It runs the cartridge's `audio.c` with a register logger at both
refresh rates. Each row is checked against the desktop trace, including
releases, instrument multipliers, carrier levels, FM modulator levels, pitch,
slides without re-keying, PSG harmony, drum accents and the first repeated row.
The host test requires a C compiler and Python 3.9+.

After `./build-genesis.sh`, run both:

```
python3 -B genesis/tests/music_gx.py --hz 50
python3 -B genesis/tests/music_gx.py --hz 60
```

Use the local Genesis Plus GX core from `cartridge.py` or pass `--core`.
The probe checks the linked stream, then sets the song, note pointer, cursor
and timer in work RAM on the idle title. The cartridge's loop handler
initializes each song. The probe checks the return to its first row and
measures stereo output. It reports the correlation of RMS levels over
four-tick windows (about 220 ms) against the desktop render, excluding the
first 20 ticks for the previous song to decay. This describes dynamics;
it cannot establish a listening match. Scene selection belongs to E4.

## One loop per score

Ticks start on the first processed row, after the desktop mixer primes
one buffer. Each tick lasts 2,423 samples at 44,100 Hz. The frame counts
use 313 or 262 lines of 3,420 master cycles (49.70146 and 59.92274 Hz).
First FM shows the tick and HSC note numbers in source channel order,
adjusted for carrier multipliers. CARS, DEALER, MALOYA and SND24 begin
with drums. The next columns count pitched attacks, assignments to the
lead and bass slots, PSG drum onsets, detuned FM attacks and subsequent
pitch changes. SND24 carries its melody in the chord parts. STREET3 has
413 more bass attacks on the second FM3 pair, starting at tick zero.
Its first six `tick:note` pairs are `0:37 6:49 12:48 16:45 18:48 20:49`;
the other bass enters at tick 256. To compensate for the lost additive
operator, the three chord parts are 12 dB louder than in the initial
seven-part mix. RMS correlation rose from 0.548/0.552 to 0.805/0.829
on the PAL/NTSC captures.

| Score | First FM | FM+PSG | Lead/bass | Hat/kick | Detuned/slides | Ticks | PAL/NTSC frames |
|---|---|---:|---:|---:|---:|---:|---:|
| BAR1 | 0: 37 37 | 1132+0 | 129/312 | 426/129 | 312/0 | 1184 | 3233/3898 |
| BAR2 | 0: 37 37 | 740+0 | 100/246 | 208/163 | 246/0 | 1664 | 4544/5478 |
| BRUCH1 | 0: 27 | 68+0 | 4/44 | 70/16 | 0/0 | 256 | 699/843 |
| BRUCH2 | 0: 39 | 2327+0 | 256/618 | 692/314 | 766/0 | 2688 | 7340/8850 |
| CARS | 192: 25 | 907+0 | 106/217 | 236/138 | 0/201 | 1439 | 3930/4738 |
| DEALER | 192: 13 13 | 1301+0 | 120/367 | 20/463 | 719/0 | 2187 | 5972/7200 |
| END | 0: 49 | 1123+0 | 138/224 | 500/389 | 0/0 | 3075 | 8397/10124 |
| FAHNDUNG | 0: 49 52 56 37 | 1379+0 | 104/288 | 299/241 | 0/0 | 1152 | 3146/3793 |
| FAILED | 0: 37 40 44 49 37 37 | 57+0 | 11/7 | 2/7 | 7/0 | 290 | 792/955 |
| FINAL | 0: 58 61 65 | 3231+0 | 178/758 | 390/287 | 0/0 | 2495 | 6813/8214 |
| GLUDO | 7: 24 24 | 475+0 | 31/126 | 165/161 | 0/0 | 1281 | 3498/4218 |
| HOTEL | 3: 37 40 44 | 671+0 | 192/133 | 111/128 | 0/0 | 1027 | 2804/3381 |
| INVEST | 0: 37 49 | 389+0 | 69/156 | 360/110 | 389/276 | 2560 | 6991/8428 |
| MALOYA | 4: 61 64 68 37 37 | 649+0 | 164/190 | 266/304 | 0/0 | 1152 | 3146/3793 |
| OK | 0: 49 53 44 49 37 37 | 82+0 | 9/13 | 25/11 | 13/0 | 548 | 1496/1804 |
| PARKER | 0: 46 58 | 560+20 | 134/8 | 0/0 | 0/0 | 1152 | 3146/3793 |
| SABIEN | 4: 34 | 1446+0 | 271/505 | 514/266 | 2/29 | 2499 | 6824/8228 |
| SHOP | 0: 32 32 | 759+0 | 107/130 | 72/48 | 130/0 | 1034 | 2824/3404 |
| SND21 | 0: 61 61 | 605+0 | 110/193 | 172/73 | 204/0 | 1238 | 3381/4076 |
| SND22 | 0: 37 13 | 1081+0 | 120/305 | 241/129 | 776/0 | 1062 | 2900/3496 |
| SND23 | 0: 61 64 68 37 | 578+0 | 58/311 | 201/136 | 27/0 | 1056 | 2884/3477 |
| SND24 | 128: 37 40 42 25 25 | 805+0 | 0/187 | 400/195 | 187/0 | 947 | 2586/3118 |
| SND25 | 0: 32 32 | 483+0 | 93/76 | 98/98 | 76/0 | 804 | 2196/2647 |
| SND26 | 0: 37 | 683+0 | 154/298 | 200/143 | 0/0 | 896 | 2447/2950 |
| SND27 | 0: 25 37 49 | 302+18 | 119/11 | 0/0 | 0/0 | 1024 | 2796/3371 |
| SND28 | 0: 34 | 805+0 | 228/214 | 379/220 | 0/0 | 1919 | 5240/6318 |
| SOUTH | 0: 49 | 1119+0 | 136/224 | 500/389 | 0/0 | 3075 | 8397/10124 |
| STREET1 | 0: 25 25 | 944+0 | 172/354 | 154/632 | 354/0 | 3839 | 10483/12639 |
| STREET2 | 0: 13 13 | 844+0 | 136/176 | 8/220 | 176/0 | 2048 | 5593/6743 |
| STREET3 | 0: 49 52 56 37 | 1881+0 | 304/389 | 455/303 | 417/240 | 2304 | 6292/7586 |
| TITLE | 8: 25 37 40 44 47 | 1548+25 | 223/290 | 386/104 | 291/107 | 2217 | 6054/7299 |

## Arrangement limits

- Of the 3,390 attacks omitted by the earlier arrangement, 3,361 now
  play on FM, 28 on PSG tones and one on the TITLE kick. Another 35
  attacks moved from FM to PSG. Across all first loops this gives
  28,974 FM and 63 PSG pitched attacks and 853 pitch changes.
- The seventh FM part uses operators 3 and 4 of channel 3. Its pitch and
  gates are independent; only the first pair has feedback. FM6 remains
  masked while the DAC plays samples. The patches approximate OPL additive
  synthesis, envelopes and waveforms. The YM and PSG register rounding
  errors are below 1.25 and 6.01 cents respectively for these tables.
- TITLE requests instrument 207 on channel 8, outside the 128-entry bank.
  The desktop probe and cartridge keep default instrument 8, mapping the
  tick-8 attack to a kick. PSG1 plays the arpeggio. PARKER and SND27 use
  PSG1 and PSG2 for harmony. PSG0 stays available for menu clicks.
- Of 13,798 percussion attacks, 431 coincide with another attack on the
  same PSG lane across DEALER, GLUDO, MALOYA, SND22 and SND24. These play
  the stronger accent once. PSG envelopes use short frame-based decays.
