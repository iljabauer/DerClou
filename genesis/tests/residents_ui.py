#!/usr/bin/env python3
"""Play the pub waits in Genesis Plus GX using only six-button pad input.

Run python3 -B genesis/tests/residents_ui.py --hz 60 and repeat at 50 Hz.
Requires the matching project's converted residents_data.h and symbol.txt.
"""

import argparse
from pathlib import Path
import re
import struct

import cartridge as gx
from cartridge import check
from longplay import console, taps
from password_ui import Panel, type_code


# Portable B2 passwordDecode(V1_KIOSK), c.rng = 66670 (walk.c:visitors),
# c.minute = 600-18 or 1290-18, passwordEncode(&c, code). The route to
# Fat Man's costs 10 + 8 minutes. Both inputs use the same gameplay draws.
DAY = 'EJAEAACBDQAAAAAEVQWCWEXGZCAE4J2SGM6HL9ACAWU6AJD9SLSD6EMWVNQH3KW7UWTBL2SYELHKV36NJRJBV'
NIGHT = 'EJAEAACBDQAAAAAEVQWCWEXGZCAE69ASGM6HL9ACAWU6AJD9SLSD6EMWVNQH3KW7UWTBL2SYELHKV36NJRJ85'
MALOYA = (9814, 0)  # Holland Street
DOIL = (9845, 4)    # pub host
PUB = (9840, 4)     # Justin White
WALRUS = (9840, 49)
RECEPTION = (9844, 48)


def placements(header):
    # Read the converted TCMAIN tokens independently of the running game.
    source = header.read_text(encoding='ascii')

    def array(name):
        body = source.split(name + '[] = {', 1)[1].split('};', 1)[0]
        return list(map(int, re.findall(r'\d+', body)))

    pairs = array('places')
    places = [(9801 + i, location) for i, location in zip(pairs[::2], pairs[1::2])]
    initial = [places[token] for token in array('initialPlaces')]

    def ordered(*newest):
        # A move replaces the person's old relation. Compare the entire
        # ordered list, including residents elsewhere and the zero tail.
        moved = {person for person, _ in newest}
        expected = [*newest, *(p for p in initial if p[0] not in moved)]
        return bytes(places.index(p) for p in expected).ljust(57, b'\0')

    return ordered


def expect(game, minute, rng, tokens, label):
    data = gx.campaign(game)
    days, minute = divmod(minute, 1440)
    clock = struct.unpack_from('>IH', data, 720)
    actual = struct.unpack_from('>I', data, 886)[0]
    check(clock == (712897 + days, minute), f'{label}: clock {clock}')
    check(actual == rng, f'{label}: RNG {actual:#x}, expected {rng:#x}')
    check(data[890:947] == tokens, f'{label}: placements {data[890:947]!r}, expected {tokens!r}')


