#!/usr/bin/env python3
"""Recruit Lucas, steal Marx's bones and sell them to Luthmilla in Genesis Plus GX.

Run python3 -B genesis/tests/grave.py [--hz 50 | --hz 60] after building.
Only the six-button controller drives play. Symbols and pixels are read-only.
"""
import argparse
from copy import copy
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import textwrap

import blastem
import cartridge as gx
from cartridge import check
from longplay import console, taps
from observation_ui import observe_target
from password_ui import Panel


SDL = json.loads((gx.TESTS / 'desktop/b4.json').read_text(encoding='utf-8'))
MATT = 'Matt Stuvysunt'
LUCAS = 'Lucas Grull'
LUTHMILLA = 'Luthmilla Nervesaw'
PEOPLE = ('Richard Doil', 'Tina Olavson', 'Pater James', LUTHMILLA,
          'Tony Allen', 'Marc Smith', 'Tom Cooler')
LOOK = ('Umgebung', 'Leute', 'Genug gesehen.')
POLICE = 'Schon was mit der Polizei zu tun gehabt?'
BYE = 'Bis bald.'
# V7 checkpoints earned in play from the historical street fixture.
GRAVE_PASSWORD = ('QSBSFYAKRUSFAKAAPRAAC3GAABUAAAAALT3JALAAAJAAAAAEAAAAK'
                  '6FJP4K8GEZAFKNCUMSCUJFCTGR993AH92YXM2SZW8UEMCMPKZEU8QJ7W4CLXMUFM'
                  '2KGCFZY4GGE4SJHDY3M43WUQD2CADEHTJHT7NDFBAABRDYC6YSK6WPX')
SOLD_PASSWORD = ('QSBSE995JXBFAKAAPRAAD6KSAANSAAAACYV2AA3JALAAAJAAAAAEAAAAK'
                 '7EPASDLCDRJD9KQALWAFEZACN999UAR9TPLZTBRK7EJYFW2ZEFQ3Y6XBPEY4JYYPX'
                 '7UTBELVKPD4YX6EJY85J22VLBA6Q5E6HSEAGJRCSRD42GLCAAC8HNF3PA7F6WFZ')
PUB_MINUTE = 1281  # Start of the final Look, with eight people in the pub.


class Screen(Panel):
    def heading(self, text, x=32, y=145):
        # Skip the bronze shadow; match every gold pixel of the bold heading.
        for i, ch in enumerate(text.upper().encode('cp437')):
            row, col = divmod(ch - 32, 64)
            for dy in range(7):
                bits = self.font[9*row+dy][5*col:5*col+5]
                start = (y+dy)*320 + x + 7*i
                check([p == self.gold for p in self.pixels[start:start+7]] ==
                      [*map(bool, bits), False, False], f'{self.label}: heading {text}, letter {i}')

    def menu(self, game, title, options, cursor=0, page=None):
        self.capture(game, title)
        self.heading(title)
        if page:
            self.text(152, 145, f'< {page}/2 >', self.gold, 6)
        lines = [(i, n, line) for i, option in enumerate(options)
                 for n, line in enumerate(textwrap.wrap(option, 36))]
        top, pitch = [(177, 0), (169, 16), (163, 14), (160, 12),
                      (158, 10), (157, 9), (156, 8)][len(lines)-1]
        selected = copy(self)
        selected.ink = self.wine
        for row, (i, continuation, line) in enumerate(lines):
            y = top + row*pitch
            panel = selected if i == cursor and not continuation else self
            color = self.gold if i == cursor else self.paper
            if row >= 5 and i != cursor:
                # Last two rows use silver instead of ivory in long lists.
                colors = set(self.pixels[y*320+52:y*320+52+6*len(line)]) - {self.ink}
                check(len(colors) == 1 and not colors.intersection((self.paper, self.gold)),
                      f'{title}: missing silver row {row}')
                color, = colors
            panel.text(52, y, line, color, 6)

    def speech(self, game, speaker, prefix, backtrack=False):
        # Reflow the actual desktop Bubble independently of the ROM converter.
        line = next(r for r in SDL['before'] if r[0] == 'text' and r[1].startswith(prefix))
        text = ' '.join(line[1:]).replace('ß', 'ss').replace('Ü', 'Ue')
        lines = textwrap.wrap(text, 38)
        pages = [lines[:7], lines[7:]] if len(lines) > 8 else [lines]
        if backtrack:
            check(len(pages) == 2, 'expected a two-page offer')
            pages = pages + pages
        for i, page in enumerate(pages):
            self.capture(game, f'{prefix} {i+1}')
            self.heading(speaker, x=80, y=144 if len(page) == 8 else 145)
            top, pitch = {5: (159, 9), 6: (156, 9), 7: (155, 8),
                          8: (153, 8)}.get(len(page), (160, 11))
            for row, sentence in enumerate(page):
                self.text(80, top + row*pitch, sentence, self.paper, 6)
            taps(game, 'B' if backtrack and i == 1 else 'A')

    def pub(self, game, time):
        self.capture(game, 'pub')
        self.heading("Fat Man's Pub")
        self.text(256, 145, time, self.paper, 6)
        self.text(52, 177, 'X Umsehen', self.gold, 6)
        self.text(142, 177, 'Y Reden', self.gold, 6)


