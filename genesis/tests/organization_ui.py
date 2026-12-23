#!/usr/bin/env python3
"""Play through the opening, compare the first PLAN requests and cold-restore them."""

import argparse
import struct

import cartridge as gx
from crown import addresses, ram
from longplay import console, taps
from lookout import hud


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


def compare(name, game, rows, scene_ids):
    states = [r[1:] for r in rows if r[0] == name]
    i = next(i for i, r in enumerate(states) if r[0] == 'request' and r[9] == '1')
    request = states[i][1:]
    j = next(j for j in range(i+1, len(states)) if states[j][0] == 'town')
    details = states[i+1:j]
    fields = {r[0]: r[1:] for r in details}
    data = gx.arrival(game, int(request[3]), int(request[18], 16),
                      day=int(request[2]), money=int(request[4]))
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


def organize(name, game, rows, before, glyphs):
    # Check blocked entry, rejected offers and cancellation on the restored
    # campaign. Confirming a driver is the only change before playing.
    inputs = {'sold': 'AA', 'shop': 'A2ABDAAB', 'trade': 'A2B'}
    taps(game, inputs.get(name, 'A2SABSB'))
    gx.same_campaign(before, gx.campaign(game), f'{name}: cancelled organization')
    if name not in ('shop', 'trade'):
        return
    org = next(r[2:] for r in rows if r[:2] == [name, 'org'] and r[4] == '5')
    car, driver, share = map(int, (org[4], org[5], org[8]))
    taps(game, 'A2DAAS')
    expected = bytearray(before)
    expected[281 + 4*(driver-9801)] |= 16  # MARKET_CREW
    gx.same_campaign(expected, gx.campaign(game), f'{name}: selected Frank')
    # The temporary kiosk GameState should use the actual car condition,
    # driver's share agreement and tools that the agency just confirmed.
    address, = addresses(gx.SYMBOLS, 'game')
    state = ram(game, address & 65535, 42)
    gx.check((state[26], state[24]) == (car, before[947+5*(car-1)]), f'{name}: getaway car')
    gx.check(struct.unpack_from('>HB', state, 38) == (driver, share), f'{name}: driver/share')
    gx.check(state[30:38] == before[270:278], f'{name}: equipment')
    leave_planner(game, glyphs)
    gx.same_campaign(expected, gx.campaign(game), f'{name}: leaving editor')
    return gx.password(game), expected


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
            taps(game, 'B')
            gx.check(game.screen() == title, f'{name}: title')
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            gx.enter(game, code)
            gx.same_campaign(before, gx.campaign(game), f'{name}: cold resume')
            gx.check(code == gx.password(game), f'{name}: unstable password')
            print(f'{hz} Hz: {name} matched SDL and restored {len(code)} characters: {code}', flush=True)
            selected = organize(name, game, rows, before, glyphs)
            taps(game, 'B')
            gx.check(game.screen() == title, f'{name}: did not return through hotel')
        if selected:
            code, before = selected
            with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
                gx.enter(game, code)
                gx.same_campaign(before, gx.campaign(game), f'{name}: crew on restore')
                taps(game, 'A2S')
                leave_planner(game, glyphs)
                gx.check(code == gx.password(game), f'{name}: reusing the crew changed the save')
                print(f'{hz} Hz: {name} reopened with Frank: {code}', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
