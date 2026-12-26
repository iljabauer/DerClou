#!/usr/bin/env python3
"""Play through the opening, compare the first PLAN requests and cold-restore them."""

import argparse
import struct

import cartridge as gx
from crown import addresses, ram
from information_ui import CampaignClock, Panel
from longplay import console, taps
from lookout import hud
from password_ui import read_ilbm


PUB = 'A11DA10U2A14'  # Goldberg, Mami, Briggs, kiosk and Fiat
FRANK = 'A8YA6BA3DA10U2A15DA4'  # hire before Briggs; take Dan's first ride
PAID = 'A9DA4DA4DAD3AUA3DAUA6DAU2A10AU2A15DA'  # badge, Danner, pay for room
TOOLS = 'AD2ADAD3A2U3A2DA2DA2BUADAD2A9B'  # Watling, Mary's four tools and home
SELL = FRANK + 'D5AUAUADA3'  # parking, Handel, sell the 1940 Fiat
HOME = 'DADAD3A9B'
ROUTES = {
    'early': PUB + 'A9B',
    'refuse': PUB + 'YA2DA3DA2BA9B',  # decline Richard's cut
    'shop': FRANK + 'R' + TOOLS,
    'paid': PAID + 'D3' + TOOLS,
    'sold': SELL + 'B' + HOME,
    'trade': SELL + 'AD3ADAADA' + HOME,  # buy the 1936 Fiat
}
# Newest first, as in the V7 password. These are person IDs; convert to
# offsets only when comparing Campaign.met. The trade revisits Marc.
ORDER = {
    'early': (9825, 9805, 9844),
    'refuse': (9825, 9845, 9805, 9844),
    'shop': (9825, 9824, 9821, 9805, 9844, 9814),
    'paid': (9825, 9824, 9805, 9817, 9822, 9821, 9844),
    'sold': (9825, 9821, 9805, 9844, 9814),
    'trade': (9825, 9821, 9805, 9844, 9814),
}


def compare(name, game, rows, scene_ids):
    states = [r[1:] for r in rows if r[0] == name]
    i = next(i for i, r in enumerate(states) if r[0] == 'request' and r[9] == '1')
    request = states[i][1:]
    j = next(j for j in range(i+1, len(states)) if states[j][0] == 'town')
    details = states[i+1:j]
    fields = {r[0]: r[1:] for r in details}
    data = gx.arrival(game, int(request[3]), int(request[18], 16),
                      day=int(request[2]), money=int(request[4]))
    gx.check(data[1082:1195] == bytes(113), f'{name}: learned skills before the first job')
    gx.contact_order(data, tuple(person - 9801 for person in ORDER[name]))
    visits = struct.unpack_from('>131H', data)
    history = [f'{scene}:{n}' for scene, n in zip(scene_ids, visits) if n]
    gx.check(history == fields['history'], f'{name}: scene history {history}')
    gx.check(list(data[859:861]) == list(map(int, request[5:7])) and
             list(data[510:512]) == list(map(int, request[12:14])) and
             data[728:732] == bytes([255, 5, 1, 0]) and data[861:863] == bytes([100, 0]),
             f'{name}: room, offers, share or kiosk')
    tools, cars = struct.unpack_from('>2I', data, 270)
    gx.check(tools == sum(1 << (int(t) - 9501) for t in fields['tools']), f'{name}: tools')
    gx.check(cars == sum(1 << (int(r[1])-1) for r in details if r[0] == 'car' and r[2] == '1'),
             f'{name}: owned cars')
    for row in details:
        if row[0] == 'car':
            start = 947 + 5*(int(row[1])-1)
            gx.check(data[start:start+5] == bytes(map(int, row[6:11])), f'{name}: car {row[1]}')
    gx.check(int.from_bytes(data[840:851], 'little') == sum(1 << int(t) for t in fields['taxis']),
             f'{name}: taxi destinations')
    flags = {}
    for entry in fields['contacts']:
        person, bits, known, _ = entry.split(':')
        flags[int(person)] = sum(int(bit) << n for n, bit in enumerate(bits[:4], 1))
        gx.check(data[280 + 4*(int(person)-9801)] == int(known), f'{name}: sympathy for {person}')
    for j in range(58):
        gx.check(data[281+4*j] & 30 == flags.get(9801+j, 0), f'{name}: contact {9801+j}')
    return data


def leave_planner(game, glyphs):
    # Both tracks must be available immediately, including after a cold restore.
    game.expect(gx.START, 'empty kiosk plan with Frank')
    frame = game.screen()
    hud(frame, glyphs, 1, 0, 'PLANUNG')
    hud(frame, glyphs, 11, 0, 'Matt Stuvysunt')
    taps(game, 'CA')
    game.expect(gx.START, 'switch to Frank at tick zero')
    hud(game.screen(), glyphs, 11, 0, 'Frank Maloya')
    taps(game, 'B')  # leave on Frank's empty track