def residents(data, symbols):
    """Resolve placement tokens in live order using the matching converted table."""
    header = symbols.parent.parent / 'inc/residents_data.h'
    places = header.read_text().split('places[] = {')[1].split('};')[0]
    tokens = [(9801 + int(p), int(loc)) for p, loc in re.findall(r'{(\d+),\s*(\d+)}', places)]
    return [tokens[t] for t in data[890:947] if t]


def inventory(data):
    return {9600+i: value for i, value in enumerate(struct.unpack_from('>49I', data, 524)) if value}


def consequences(data):
    # V5 packs only existing abilities in person order. The B6 import had
    # no individual records. Matt gains passively; Lucas has no lock skill
    # for the crowbar, but uses his combat skill once against the guard.
    skills = bytearray(113)
    skills[:4] = bytes([50, 30, 40, 60])  # Matt: locks, safes, electronics, lookout
    skills[58:60] = bytes([176, 101])  # Lucas: driving, combat
    check(data[1082:1195] == skills, 'unexpected learned skills for Matt, Lucas or another contact')
    # Combat does not count towards the offer.
    check(struct.unpack_from('>H', data, 278)[0] == 181 and
          struct.unpack_from('>H', data, 398)[0] == 177, 'Matt/Lucas capability')
    check((data[1195], data[1195 + 30], data[1253 + 14]) == (1, 59, 90),
          'wrong Matt/Lucas recognition or Fiat strike')
    check(struct.unpack_from('>I', data, 274)[0] == 1 << 14, 'Fiat should still be owned')


def unsold(data):
    consequences(data)
    check(data[1280:] == bytes([30, 20]).ljust(57, b'\0'), 'expected Lucas then Dan before Talk')
    check(inventory(data) == {9618: 1300}, f'expected just the bones; got {inventory(data)}')
    check(struct.unpack_from('>3I', data, 512) == (110, 159, 98), 'premature payment')
    check(data[444:446] == bytes([50, 0]) and data[856] & 2, 'Luthmilla known or absent')
    check(data[861:866] == bytes([46, 2, 2, 0, 0]), 'share, job or milestone')
    check(data[752:756] == bytes([255, 255, 0, 1]) and not data[842] & 64,
          'grave incomplete or taxi 22 still available')


def clock(game, minute, rng, day=712897):
    data = gx.campaign(game)
    now = struct.unpack_from('>IH', data, 720)
    state = struct.unpack_from('>I', data, 886)[0]
    check(now == (day, minute) and state == rng,
          f'expected {day}/{minute} RNG {rng:08x}, got {now} RNG {state:08x}')
    return data


def pub_clock(game, elapsed, rng):
    return clock(game, PUB_MINUTE + elapsed, rng, day=712917)


def history(before, after, *departures):
    """Check all scene counts and preserve the B6 replies and dealer."""
    counts = list(struct.unpack_from('>131H', before))
    for index in departures:
        counts[index] += 1
    check(struct.unpack_from('>131H', after) == tuple(counts),
          f'unexpected history after scenes {departures}')
    check(before[873:885] == after[873:885], 'opening choices or dealer changed')


def look(game, panel, symbols):
    taps(game, 'DAC3XBDAAXB')  # Three hourly taps and a Look on each room visit.
    check(dict(residents(pub_clock(game, -20, 0xa00ca401), symbols))[9842] == 23,
          'expected Luthmilla at the grave')
    taps(game, 'AD4A')  # Holland Street -> Fat Man's Pub
    check(dict(residents(pub_clock(game, -2, 0x48329a34), symbols))[9842] == 4,
          'Luthmilla has not moved to the pub')
    taps(game, 'XBXB')  # Tina arrives; John moves to page two.
    before = pub_clock(game, 0, 0xf61d3e19)
    unsold(before)
    check([p for p, loc in residents(before, symbols) if loc == 4] ==
          [9845, 9856, 9848, 9842, 9806, 9832, 9849, 9822], 'pub resident order')
    panel.pub(game, '21:21')
    taps(game, 'X')
    panel.menu(game, 'Umsehen', LOOK)
    taps(game, 'A')
    panel.speech(game, MATT, 'Scheint mir ein sehr')
    taps(game, 'DA')
    panel.menu(game, 'Leute', PEOPLE, page=1)
    taps(game, 'D3A')
    panel.speech(game, MATT, 'Die Tatsache,')
    panel.menu(game, 'Leute', PEOPLE, cursor=3, page=1)
    taps(game, 'R')
    panel.menu(game, 'Leute', ['John Gludo', LOOK[-1]], page=2)
    taps(game, 'DAU')
    panel.menu(game, 'Umsehen', LOOK, cursor=2)
    gx.same_campaign(before, gx.campaign(game), 'Look before exit')
    taps(game, 'A')
    data = pub_clock(game, 1, 0x94dc6499)
    unsold(data)
    check(data[510:512] == bytes([2, 75]), 'Look changed offers or popularity')
    panel.pub(game, '21:22')


