# German Profi picture inventory

Run `python3 -B tools/genesis/picture_inventory.py` from the repository root.
It reads `gamedata/`, `src/` and the Python converters directly. No build
or earlier ROM is needed. The four UTF-8 tables go to `build/genesis/pictures/`
by default; pass a directory to change it.

- `pictures.tsv`: all 253 `PICT.LST` rows, source crop `(sx,sy,w,h)`, desktop
  destination `(x,y)`, cartridge use, layer order and named `TCMAIN.DAT` objects.
- `locations.tsv`: 82 `LOCATION.LST` names, patched `TCSTORY.PC` events,
  `ANIMD.TXT` pictures and animation collections, entry maps and building IDs.
- `collections.tsv`: 179 `COLL.LST` rows and five unlisted files. Join by
  collection index. `PICT_rows` and `ANIMD_keys` are independent references.
- `scripts.tsv`: 79 direct `gfxShow` and `PlayAnim` calls in the desktop C
  sources. Blank picture fields leave the runtime expression for review:
  follow `NODE_NAME` through locations and `PictID` through objects.
  This source index includes conditional code such as the demo in `invest.c`.
  For linked data use `genesis/tests/picture_banks.py` after building.

## Reading the numbers

Pictures and collections count **records from one**, skipping comments.
Locations count from zero. Never key by the printed picture number:
rows 56/57 both say 56 (Herbert Briggs/Tony Allen); 66/67 both say 66
(Lucas Grull/Jack Motart). Each pair uses different `FACES1` cells.
Collections 141 and 146 both name `OBJECTE1`. Pictures 8/141 share WALRUS;
220/164 share THEEND with different destinations.

The cartridge has 67 street/story maps including 38 animated streets
(207 poses), 134 portrait-sized crops and 13 models for 27 cars. The
portrait bank includes 49 loot records sharing 39 pictures (177–210,
222, 242–245). For example, 9603 Juwelen and 9634 Der Ring des Abtes
both use 179 from OBJECTS2. The animated intro is a separate sequence.

## Scene key

`+` adds a layer to the preceding picture. Times are desktop 60 Hz ticks.

| Scene | Picture order and cartridge treatment |
|---|---|
| Organization / entering a building | 3 ORGANISA / 154 AUTOMAP with 25 starting floors, revealed by knowledge. The kiosk keeps façade 135. The grave and post train have their own scenes. LOOK uses the interactive floors. |
| Pub / Walrus | 140+170 whisky; 141+172 birthday; 141+157 kiss for 180 with Sabien's music, then 141. |
| Victoria Station | 150+166 newspaper after job three, then 150. The desktop record is empty and draws nothing. The supplied 80×64 ZEITUNG at (120,60) is inferred. |
| Police | 161+162 cracks, then +153 Gludo; 161+169 prison, then +221 Dart with a palette change. |
| Hotel | 173+175 telephone; 173+212 Sleep pose 0 at (100,30), ten ticks per game minute; 173+174 suitcase for 150. Restore 173. |
| Garage / parking | 26 with paint or repair pose 0 over the car; 27+176 Jaguar for 150, then `Explo1` pose 4 for 200 and `Explo2` pose 0 for 260. One blast at the first flash. |
| Burglary | ACTION 217 waits for acknowledgement at Seniorenheim. Emergency flight adds 213 then 215 for 80 each. Successful building escape adds 211 for 120. |
| Walk / endings | 158+165 walk, then 158; 168 Mafia; 163+152 family, then +164 until advance; 224 COMING in the Starford epilogue. |

## Exceptions

- The 181 files in `PICTURES/` include fonts, SPOT, floor and actor sheets.
  Unbound collection 84 `REZEPTIO.ANI` is missing; 138 `LEER` is a placeholder.
  Neither has a PICT or ANIMD reference. Apart from 166, 14 picture rows
  are empty. Tool 9528 specifies no picture. Cells 73, 96 and 119 and
  alternate Southampton 227 are converted without a Profi scene assignment.
- The 16 BUBBLE/MENU rows use the German panel layout. The police report
  summarizes pursuit; the desktop car chase display in `tcCalcCarEscape`
  is omitted. Cars appear in the garage, parking lot and Information.
- Palette fitting and tile alignment affect the result. Garage poses move
  from (60,50) to (64,48); the scene clips six whisky lines at y=140.
  FACES2 rows 73/74 read the only available strip. Short FACES3/FACES5
  sheets get a transparent last line. The story animations above use
  selected stills; ordinary London animations keep their cycles.