def check_mission(game, car, driver):
    # 68000 Mission: 44-byte plan, eight tracks, four people, car, crew.
    address, = addresses(gx.SYMBOLS, 'mission')
    m = ram(game, address & 65535, 374)
    data = gx.campaign(game)
    gx.check(struct.unpack_from('>I', m)[0] == 509000 and m[12:15] == bytes([2, 0, 0])
             and m[372] == 1, 'expected a prepared two-person kiosk job')
    gx.check(struct.unpack_from('>I5HBB', m, 348) == (509000, 9801, driver, 0, 0, driver, car, 0),
             'selected crew, driver or car')
    gx.check(m[4:8] == data[270:274] and m[40:44] == data[886:890], 'live tools or RNG')
    start = 947 + 5 * (car - 1)
    gx.check(m[342:346] + m[338:339] == data[start:start+5] and m[346] == 2,
             'getaway car condition, paint or seats')
    people, = addresses(gx.SYMBOLS, 'marketPeople')
    rom = gx.ROM.read_bytes()
    for slot, person in enumerate((9801, driver)):
        gx.check(struct.unpack_from('>I', m, 44 + 20*slot)[0] == person and
                 m[204 + 30*slot + 15] == data[280 + 4*(person-9801)], 'track or sympathy')
        base, current = people + 30*(person-9801), 204 + 30*slot
        gx.check(m[current+19] == data[1195+person-9801] == rom[base+19],
                 f'{person}: initial police recognition')
        gx.check(m[current+22:current+29] == rom[base+22:base+29] and
                 m[current+8] == rom[base+8] and m[current+18] == rom[base+18],
                 f'{person}: initial skills, health or panic')


def organize(name, game, rows, before, glyphs, title):
    # No car blocks entry. All exits from an entered organization cost one
    # AddVTime, including leaving the crew menu without an eligible driver.
    clock = CampaignClock(game)
    inputs = {'sold': 'AA', 'shop': 'A2ABDAAB', 'trade': 'A2B'}
    taps(game, inputs.get(name, 'A2SABSB'))
    charges = [r for r in rows if r[:2] == [name, 'charge']]
    if name != 'sold':
        clock.advance(443)
        gx.check((clock.day, clock.minute, clock.rng) ==
                 (int(charges[0][5]), int(charges[0][6]), int(charges[0][9], 16)),
                 f'{name}: SDL exit time/RNG')
    else:
        gx.check(not charges, 'sold: SDL unexpectedly charged for failed entry')
    clock.verify(game, f'{name}: cancelled organization')
    if name not in ('shop', 'trade'):
        return gx.password(game), bytes(clock.data), None
    org = next(r[2:] for r in rows if r[:2] == [name, 'org'] and r[4] == '5')
    car, driver, share = map(int, (org[4], org[5], org[8]))
    taps(game, 'A2')
    # Picture 3 uses just four shades. Compare the entire crew backdrop in
    # the VDP's three-bit channels, including after the driver chooser.
    panel = Panel(title)
    panel.capture(game, f'{name}: crew')
    shifts = (13, 8, 2) if game.pixel_size == 2 else (21, 13, 5)
    backdrop = panel.pixels[:320*140]
    actual = bytes((pixel >> shift) & 7 for pixel in backdrop for shift in shifts)
    expected = bytes(c for row in read_ilbm('ORGANISA') for pixel in row for c in pixel)
    gx.check(actual == expected, f'{name}: wrong organization picture')
    taps(game, 'DAA')
    panel.capture(game, f'{name}: agency share')
    gx.check(panel.pixels[:320*140] == backdrop, f'{name}: crew backdrop not restored')
    panel.text(160, 193, 'Matt', panel.paper, 6)
    panel.text(250, 193, f'{share}%', panel.gold, 6)
    clock.verify(game, f'{name}: unconfirmed selection')
    taps(game, 'S')
    clock.data[281 + 4*(driver-9801)] |= 16  # MARKET_CREW
    clock.verify(game, f'{name}: selected Frank')
    check_mission(game, car, driver)
    leave_planner(game, glyphs)
    clock.advance(443)
    clock.verify(game, f'{name}: leaving editor')
    return gx.password(game), bytes(clock.data), (car, driver)


def run(hz):
    rows = [r.split('\t') for r in (gx.TESTS / 'desktop/c1.tsv').read_text(encoding='utf8').splitlines()]
    # Each 68000 NarrativeScene starts with the original 32-bit EventNr.
    address, = addresses(gx.SYMBOLS, 'narrativeScenes')
    font, = addresses(gx.SYMBOLS, 'speech_font')
    rom = gx.ROM.read_bytes()
    glyphs = rom[font:font + 98 * 7]
    scene_ids = [struct.unpack_from('>I', rom, address + 22*i)[0] >> 18 for i in range(131)]
    for name, keys in ROUTES.items():
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            taps(game, keys)
            before = compare(name, game, rows, scene_ids)
            code = gx.password(game)
            gx.check(gx.ALPHABET.index(code[0]) >> 1 == 7, f'{name}: missing V7 introductions')
            taps(game, 'B')
            gx.check(game.screen() == title, f'{name}: title')
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            gx.enter(game, code)
            gx.same_campaign(before, gx.campaign(game), f'{name}: cold resume')
            gx.check(code == gx.password(game), f'{name}: unstable password')
            print(f'{hz} Hz: {name} matched SDL and restored {len(code)} characters: {code}', flush=True)
            saved, expected, crew = organize(name, game, rows, before, glyphs, title)
            gx.check((saved == code) == (name == 'sold'), f'{name}: exit password')
            taps(game, 'B')
            gx.check(game.screen() == title, f'{name}: did not return through hotel')
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            gx.enter(game, saved)
            gx.same_campaign(expected, gx.campaign(game), f'{name}: cold exit restore')
            if crew:
                clock = CampaignClock(game)
                taps(game, 'A2S')
                check_mission(game, *crew)
                clock.verify(game, f'{name}: crew recall')
                leave_planner(game, glyphs)
                clock.advance(443)
                clock.verify(game, f'{name}: leaving recalled crew')
                recalled = gx.password(game)
                gx.check(recalled != saved, f'{name}: missing recall charge')
                taps(game, 'B')
                gx.check(game.screen() == title, f'{name}: title after recall')
                gx.enter(game, recalled)
                clock.verify(game, f'{name}: restored recall charge')
                print(f'{hz} Hz: {name} reopened with Frank: {recalled}', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