def met(data, sympathy):
    # MARKET_KNOWS only: neither a file nor a job. +5 popularity once.
    check(data[1280:] == bytes([41, 30, 20]).ljust(57, b'\0'), 'expected Luthmilla, Lucas, Dan')
    check(data[444:446] == bytes([sympathy, 2]) and data[510:512] == bytes([2, 80]),
          f'Luthmilla {sympathy}: contact, offers or popularity')


def talk(game, panel, branch):
    taps(game, 'Y')
    panel.menu(game, 'Reden', PEOPLE, page=1)
    taps(game, 'R')
    panel.menu(game, 'Reden', ['John Gludo', '...doch nicht!'], page=2)
    if branch == 'cancel':
        taps(game, 'DA')
        unsold(pub_clock(game, 8, 0x9377b91a))
        return
    taps(game, 'LD3')
    panel.menu(game, 'Reden', PEOPLE, cursor=3, page=1)
    taps(game, 'A')
    met(pub_clock(game, 1, 0x94dc6499), 50)
    panel.speech(game, LUTHMILLA, 'Meine Name ist Nervesaw')
    # Dialogue style draws start on a copy of 94dc6499; SDL rotates them.
    first = ('Was ist mit England?', 'Wie war das noch mit Polen?', POLICE, BYE)
    panel.menu(game, LUTHMILLA, first)
    if branch == 'offer':
        taps(game, 'D2')
        panel.menu(game, LUTHMILLA, first, cursor=2)
        taps(game, 'A')
        panel.speech(game, LUTHMILLA, 'Nein. Ich bin unbescholten.')
        met(pub_clock(game, 1, 0x94dc6499), 50)
        panel.menu(game, LUTHMILLA, ('... England ...?!', '... Polen?', POLICE, BYE))
        taps(game, 'A')
        met(pub_clock(game, 1, 0x94dc6499), 50)  # England's 30 cannot lower 50
        panel.speech(game, LUTHMILLA, 'Ein furchtbares Land')
        panel.menu(game, LUTHMILLA, ('Erzählen Sie mir etwas über Polen!', POLICE, BYE))
        taps(game, 'A')
        met(pub_clock(game, 1, 0x94dc6499), 100)
        panel.speech(game, LUTHMILLA, 'Zugegeben: In Polen')
        panel.menu(game, LUTHMILLA, ('Erzählen Sie mir etwas über Bierut!', POLICE, BYE))
        taps(game, 'A')
        met(pub_clock(game, 1, 0x94dc6499), 200)
        panel.speech(game, LUTHMILLA, 'Bierut ist einer', backtrack=True)
        panel.menu(game, LUTHMILLA, (POLICE, BYE))
    taps(game, 'UA')  # Bis bald.
    met(pub_clock(game, 8, 0x9377b91a), 200 if branch == 'offer' else 50)
    panel.pub(game, '21:29')


def sold(data, symbols, sympathy=200):
    consequences(data)
    met(data, sympathy)
    check(not data[856] & 2 and data[861] == 46, 'residence or share')
    check(dict(residents(data, symbols)).get(9842) == 57, 'expected Nirvana')
    check(not inventory(data), 'bones still present')
    check(struct.unpack_from('>3I', data, 512) == (1030, 2159, 1018), 'expected £2000 gross, £920 net')


def visit(game, panel, symbols, branch):
    hotel = gx.campaign(game)
    look(game, panel, symbols)
    talk(game, panel, branch)
    # Walk back from the pub. Charge +15, +8, +3; payment only on room entry.
    for elapsed, rng in ((23, 0xcc01d603), (31, 0xdb852220)):
        taps(game, 'A')
        data = pub_clock(game, elapsed, rng)
        check(inventory(data) == {9618: 1300} and data[856] & 2, 'early sale')
        check(data[512:524] == hotel[512:524], 'payment before entering the room')
    taps(game, 'A')
    data = pub_clock(game, 34, 0x3ffda2a1)
    # Room, reception, room, Holland, pub, Holland, reception.
    history(hotel, data, 1, 50, 1, 53, 2, 53, 50)
    if branch == 'cancel':
        unsold(data)
        check(data[510:512] == bytes([2, 75]), 'cancellation changed offers or popularity')
    else:
        sold(data, symbols, 200 if branch == 'offer' else 50)
        panel.speech(game, LUTHMILLA, 'Ich wußte, daß Sie ein guter Genosse')
        gx.same_campaign(data, gx.campaign(game), 'reading KARL_MARX')
    taps(game, 'B')
    gx.same_campaign(data, gx.campaign(game), 'leaving room')
    return data


