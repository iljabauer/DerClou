#!/usr/bin/env python3
"""Play Victoria Station through Sabien's Starford epilogue in Genesis Plus GX.

Run python3 -B genesis/tests/sabien.py --hz 60 and repeat with --hz 50.
Only the six-button pad drives play, including all password round trips.
"""

import argparse
from pathlib import Path
import struct
import sys
import textwrap

import cartridge as gx
import longplay
from cartridge import check
from longplay import taps

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools/genesis'))
from convert_art import read_ilbm
from convert_dialogue import draw, PAPER
from convert_story import sections


def scenes(game, *events):
    # Campaign starts with NarrativeHistory.count, in V1 TCSTORY.PC order.
    history = struct.unpack_from('>131H', gx.campaign(game))
    for index in events:
        check(history[index] == 1, f'expected story event {index} once, got {history[index]}')


def restore(game, title):
    before = gx.campaign(game)
    code = gx.password(game)
    game.tap('b', wait=55)
    check(game.screen() == title, 'hotel did not return to title')
    gx.enter(game, code)  # includes reopening the password and comparing every character
    after = gx.campaign(game)
    check(after == before, f'password changed campaign state: {code}')
    return code


def birthday(game, title, symbols):
    """Visit the Walrus after the reunion, before the eighth job."""
    from grave import Screen, residents
    panel = Screen(title)
    taps(game, 'DAADAU4AUA')  # taxi to Watling Street, then the Walrus
    before = gx.arrival(game, 1095, 0x29eb2d03, day=713024, money=140)
    gx.contact_order(before, (45, *gx.MALOYA_ORDER))  # Sabien was introduced last
    guests = ((9824, 'Mary Bolton'), (9821, 'Dan Stanford'), (9840, 'Justin White'),
              (9825, 'Eric Pooly'), (9844, 'Ben Riggley'))
    for _, name in guests:
        panel.capture(game, name)
        panel.heading(name, 80)
        panel.text(80, 160, 'Alles Gute zum Geburtstag, Matt.', panel.paper, 6)
        gx.same_campaign(before, gx.campaign(game), 'guests moved before the last page')
        taps(game, 'A')
    taps(game, 'A')
    data = gx.arrival(game, 1343, 0x3f03c00e, day=713024, money=140)
    scenes(game, 99)
    invited = [person for person, _ in reversed(guests)]
    check([p for p, loc in residents(data, symbols) if loc == 49 and p in invited] == invited,
          'wrong guest placement order at the Walrus')
    taps(game, 'ADAD2AAAB')  # Watling → taxi home
    gx.arrival(game, 1394, 0x35d5991a, day=713024, money=140)
    print(f'{game.hz} Hz: five birthday greetings and Walrus placements OK', flush=True)


def london(game, title, code, before, symbols=gx.SYMBOLS):
    gx.enter(game, code)
    gx.same_campaign(before, gx.campaign(game), 'Tante Emma cold restore')
    for number, job in enumerate(longplay.JOBS, 3):
        strike = longplay.start_job(game, number, job)

        # Same loot and crew as longplay, different dates and follow-ups.
        if number == 6:
            job = job._replace(pages=7, day=713003, minute=275, rng=0x00f96779)
        elif number == 7:
            job = job._replace(pages=3, day=713024, minute=593, rng=0xeb78ae93)
        elif number == 8:
            job = job._replace(day=713045, minute=253, rng=0x3324252c)
        elif number == 9:
            longplay.flight(game, True)
            scenes(game, 102, 103)  # explosion and decision to visit Sabien
            # The room behind the choice animates independently.
            choice = game.screen()[-80*320*game.pixel_size:]
            game.tap('down', wait=55)
            check(not game.screen().endswith(choice), 'missing family ending choice')
            game.tap('up', wait=55)
            check(game.screen().endswith(choice), 'could not reselect "Das kann ich nicht."')
            job = job._replace(day=713538, minute=694, rng=0x81ba50c1)
        longplay.finish_job(game, number, job, strike)

        if number == 5:
            # London visits: Lisson Grove, hotel dream, Rosenblatt at Victoria,
            # then the Walrus. Visiting the police first would trigger the raid.
            taps(game, 'DAADAA')  # taxi to Lisson Grove
            taps(game, 'A10')  # enter Sabien's flat and finish the visit
            taps(game, 'DAR4UAAA')  # taxi back to Holland, enter the hotel room
            taps(game, 'A11')  # includes a fresh A for the dream sleep still
            game.tap('a', wait=115)  # advance residents overnight during the dream
            taps(game, 'AUA3')  # walk from Holland to Victoria and meet Rosenblatt
            taps(game, 'ADAU2AUA6')  # Holland → Watling → Walrus, dismiss the kiss
            taps(game, 'ADAD2AAAB')  # Watling → taxi home
            scenes(game, 84, 85, 87, 88, 90)
            gx.arrival(game, 855, 0xafb390bf, day=712982, money=job.money)
        elif number == 6:
            scenes(game, 91, 92)
            check(gx.campaign(game)[867] == 1, 'missing tombola present')
            taps(game, 'ADAU2AAA')  # dinner ends at the Walrus; taxi home
            taps(game, 'A9')  # rainy evening in the hotel room, including sleep
            game.frames(130)
            scenes(game, 95)
            taps(game, 'B')
            gx.arrival(game, 616, 0x5f89c7cc, day=713004, money=job.money)
        elif number == 7:
            scenes(game, 97)
            taps(game, 'DAADARA3')  # taxi to Lisson Grove, reunion inside
            scenes(game, 98)
            taps(game, 'DAR3UAAAB')
            gx.arrival(game, 1049, 0x8a6980d6, day=713024, money=job.money)
            taps(game, 'U')
            birthday(game, title, symbols)
        elif number == 8:
            check(not gx.campaign(game)[868], 'inLove set before the walk')
            taps(game, 'DAADARA2')  # this time the walk starts on arrival
            check(gx.campaign(game)[868] == 1, 'walk did not set inLove')
            taps(game, 'DAR3UAAAB')
            gx.arrival(game, 559, 0x5008fd5f, day=713045, money=job.money)
        code = restore(game, title)
        if number == 8:
            scenes(game, 85, 87, 88, 90, 91, 92, 97, 98, 99, 100)
            print(f'{game.hz} Hz: Sabien walk restored: {code}', flush=True)
        elif number == 9:
            scenes(game, 100, 103, 104, 108)  # walk, decision, confession, Southampton
            print(f'{game.hz} Hz: confession and Southampton restored: {code}', flush=True)
    return code, gx.campaign(game)


