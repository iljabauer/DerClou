"""Six-button GX replay from the synthetic check-story --hotel password."""
import argparse
import struct

import cartridge as gx
from grave import Screen, residents
from longplay import console, taps


HOTEL = ('RSAAAD9ASAAAAJSAAEAAWAAAAAAAAAACBAWCSAXLLXJXABAEAAAJFAAAAAAAAAAAAAAAAA'
         'U2AUSAAANSADAABZEJTWGAAAWRACV2NANAGEFD2AABT2WS52AAAAAAAFVVMBRMDN')


def dossier(game, panel, name, knowledge, strike, offset, owned):
    before = gx.campaign(game)
    gx.check(before[offset:offset+4] == bytes([knowledge, strike, owned, 0]), name)
    for route in ('', 'RL'):
        if route:
            taps(game, route)
        panel.capture(game, name)
        panel.text(52, 157, name, panel.gold, 6)
        for i, n in enumerate((knowledge, strike)):
            panel.text(268-6*len(str(n)), 166+9*i, str(n), panel.gold, 6)
        gx.same_campaign(before, gx.campaign(game), name)
    taps(game, 'B')


def run(hz, core=gx.CORE, rom=gx.ROM, symbols=gx.SYMBOLS):
    with console(core, rom, symbols, hz) as (game, title):
        panel = Screen(title)
        gx.enter(game, HOTEL)
        order = bytes([39, 13, 24, 23, 43]).ljust(57, b'\0')
        gx.check(gx.campaign(game)[1280:] == order, 'V7 introductions')
        taps(game, 'DADAAA')  # lobby, room, read Matt's message
        dossier(game, panel, 'Buckingham Palace', 255, 5, 832, 1)
        taps(game, 'ADAAD3AC')  # Holland, taxi, Watling, police, skip to dossier
        dossier(game, panel, 'Tower of London', 175, 0, 800, 0)
        taps(game, 'UA')  # Watling to Walrus
        before = gx.campaign(game)
        for name in ('Justin White', 'Eric Pooly', 'Ben Riggley'):
            panel.capture(game, name)
            panel.heading(name, 80)
            panel.text(80, 160, 'Alles Gute zum Geburtstag, Matt.', panel.paper, 6)
            gx.same_campaign(before, gx.campaign(game), 'uncommitted guest moves')
            taps(game, 'A')
        taps(game, 'A')
        data = gx.campaign(game)
        gx.check(data[1280:] == order, 'greetings changed introduction order')
        people = [person for person, loc in residents(data, symbols) if loc == 49]
        gx.check([i for i in people if i in (9844, 9825, 9840)] == [9844, 9825, 9840],
                 f'guest placement order: {people}')
        gx.check(struct.unpack_from('>H', data, 198)[0] == 1, 'birthday count')
        taps(game, 'ADADAAABB')  # Watling, taxi, Holland, lobby, room, title
        gx.check(game.screen() == title, 'return to title')
        print(f'{hz} Hz: Palace 255/5, Tower 175/0, three greetings and guest placements OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