def world(game):
    # Read-only 68000 Crew: pointer, eight 42-byte actors, simulation clock.
    raw = gx.ram_bytes(game, 'world', 358)
    actors = [struct.unpack_from('>BxH6I4H6B', raw, 4+i*42) for i in range(3)]
    return struct.unpack_from('>II4H2B', raw, 340), actors


def plan(game):
    # Matt has no combat skill on the cartridge, so he can't fight the guard.
    # Give Lucas Grull (9831, combat 90) the lead route from slot 1, 20 px closer.
    # Use his crowbar/hand timings; keep the guard encounter at tick 727.
    ref = SDL['job']
    check(ref['building'] == 509006 and ref['knowledge'] == 255, 'desktop fixture')
    editor = gx.ram_bytes(game, 'editor', 79)
    check(editor[78] == 2 and struct.unpack_from('>I', editor, 8)[0] == 9801
          and struct.unpack_from('>I', editor, 26)[0] == 9831 and editor[38] == 90, 'roster')
    _, actors = world(game)
    check([(a[4], *a[8:10]) for a in actors[:2]] == [(508013, 44, 232), (508013, 64, 232)],
          'wrong starting floor or positions')
    taps(game, 'R28CA', wait=12)  # Matt to the car, switch to Lucas
    tick = 0
    for i, action in enumerate(ref['actors'][0]['actions']):
        kind, duration, *params = action
        if kind == 1:
            if not i:
                duration -= 10
            route = {1: 'L', 2: 'R', 4: 'U', 8: 'D'}[params[0]] + str(duration)
        elif kind == 2:
            duration = 115  # 90 + 15 + 3 + 3 + 3 + 1
            route = 'CDR3ACDL2ACDLACDACDACDLA'
        else:
            if kind == 5:
                duration = {140046: 48, 140071: 204, 508500: 60}[params[0]]
            route = 'A'
        taps(game, route, wait=12)
        tick += duration
        clock, actors = world(game)
        actor = actors[1]
        check(clock[0] == tick, f'expected tick {tick} after {route}, got {clock[0]}')
        if kind in (5, 6):
            check(list(actor[:4]) == [kind, duration, *params], f'wrong action: {actor[:4]}')
            print(f'  tick {tick-duration+1}: target {params[0]} tool/loot {params[1]} '
                  f'at {actor[8:10]}, duration {duration}')
    check(tick == 1118, 'incomplete plan')


def joined(data):
    return [9801+i for i in range(58) if data[281+4*i] & 8]