def visit(game, title, ordered, *, overnight=False):
    panel = Panel(title)
    start = 1290 if overnight else 600
    type_code(game, panel, NIGHT if overnight else DAY)
    game.tap('start', wait=85)
    expect(game, start-18, 66670, ordered(), 'V2 hotel')

    # xorshift32: each journey consumes two movement draws and 52 interrupt
    # rolls. The wait draws (9812,9853), (9840,9834), (9840,9858). Only
    # Justin roams from these pairs after the first job. See desktop/residents.py
    # for his 720/721 boundary and overnight change of preference.
    taps(game, 'DAA')
    expect(game, start-8, 0xa1418b21, ordered(MALOYA), 'Holland Street')
    taps(game, 'U2A')
    regular = ordered(DOIL, MALOYA)
    expect(game, start, 0x34792c51, regular, 'pub')

    # An immediate hour, then one second between hours plus panel transfers.
    # Sample while still holding C; screen() itself releases the pad.
    game.frames(game.hz, 'c')
    expect(game, start+60, 0xe971501b, regular, 'quiet first hour')
    game.frames(20, 'c')
    second = WALRUS if overnight else PUB
    expect(game, start+120, 0x910ad120, ordered(second, DOIL, MALOYA), 'hour two')
    if overnight:
        game.frames(game.hz, 'c')
    hour = 3 if overnight else 2
    now = start + 60*hour
    rng = 0xfce076ce if overnight else 0x910ad120
    arrival = ordered(PUB, DOIL, MALOYA)
    expect(game, now, rng, arrival, 'Justin arrived')
    game.frames(2*game.hz, 'c')
    game.frames(game.hz)
    expect(game, now, rng, arrival, 'held C and release must not skip the notice')
    panel.capture(game, 'arrival')
    panel.text(256, 145, '00:30' if overnight else '12:00', panel.paper, 6)
    panel.text(46, 169, 'Es ist wieder jemand gekommen.', panel.gold, 6)
    panel.text(46, 185, f'Warten: {hour:02}/16', panel.paper, 6)
    panel.text(48, 210, 'Weiter warten', panel.paper, 6)
    panel.text(160, 210, 'Anhalten', panel.paper, 6)

    if overnight:
        # Stop on the notice. B should only return to the pub menu.
        game.tap('b', wait=35)
        expect(game, now, rng, ordered(DOIL, PUB, MALOYA), 'stopped at 00:30')
    else:
        # A fresh C continues the same wait. Justin departs at 13:00.
        game.frames(20, 'c')
        expect(game, 780, 0xfce076ce, ordered(WALRUS, DOIL, MALOYA), 'departure')
        panel.capture(game, 'continued wait')
        panel.text(256, 145, '13:00', panel.paper, 6)
        panel.text(88, 210, 'loslassen: Warten abbrechen 03/16', panel.paper, 6)
        game.frames(35)
        expect(game, 780, 0xfce076ce, ordered(DOIL, WALRUS, MALOYA), 'released C')

    pub = gx.campaign(game)
    game.tap('b', wait=55)
    gx.same_campaign(pub, gx.campaign(game), 'B stays in the pub')
    # The first draw on the way home moves Luthmilla to the Walrus by
    # day or to the grave at night. Hosts move to the front on arrival.
    moved = ((9842, 23 if overnight else 49), DOIL, PUB if overnight else WALRUS)
    left = now if overnight else 780
    taps(game, 'A')
    expect(game, left+15, 0x21218107, ordered(MALOYA, *moved), 'Holland from pub')
    taps(game, 'A')
    lobby = ordered(RECEPTION, MALOYA, *moved)
    expect(game, left+23, 0xfb38fa2c, lobby, 'hotel lobby')
    taps(game, 'AB')
    expect(game, left+26, 0xd6c0f1cd, lobby, 'room to checkpoint')
    saved = gx.campaign(game)
    code = gx.password(game)
    game.tap('b', wait=55)
    check(game.screen() == title, 'hotel did not return to title')
    return code, saved


def run(core, rom, symbols, hz):
    ordered = placements(symbols.parent.parent / 'inc/residents_data.h')
    with console(core, rom, symbols, hz) as (game, title):
        initial = gx.campaign(game)
        day = visit(game, title, ordered)
        night = visit(game, title, ordered, overnight=True)
    for label, (code, saved) in [('13:26 hotel', day), ('00:56 hotel', night)]:
        with console(core, rom, symbols, hz) as (game, title):
            gx.same_campaign(initial, gx.campaign(game), 'cold boot')
            gx.enter(game, code)
            gx.same_campaign(saved, gx.campaign(game), label + ' V3 cold restore')
            game.tap('b', wait=55)
            check(game.screen() == title, 'restored hotel did not return to title')
    print(f'{hz} Hz: Justin at noon, continue to 13:00 departure, 23:30 Walrus to '
          '00:30 pub, stop, placements, RNG and 13:26 / 00:56 hotel cold restores OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