def narration(game, frame, paper, key, page=0):
    # Compare visible letters against the original German script and MENU.FNT.
    # Ignore core-specific RGB packing, the portrait and the moving background.
    lines = textwrap.wrap(' '.join(sections('STORY_1D')[key]), 38)
    panel = draw(read_ilbm('MENU.FNT', indexed=True), 'MATT STUVYSUNT',
                 lines[4*page:4*page+4], 'A Weiter  START Abspann  B Zum Titel')
    pixels = memoryview(frame).cast('H' if game.pixel_size == 2 else 'I')
    for y in range(16, 58):
        start = (144 + y) * 320
        visible = [p == paper for p in pixels[start+80:start+312]]
        check(visible == [p == PAPER for p in panel[y][80:312]],
              f'{key} page {page+1}: unexpected text at row {y}')


def solo_preview(game, title, style):
    game.tap('right', 'down', 'a', wait=55)
    solo = []
    for i in range(2):
        solo.append(game.screen())
        narration(game, solo[-1], style.paper, 'ST_28_OLD_0', i)
        game.tap('a', wait=55)
    solo.append(game.screen())
    narration(game, solo[-1], style.paper, 'ST_29_OLD_0')
    game.tap('start', wait=55)
    roll = game.screen()
    style.footer(roll, 'solo credits')
    game.tap('b', wait=55)
    check(game.screen() == title, 'solo preview did not return to title')
    return solo, roll[-16*320*game.pixel_size:]


def ending(game, title, style, solo, footer):
    data = gx.campaign(game)
    check(data[807] and data[865] == 7 and data[868] == 1,
          f'expected completed Starford with Sabien, got ending {data[865]}')
    # Let the 9 + 9 + 7 second cues advance automatically.
    for i in range(2):
        frame = game.screen()
        narration(game, frame, style.paper, 'ST_27_OLD_0', i)
        check(frame != solo[i], f'Sabien page {i+1} matches solo')
        game.frames(9 * game.hz - 1)
    check(game.screen() == solo[2], 'missing shared ST_29_OLD_0 panel')
    game.frames(9 * game.hz)
    roll = game.screen()
    game.frames(game.hz)
    moved = game.screen()
    check(roll.endswith(footer) and moved.endswith(footer) and moved != roll,
          'expected scrolling credits with the solo credit controls')
    game.frames(9 * game.hz, 'a')  # accelerate the rest of the roll
    card = game.screen()
    style.footer(card, 'end card')
    check(card != title and not card.endswith(footer), 'missing end card')
    game.frames(7 * game.hz)
    check(game.screen() == title, 'end card did not return to title')
    print(f'{game.hz} Hz: ST_27 distinct from solo, ST_29, credits, end card and title OK')


def run(core, rom, symbols, hz):
    codes, before = longplay.first_two_jobs(core, rom, symbols, hz)
    with longplay.console(core, rom, symbols, hz) as (game, title):
        title = gx.unlock(game, title)
        style = gx.PanelStyle(title)
        solo, footer = solo_preview(game, title, style)
        code, south = london(game, title, codes[-1], before, symbols)
    with longplay.console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, code)
        gx.same_campaign(south, gx.campaign(game), 'Sabien Southampton cold restore')
        world = longplay.world_offset(symbols)
        # Sleep once from the Tower menu. Going straight to the Tower
        # after the birthday visit leads to a Starford radio alarm at 2054.
        taps(game, 'D3ADAU3')
        rested = gx.arrival(game, 963, 0x5e2dda85, day=713538, money=4790)
        check(rested[726:728] == south[726:728] and rested[871] == 15,
              'sleep restarted the first Southampton stay')
        longplay.tower(game, world)
        taps(game, 'A15')
        code = restore(game, title)
        data = gx.arrival(game, 1390, 0x31631dc4, day=713538, money=4790)
        check(data[864:866] == bytes([4, 0]) and data[868] and not data[870],
              'expected Starford with Sabien and without the Crown')
        print(f'{hz} Hz: Tower tick 2120, Starford restored: {code}', flush=True)
        longplay.starford(game, world, (0, 45, 21, 34))
        gx.arrival(game, 1407, 0x006fbf94, day=713538, money=4790)
        print(f'{hz} Hz: Starford tick 6090, 17 calls OK', flush=True)
        ending(game, title, style, solo, footer)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