def offer(game, symbols, panel, accept):
    """From title to Highgate. Only accepting the two-person quote adds a driver."""
    gx.enter(game, blastem.KIOSK_PASSWORD)
    data = clock(game, 901, 0xc47d9c2f)
    check(not any(data[1280:]), 'historical kiosk import invented introductions')
    check(joined(data) == [9801], 'unexpected automatic crew')
    check(not inventory(data) and data[842] & 64 and not any(data[752:756]), 'kiosk checkpoint')
    tools, cars = struct.unpack_from('>2I', data, 270)
    check(tools & (1 << (9510-9501)) and cars == 1 << (15-1), 'crowbar and Fiat 1940')
    kiosk = data
    taps(game, 'DAADA4D2A')  # London erkunden, Holland Street, Dan's free taxi to Highgate
    data = clock(game, 949, 0x253d73f8)
    check(data[1280:] == bytes([20]).ljust(57, b'\0'), 'expected only Dan after the free ride')
    history(kiosk, data, 1, 53, 55, 6)  # Room, Holland, free ride, taxi.
    check([p for p, loc in residents(data, symbols) if loc == 22] == [9831], 'Highgate')
    check(data[400:402] == bytes([60, 1]) and data[510:512] == bytes([1, 60]), 'before offer')
    taps(game, 'Y')
    panel.menu(game, 'Reden', (LUCAS, '...doch nicht!'))
    taps(game, 'A')
    panel.capture(game, 'Lucas greeting')
    panel.text(80, 160, 'Tag Stuvysunt. Ich bin Lucas Grull,', panel.paper, 6)
    panel.text(80, 171, 'Captain der British Army.', panel.paper, 6)
    greeted = clock(game, 949, 0x253d73f8)
    check(greeted[1280:] == bytes([30, 20]).ljust(57, b'\0'), 'Lucas greeting order')
    check(greeted[400:402] == bytes([60, 3]) and greeted[510:512] == bytes([1, 65]),
          'greeting should establish contact without making an offer')
    taps(game, 'A')
    panel.menu(game, LUCAS, ('... British Army ...?!', 'Ich hätte da einen Job...',
                             'Beruf?', POLICE, 'Schon Erfahrung?', BYE))
    taps(game, 'DA')
    panel.menu(game, 'Wie viele Leute?', ('Wir sind zu zweit.', 'Wir sind zu dritt.',
                                         'Wir sind zu viert.'))
    taps(game, 'A')
    panel.capture(game, 'Lucas offer')
    panel.text(80, 160, 'Gut, dann will ich 48 Prozent von der', panel.paper, 6)
    panel.text(80, 171, 'Beute.', panel.paper, 6)
    taps(game, 'A')
    panel.menu(game, 'Angebot', ('Ok, ich melde mich, sobald ich Näheres weiss.',
                                 'Das ist eindeutig zuviel.'))
    gx.same_campaign(greeted, gx.campaign(game), 'previewing the quote')
    if accept:
        taps(game, 'A')
    else:
        taps(game, 'DA')
        panel.capture(game, 'Lucas refusal')
        panel.text(80, 160, 'Das war mein Angebot. Sie können es', panel.paper, 6)
        panel.text(80, 171, 'sich überlegen. Sie wissen ja, wie Sie', panel.paper, 6)
        panel.text(80, 182, 'mich finden...', panel.paper, 6)
        taps(game, 'A')
    data = clock(game, 949, 0x253d73f8)
    check(data[400:402] == bytes([60, 14] if accept else [48, 3]), 'Lucas sympathy and flags')
    check(data[510:512] == bytes([2, 75]), 'offer count and popularity')
    check(joined(data) == ([9801, 9831] if accept else [9801]), 'joined after offer')
    taps(game, 'B')
    return clock(game, 956, 0xe9d786ac)


def taxi_home(game, panel, pickup):
    """The taxi remembers the last destination. Ride to Holland and walk home."""
    panel.capture(game, f'taxi from {pickup}')
    panel.heading('Taxi')
    panel.text(152, 145, '< 1/2 >', panel.gold, 6)
    selected = copy(panel)
    selected.ink = panel.wine
    selected.text(52, 172 if pickup == 'Highgate' else 180, pickup, panel.gold, 6)
    taps(game, 'R2UA')  # last page, one above cancel: Holland Street
    panel.capture(game, 'Holland Street')
    panel.heading('Holland Street')
    taps(game, 'AA')  # Ugley Dog Hotel -> Hotelzimmer
    panel.capture(game, 'back in room')
    panel.heading('Hotelzimmer')
    before = gx.campaign(game)
    taps(game, 'B')
    gx.same_campaign(before, gx.campaign(game), 'room to checkpoint')


def closed_door(game, panel):
    """From the grave's observation row, try Baker Street on the way home."""
    taps(game, 'DADA')  # Highgate -> taxi, still pointing at Highgate
    clock(game, 1146, 0xb7367b37, day=712898)
    taps(game, 'DA')
    before = clock(game, 1166, 0x914f3014, day=712898)
    panel.capture(game, 'Baker Street after closing')
    panel.heading('221 B Baker Street')
    panel.text(256, 145, '19:26', panel.paper, 6)
    panel.text(46, 198, 'Geschlossen', panel.gold, 6)
    bottom = game.screen()[-320*80*game.pixel_size:]
    for key in 'AB':
        taps(game, key)
        gx.same_campaign(before, gx.campaign(game), f'closed door: {key}')
        check(game.screen().endswith(bottom), f'left Baker Street with {key}')
    taps(game, 'DA')  # 14 minutes back to the taxi
    clock(game, 1180, 0xbdba886b, day=712898)
    taxi_home(game, panel, '221 B Baker Street')
    clock(game, 1211, 0xad61aef0, day=712898)


