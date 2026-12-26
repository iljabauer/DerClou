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


def london(game, title, code, before):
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
            job = job._replace(day=713044, minute=1298, rng=0xdb9b31b2)
        elif number == 9:
            taps(game, 'A20')  # police report through to ST_18_MATT_0
            scenes(game, 102, 103)  # explosion and decision to visit Sabien
            # The room behind the choice animates independently.
            choice = game.screen()[-80*320*game.pixel_size:]
            game.tap('down', wait=55)
            check(not game.screen().endswith(choice), 'missing family ending choice')
            game.tap('up', wait=55)
            check(game.screen().endswith(choice), 'could not reselect "Das kann ich nicht."')
            job = job._replace(pages=29, day=713541, minute=451, rng=0xbbe47d4b)
        longplay.finish_job(game, number, job, strike)

        if number == 5:
            # London visits: Lisson Grove, hotel dream, Rosenblatt at Victoria,
            # then the Walrus. Visiting the police first would trigger the raid.
            taps(game, 'DAADAA')  # taxi to Lisson Grove
            taps(game, 'A10')  # enter Sabien's flat and finish the visit
            taps(game, 'DAR4UAAA')  # taxi back to Holland, enter the hotel room
            taps(game, 'A10')
            game.tap('a', wait=115)  # advance residents overnight during the dream
            taps(game, 'AUA3')  # walk from Holland to Victoria and meet Rosenblatt
            taps(game, 'ADAU2AUA5')  # Holland → taxi to Watling → Walrus
            taps(game, 'ADAD2AAAB')  # Watling → taxi home
            scenes(game, 84, 85, 87, 88, 90)
            gx.arrival(game, 855, 0xafb390bf, day=712982, money=job.money)
        elif number == 6:
            scenes(game, 91, 92)
            check(gx.campaign(game)[867] == 1, 'missing tombola present')
            taps(game, 'ADAU2AAA')  # dinner ends at the Walrus; taxi home
            taps(game, 'A8')  # rainy evening in the hotel room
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
        elif number == 8:
            check(not gx.campaign(game)[868], 'inLove set before the walk')
            taps(game, 'DAADARA2')  # this time the walk starts on arrival
            check(gx.campaign(game)[868] == 1, 'walk did not set inLove')
            taps(game, 'DAR3UAAAB')
            gx.arrival(game, 164, 0x3d81997c, day=713045, money=job.money)
        code = restore(game, title)
        if number == 8:
            scenes(game, 85, 87, 88, 90, 91, 92, 97, 98, 100)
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
        code, south = london(game, title, codes[-1], before)
    with longplay.console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, code)
        gx.same_campaign(south, gx.campaign(game), 'Sabien Southampton cold restore')
        world = longplay.world_offset(symbols)
        longplay.tower(game, world)
        taps(game, 'A15')
        code = restore(game, title)
        data = gx.arrival(game, 878, 0x51c50d6d, day=713541, money=4790)
        check(data[864:866] == bytes([4, 0]) and data[868] and not data[870],
              'expected Starford with Sabien and without the Crown')
        print(f'{hz} Hz: Tower tick 2120, Starford restored: {code}', flush=True)
        longplay.starford(game, world, (0, 38, 13, 34))
        gx.arrival(game, 895, 0x84ad7955, day=713541, money=4790)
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