def check_offer(core, rom, symbols, hz, accept):
    branch = 'accepted' if accept else 'refused'
    with console(core, rom, symbols, hz) as (game, title):
        panel = Screen(title)
        before = offer(game, symbols, panel, accept)
        taps(game, 'B')
        gx.same_campaign(before, gx.campaign(game), 'B at Highgate')
        panel.capture(game, 'still at Highgate')
        panel.heading('Highgate')
        taps(game, 'DA')  # taxi
        clock(game, 961, 0x40c483eb)
        taxi_home(game, panel, 'Highgate')
        data = clock(game, 992, 0x6f0cadba)
        history(before, data, 20, 6, 53, 50)  # Highgate, taxi, Holland, reception.
        code = gx.password(game)
        check(data[1280:] == bytes([30, 20]).ljust(57, b'\0'), f'{branch}: Lucas then Dan')
        check(code.startswith('Q') and len(code) == (128 if accept else 130), f'{branch} V7 password')
        taps(game, 'B')
        check(game.screen() == title, f'{branch}: back to title')
    with console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, code)
        gx.same_campaign(data, gx.campaign(game), f'{branch}: Lucas cold restore')
        panel = Screen(title)
        taps(game, 'DAADAD2AA')  # return by taxi to Highgate and walk to the grave
        observe_target(game, 509006)
        closed_door(game, panel)
        taps(game, 'UAR4SA3')  # select the grave, Fiat, open driver list
        panel.capture(game, f'{branch}: driver list')
        if accept:
            # The two skill rows use silver labels and gold, right-aligned values.
            colors = set(panel.pixels[191*320+184:191*320+238]) - {panel.ink}
            check(len(colors) == 1, 'missing lookout label')
            silver, = colors
            panel.text(184, 191, 'Aufpassen', silver, 6)
            panel.text(262, 191, '0', panel.gold, 6)
            panel.text(256, 177, '90', panel.gold, 6)  # Kampf
            panel.ink = panel.wine
            panel.text(52, 163, LUCAS, panel.gold, 6)
            panel.text(250, 163, '48%', panel.gold, 6)
        else:
            panel.text(52, 169, 'Niemand verfügbar.', panel.paper, 6)
            panel.text(52, 185, 'Erst im Gespräch einen Job anbieten.', panel.paper, 6)
        taps(game, 'B3')
        check(game.screen() == title, f'{branch}: driver list to title')
    print(f'{hz} Hz: Lucas {branch}, 15:56, sympathy {data[400]}, hotel 16:32, '
          f'{len(code)} characters, closed Baker Street and driver list after cold restore OK')
    return data


def heist(game, symbols, panel):
    """Continue directly from the accepted offer, without leaving Highgate."""
    from longplay import fast_play
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2].split('.')[0] in ('world', 'editor', 'mission'):
            game.symbols[fields[2].split('.')[0]] = int(fields[0], 16) & 65535
        if len(fields) == 3 and fields[1] == 'b' and fields[2].startswith('report.'):
            game.symbols['report'] = int(fields[0], 16) & 65535
    highgate = offer(game, symbols, panel, True)
    taps(game, 'A')  # cemetery -> grave
    clock(game, 961, 0x40c483eb)
    observe_target(game, 509006)
    watch = clock(game, 1140, 0x90989730, day=712898)
    check(watch[752:756] == bytes([255, 255, 1, 0]), 'grave observation')
    taps(game, 'DADA')  # grave -> Highgate -> taxi
    clock(game, 1146, 0xb33a09f8, day=712898)
    taxi_home(game, panel, 'Highgate')
    home = clock(game, 1177, 0xeda9c751, day=712898)
    history(highgate, home, 20, 21, 20, 6, 53, 50)  # Highgate, grave and return.
    taps(game, 'UAR4')  # Objekt planen -> Karl Marx's grave
    taps(game, 'SA4')  # car, Fiat Topolino 1940, driver, Lucas
    panel.capture(game, 'organization')
    driver = copy(panel)
    driver.ink = panel.wine
    driver.text(118, 166, LUCAS, panel.gold, 6)
    driver.text(250, 166, '48%', panel.gold, 6)
    panel.text(250, 193, '52%', panel.gold, 6)  # Matt's preview; settlement pays 46%.
    taps(game, 'S')
    data = clock(game, 1177, 0xeda9c751, day=712898)
    check(data[400:402] == bytes([60, 14]) and data[510:512] == bytes([2, 75]), 'preview changed crew')
    check(struct.unpack_from('>I', gx.ram_bytes(game, 'mission', 4))[0] == 509006, 'mission')
    plan(game)
    game.tap('start', 'start')
    gx.same_campaign(data, gx.campaign(game), 'editing, review and confirmation prompt')
    game.tap('a')
    committed = clock(game, 970, 0x52c9e496, day=712917)
    check(not any(committed[1082:1195]), 'unexpected individual skills before live work')
    check((committed[1195], committed[1195 + 30], committed[1253 + 14]) == (0, 0, 50),
          'legacy save should start with default recognition and Fiat strike')
    check(world(game)[0][0] == 0 and not inventory(committed),
          'expected 27,153 minutes charged before tick 1, without loot')
    fast_play(game, lambda: game.ticks() >= 1119, 100)
    gx.same_campaign(committed, gx.campaign(game), 'Highgate before the chase')
    game.frames(2 * game.hz + 80)  # picture 211, then settlement and police report
    replay, actors = world(game)
    check(replay == (1119, 0, 0, 0, 8, 0, 0, 1), f'replay clock/flags {replay}')
    check(actors[0][5:10] == (28, 0, 0, 100, 232) and
          actors[1][5:10] == (682, 115, 321, 100, 232) and actors[2][16] == 2,
          f'walk/wait/work, car or guard: {actors}')
    settled = clock(game, 1047, 0xda50738a, day=712917)
    consequences(settled)
    check(settled[862:866] == bytes([2, 1, 0, 0]), 'police settlement')
    history(home, settled, 1, 63)  # The room and Fahndung finish once.
    report = gx.ram_bytes(game, 'report', 342)
    check(int.from_bytes(report[:4], 'big') == 373 and report[22:26] == bytes([2, 0, 0, 90]),
          'expected 373 seconds, escaped, nobody caught, Fiat retained with strike 90')
    check(struct.unpack_from('>7IB', report, 198) == (5, 0, 0, 0, 0, 0, 0, 1) and
          struct.unpack_from('>7IB', report, 234) == (17, 7, 12, 143, 0, 0, 0, 59),
          'Matt or Lucas evidence')
    panel.capture(game, 'Fahndung')
    panel.heading('Fahndung / Ergebnis')
    panel.text(46, 156, 'Unbemerkt entkommen.', panel.gold, 6)
    for y, label, value in ((164, 'Einbruch (Sek.)', '373'), (172, 'Beute ($), unverkauft', '1300'),
                            (180, 'Matts Anteil (%)', '46'), (188, 'Verdacht gegen Matt', '1'),
                            (204, 'Ermittlungen (Min.)', '20')):
        panel.text(46, y, label, panel.paper, 6)
        panel.text(196, y, value, panel.gold, 6)
    panel.text(46, 196, 'Wagen nicht erkannt.', panel.paper, 6)
    taps(game, 'CR2')
    panel.capture(game, 'Lucas evidence')
    panel.heading(LUCAS)
    panel.text(232, 145, '0   -> 59', panel.paper, 6)
    panel.text(46, 180, 'Kampf', panel.paper, 6)
    panel.text(196, 180, '143', panel.gold, 6)
    taps(game, 'R2')
    panel.capture(game, 'Fiat search')
    panel.heading('Wagensuche')
    for y, value in ((166, '50'), (175, '79'), (184, '0'), (202, '90')):
        panel.text(196, y, value, panel.gold, 6)
    taps(game, 'B')
    gx.same_campaign(settled, gx.campaign(game), 'reading Highgate police details')
    check(gx.ram_bytes(game, 'report', 342) == report, 'reading details changed the report')
    print(f'{game.hz} Hz: 1119 ticks, no alarm, guard KO, both at (100,232); '
          '17:27 Fahndung, 373 seconds, Fiat 90, Matt 1, Lucas 59')
    taps(game, 'A7')
    saved = clock(game, 1066, 0x6c04be50, day=712917)
    history(home, saved, 1, 67)  # The second milestone resets Fahndung.
    unsold(saved)
    check(saved[400:402] == bytes([72, 7]) and joined(saved) == [9801],
          'Lucas should be known and available for another offer after settlement')
    return gx.password(game)


def check_display(game, title, code):
    panel = Panel(title)
    taps(game, 'C')
    panel.capture(game, 'hotel password')
    panel.text(216, 145, f'{len(code):<5}Zeichen', panel.paper, 6)
    for row in range(5):
        y = 157 + row*9 if len(code) > 140 else 158 + row*10
        panel.line(52, y, code[row*28:(row+1)*28], 6)
    if len(code) > 140:
        panel.text(46, 202, 'Seite 1 / 2', panel.paper, 6)
        taps(game, 'R')
        panel.capture(game, 'hotel password 2')
        # Both V7 codes spill onto a second line on the last page.
        top, pitch = (163, 14) if len(code) > 168 else (169, 16)
        rows = range(140, len(code), 28)
        for row, offset in enumerate(rows):
            panel.line(52, top + row*pitch, code[offset:offset+28], 6)
        panel.text(46, top + len(rows)*pitch, 'Seite 2 / 2', panel.paper, 6)
    taps(game, 'A')


def check_loot_page(game, title):
    # Information costs a minute. Read it before the cold restore.
    taps(game, 'U2AUAR')
    panel = Panel(title)
    panel.capture(game, 'Beute page 2')
    for y, label in ((166, 'Kuriositäten'), (202, 'Gesamtwert')):
        panel.text(52, y, label, panel.paper, 6)
        panel.text(238, y, '$1300', panel.gold, 6)
    totals = game.screen()[-320*80*game.pixel_size:]
    taps(game, 'AA')
    panel.capture(game, 'individual loot')
    panel.text(52, 158, 'Die Gebeine von Karl Marx', panel.gold, 6)
    for row, value in enumerate(('$1300', '3200', '25000'), 1):
        panel.text(268-6*len(value), 158+10*row, value, panel.gold, 6)
    panel.text(52, 198, 'Kuriositäten', panel.paper, 6)
    taps(game, 'B2')
    check(game.screen().endswith(totals), 'lost the second page of loot totals')
    taps(game, 'B2')
    unsold(gx.campaign(game))


def check_wallet(game, panel, symbols):
    taps(game, 'BDAA')  # exit walk to London erkunden, then Information -> Allgemeines
    panel.capture(game, 'wallet after sale')
    panel.heading('Allgemeines')
    panel.text(52, 157, MATT, panel.gold, 6)
    fields = [('Geld', '$1030'), ('Bisher verkaufte Werte', '$2159'),
              ('Davon mein Anteil', '$1018'), ('Anteil am letzten Coup', '46%'),
              ('Einbrüche', '2')]
    for row, (name, value) in enumerate(fields, 1):
        panel.text(52, 157+9*row, name, panel.paper, 6)
        panel.text(268-6*len(value), 157+9*row, value, panel.gold, 6)
    taps(game, 'BUAR')  # Beute -> page two
    panel.capture(game, 'empty inventory')
    for y in (166, 202):
        panel.text(256, y, '$0', panel.gold, 6)
    taps(game, 'A')
    panel.capture(game, 'sold item removed')
    panel.text(52, 177, 'Habe ich noch nicht.', panel.paper, 6)
    taps(game, 'B')
    sold(gx.campaign(game), symbols)
    taps(game, 'B3')


def run(core, rom, symbols, hz):
    print(hz, 'Hz ROM', sha256(rom.read_bytes()).hexdigest())
    refused = check_offer(core, rom, symbols, hz, False)
    accepted = check_offer(core, rom, symbols, hz, True)
    with console(core, rom, symbols, hz) as (game, title):
        code = heist(game, symbols, Screen(title))
        saved = gx.campaign(game)
        print(f'{hz} Hz: 17:46, share 46%, wallet £110, loot {inventory(saved)}, '
              f'{len(code)} password characters')
        check(code == GRAVE_PASSWORD, 'unexpected grave password')
        check_display(game, title, code)
        gx.same_campaign(saved, gx.campaign(game), 'password display')
        check_loot_page(game, title)
        taps(game, 'B')
        check(game.screen() == title, 'return to title')
    with console(core, rom, symbols, hz) as (game, title):
        panel = Screen(title)
        for branch in ('cancel', 'greeting'):
            gx.enter(game, code)
            gx.same_campaign(saved, gx.campaign(game), f'{branch}: unsold restore')
            visit(game, panel, symbols, branch)
            taps(game, 'B')
            check(game.screen() == title, f'{branch}: back to title')
        gx.enter(game, code)
        gx.same_campaign(saved, gx.campaign(game), 'offer: unsold restore')
        paid = visit(game, panel, symbols, 'offer')
        after = gx.password(game)
        check(after == SOLD_PASSWORD, f'unexpected sale password: {after}')
        check_display(game, title, after)
        taps(game, 'B')
        check(game.screen() == title, 'sale: back to title')
    with console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, after)
        gx.same_campaign(paid, gx.campaign(game), 'sale cold restore')
        sold(gx.campaign(game), symbols)
        taps(game, 'DADAA')  # room -> hotel -> room (+10, +3)
        again = pub_clock(game, 47, 0xb28ef26d)
        history(paid, again, 1, 50)  # Only the room and reception again.
        sold(again, symbols)
        panel = Screen(title)
        panel.capture(game, 'second room visit')
        panel.heading('Hotelzimmer')
        panel.text(256, 145, '22:08', panel.paper, 6)
        check_wallet(game, panel, symbols)
        check(game.screen() == title, 'room to title')
    print(f'{hz} Hz: Look, cancel, greeting-only sale, police, England, Polen, Bierut, '
          f'£2000 gross/£920 net at 21:55, cold restores ({len(code)}/{len(after)}), '
          'Matt 50/30/40/60, Lucas 176/101, history and no duplicate at 22:08 OK')
    return refused, accepted, saved, paid, again


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60))
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    saves = [run(args.core.resolve(), args.rom.resolve(), args.symbols, hz)
             for hz in ([args.hz] if args.hz else [60, 50])]
    if len(saves) == 2:
        for before, after in zip(*saves):
            gx.same_campaign(before, after, 'regional agreement')
        print('50/60 Hz: identical campaigns for both offers, before sale, after sale and on return')
