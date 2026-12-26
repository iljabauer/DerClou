#!/usr/bin/env python3
"""Play the full kiosk planner with a six-button pad in Genesis Plus GX.

Run python3 -B genesis/tests/kiosk_ui.py --hz 60 and repeat with --hz 50.
Requires the local core, ROM and matching SGDK symbols used by cartridge.py.
Only the hotel password carries over to the fresh emulator process.
"""

import argparse
from concurrent.futures import ProcessPoolExecutor
import multiprocessing
from pathlib import Path
import struct
from typing import NamedTuple

import cartridge as gx
from cartridge import check
from crown import addresses, ram
from information_ui import CampaignClock
from longplay import Finale, console, taps, world_offset
from lookout import hud
from password_ui import Panel


CASH, CIGARS = 9602, 9610
DOOR, SAFE, TILL, BAG = 20032, 20036, 20039, 9701
# From Victoria through Briggs and Justin, then straight home or via Mary.
PUB_DRAWS, SHOP_DRAWS = 811, 1140
# Synthetic four-seat Morris and three recruits from organize.c:fullCrew.
FOUR = ('GAFU2588CFABAAESEVEVMN6FKX2SAAZAAUNSB44ADAMSE5QC2TBV5S5F2E7JKPK8'
        'UFHA7LMF3WQU4YVS8APF')
# Earned V7 checkpoints after Briggs's call, before the sailor or trade.
STANDARD_PASSWORD = (
    'QJAEQ8D9WWFABAAESDEBKATA4KUUPRAADKYUP4QCSUW46JAVW9SGJAAAD6APASLKQAJ'
    'JZ2JB8SVNGHTKW8CXSBM2SYCHSY3LJFEJFEMK3483W5XALCZXGS2UQKGXXNYHXFMYH'
    'KE6HSEAG6RCSRE76SSAPK2RBQMJNZLK5AKMWC'
)
SAFE_PASSWORD = (
    'QJAEMDGDWQFABAAESDEBKATA4KUUPRAADKYUP4QCSUW46JAVP6AGJAAAD8APASLKQAJKAEN'
    'KJNSJATRUPS28FGV2LYAFRCC2J8C5XLBUW24ECPAETEMK3483U5N9LCZFG6LNML3NQX7EV'
    'S8ASA7T6LB6VZUCABZHBJF3PBU7KHNBFNUF'
)


def job_password(game):
    # Even a legacy job writes V6 police memory. The first new meeting
    # switches it to V7; contacts from the old code have no recorded order.
    code = gx.password(game)
    version = 7 if gx.campaign(game)[1280] else 6
    check(gx.ALPHABET.index(code[0]) >> 1 == version, f'expected V{version} after inquiry: {code}')
    return code


class Outcome(NamedTuple):
    cash: int       # face value carried out, before Maloya's quote
    cigars: int     # retained in London
    recognition: tuple  # track order
    share: int
    minute: int     # pending sailor decision
    draws: int      # cumulative from Victoria
    gross: int      # later sale of cash only
    locks: int      # Matt: 50 passive, 55 or 59 after two or three crowbar uses

    @property
    def payout(self):
        return self.gross * self.share // 100


# Keep the desktop/kiosk.c takes separate from the seeded cartridge outcomes.
OUTCOMES = {
    'bag':      Outcome(190,   0, (27,  0), 62,  893, 1830,   0, 55),  # show Gludo the cash
    'standard': Outcome(190,   0, (26, 15), 62, 1343, 2025, 175, 55),  # left organization once
    'driver':   Outcome(190,   0, ( 0, 21), 61,  888, 1863, 163, 50),
    'register': Outcome(190,   0, (26,  0), 62, 1067, 1816, 190, 55),
    'safe':     Outcome( 90, 100, (11, 20), 61,  901, 2291,  78, 50),
    'both':     Outcome(280, 100, (27, 10), 63,  888, 2045, 261, 59),
    'handoff':  Outcome(280, 100, (28, 17), 63,  907, 2160, 249, 59),
    'axe':      Outcome(190,   0, ( 7, 21), 61,  898, 2385, 158, 50),
    'cigars':   Outcome(  0, 100, (26, 13), 62,  893, 1986,   0, 55),
    'empty':    Outcome(  0,   0, ( 6,  0), 61,  800, 1203,   0, 50),
    'four':     Outcome(  0,   0, (0, 0, 0, 6), 1, 762, 968, 0, 50),
}


def learned_skills(data, roster, locks):
    # First-job gains in the 113 packed ability relations. Only Matt can
    # train locks here; Frank's passive lookout gain saturates at 255.
    expected = bytearray(113)
    expected[:4] = bytes([locks, 30, 40, 60])
    expected[80] = 121  # Justin: driving
    if 9814 in roster:
        expected[34:36] = bytes([30, 255])
    if 9845 in roster:
        expected[87:89] = bytes([121, 100])
    check(data[1082:1195] == expected, f'{roster}: expected Matt locks {locks} and passive gains')


def rng_after(draws):
    # random_game.h: xorshift32 advances even when the draw has bound one.
    x = gx.INITIAL_RNG
    for _ in range(draws):
        x ^= (x << 13) & 0xffffffff
        x ^= x >> 17
        x ^= (x << 5) & 0xffffffff
    return x


def leave_organization(game, keys):
    clock = CampaignClock(game)
    taps(game, keys)
    clock.advance(443)
    clock.verify(game, 'leaving organization once')
    return bytes(clock.data)


class Kiosk(Finale):
    """Check a fresh crew plan at the car."""

    def __init__(self, game, world, glyphs):
        self.game = game
        self.world = world
        self.clock = world + 4 + 8 * 42  # Crew.job, then eight CrewActors
        self.glyphs = glyphs
        self.duration = 1
        self.starford = False  # team commands begin with Switch
        self.expect(0)
        self.text(1, 0, 'PLANUNG')
        self.text(11, 0, 'Matt Stuvysunt')
        self.text(8, 1, '0  ')
        self.text(30, 1, 'Am Auto')
        for slot, x in enumerate((44, 64)):
            xy = struct.unpack_from('>HH', self.actor(slot), 28)
            check(xy == (x, 174), f'planner entry: actor {slot} at {xy}')
            self.totals(slot, 0, 0, 0)

    def text(self, column, row, expected):
        hud(self.game.screen(), self.glyphs, column, row, expected)

    def actor(self, slot):
        return ram(self.game, self.world + 4 + slot * 42, 42)

    def pins(self, matt):
        # GX RGB565. The centered kiosk viewport starts at (-64,32).
        # Sample the four colored pixels in the first interior row of each pin.
        pixels = memoryview(self.game.screen()).cast('H')
        for slot, (x, y) in enumerate((matt, (64, 174))):
            check(struct.unpack_from('>HH', self.actor(slot), 28) == (x, y),
                  f'actor {slot} moved before pin check at tick {self.ticks()}')
            start = (y - 32 + 4) * 320 + x + 64 + 5
            check(list(pixels[start:start+4]) == [0x677d] * 4,
                  f'actor {slot}: missing burglar pin at ({x},{y})')

    def action(self, kind, ticks, target, param=0, slot=0):
        actual = struct.unpack_from('>BxHII', self.actor(slot))
        expected = kind, ticks, target, param
        check(actual == expected, f'actor {slot} tick {self.ticks()}: expected {expected}, got {actual}')

    def totals(self, slot, walk, wait, work):
        actual = struct.unpack_from('>III', self.actor(slot), 16)
        check(actual == (walk, wait, work), f'actor {slot}: walk/wait/work ticks {actual}')
        if not (walk or wait or work):
            # At the end of replay CrewActor.next equals the track's byte length.
            check(self.actor(slot)[32:34] == b'\0\0', f'actor {slot}: expected an empty track')

    def take(self, tick, target, item, total, slot=0):
        self.route('A', tick)
        self.action(6, 9, target, item, slot)
        self.text(8, 1, f'{total:<3}')

    def close_reopen(self, target, slot=0):
        tick = self.ticks()
        self.route('CU3A', tick + 9)
        self.action(9, 9, target, slot=slot)
        self.route('A', tick + 18)
        self.action(8, 9, target, slot=slot)

    def escape(self, tick, positions, *, loot=190, live_pins=False):
        game = self.game
        clock = CampaignClock(game)
        game.tap('start', 'start', wait=16)
        self.text(1, 4, 'Planung: 18 Tage, 20 Std., 33 Min.')
        clock.verify(game, 'review before commitment')
        game.tap('a', wait=12)
        clock.advance(27153)
        clock.verify(game, 'committed once')
        if live_pins:
            game.tap('b', wait=game.hz * 5 // 6 - 16)  # cannot undo live playback
            self.text(1, 0, 'EINBRUCH')
            self.pins((48, 174))
        for _ in range(60):
            game.frames(16, 'c')
            if self.ticks() >= tick:
                break
        check(self.ticks() == tick, f'expected escape tick {tick}, got {self.ticks()}')
        clock.verify(game, 'before the inquiry')
        gx.wait_for_report(game, 80)
        self.expect(tick)
        flags, calls, _, _, status = struct.unpack_from('=5H', game.ram, self.clock + 8)
        check((flags, calls, status & 255) == (0, 0, 1), f'escape at {tick}: {flags}, {calls}, {status}')
        for slot, expected in enumerate(positions):
            xy = struct.unpack_from('>2H', self.actor(slot), 28)
            check(xy == expected, f'at {tick}: actor {slot}, expected {expected}, got {xy}')
        data = gx.campaign(game)
        check(data[862:866] == bytes([1, 0, 0, 0]) and sum(struct.unpack_from('>49I', data, 524)) == loot,
              f'escape at {tick}: failed inquiry or missing £{loot}')


def police_memory(data, roster, recognition, car, strike):
    # V6 stores one byte per person, then one per car, both in object ID order.
    actual = tuple(data[1195 + person - 9801] for person in roster)
    check(actual == recognition, f'{roster}: saved recognition {actual}, expected {recognition}')
    check(data[1253 + car - 1] == strike, f'car {car}: expected saved suspicion {strike}')


def police_pages(game, panel, roster, recognition, car, strike, share, loot, *,
                 hours=0, trails=None, effective=None, minutes=None):
    """Read the quiet kiosk report, then return to the same summary."""
    names = {9801: 'Matt Stuvysunt', 9814: 'Frank Maloya', 9840: 'Justin White', 9845: 'Richard Doil'}
    previous = {9801: 0, 9814: 110, 9840: 0, 9845: 60}
    cars = {15: 'Fiat Topolino 1940', 17: 'Morris Minor 1948', 26: 'Fiat 634 N 1936'}
    before = gx.campaign(game)
    police_memory(before, roster, recognition, car, strike)
    summary = game.screen()
    panel.capture(game, 'Fahndung')
    panel.text(46, 156, 'Unbemerkt entkommen.', panel.gold, 6)
    panel.text(46, 172, 'Beute ($), unverkauft', panel.paper, 6)
    panel.text(46, 180, 'Matts Anteil (%)', panel.paper, 6)
    for i, value in enumerate((game.ticks() // 3, loot, share, recognition[0])):
        panel.text(196, 164 + 8*i, f'{value:<3}', panel.gold, 6)
    vehicle = 'Wagen erkannt, nicht gefunden.' if hours else 'Wagen nicht erkannt.'
    panel.text(46, 196, vehicle, panel.paper, 6)
    if minutes is not None:
        panel.text(196, 204, f'{minutes:<3}', panel.gold, 6)
    game.tap('c', wait=16)
    panel.capture(game, 'Flucht')
    panel.text(46, 177, 'Flucht zum Wagen', panel.paper, 6)
    panel.text(46, 191, 'Kein Alarm', panel.paper, 6)
    for i, person in enumerate(roster):
        game.tap('right', wait=16)
        panel.capture(game, names[person])
        change = f'{previous[person]:<4}-> {recognition[i]}'
        x = 288 - 8*((len(change)*6 + 7)//8)
        panel.text(x, 145, change, panel.paper, 6)
        if trails is not None:
            for row, index in enumerate((0, 1, 2, 3, 4, 6, 5)):  # photos before files
                panel.text(196, 156 + 8*row, f'{trails[i][index]:<3}', panel.gold, 6)
    game.tap('right', wait=16)
    panel.capture(game, 'Verhör')
    top, pitch = {2: (160, 12), 3: (158, 10), 4: (157, 9)}[len(roster)]
    for i, person in enumerate(roster):
        panel.text(46, top + i*pitch, names[person], panel.paper, 6)
        panel.text(178, top + i*pitch, 'Kein Verhör', panel.gold, 6)
    game.tap('right', wait=16)
    panel.capture(game, 'Wagensuche')
    panel.text(46, 157, cars[car], panel.paper, 6)
    for row, value in ((1, 120 if car == 26 else 50), (2, effective), (3, hours), (5, strike)):
        if value is not None:
            panel.text(196, 157 + 9*row, f'{value:<3}', panel.gold, 6)
    panel.text(46, 193, vehicle, panel.gold, 6)
    game.tap('right', 'left', 'b', wait=16)
    check(game.screen() == summary, 'B did not return to the same police summary')
    gx.same_campaign(before, gx.campaign(game), 'reading police details')


def police(game, panel, case):
    outcome = OUTCOMES[case]
    four = case == 'four'
    roster = (9801, 9814, 9840, 9845) if four else (9801, 9840)
    police_pages(game, panel, roster, outcome.recognition, 17 if four else 15,
                 255 if case == 'register' else 90, outcome.share, outcome.cash + outcome.cigars,
                 hours=3 if case == 'register' else 0)
    data = gx.campaign(game)
    check(data[861] == outcome.share and data[886:890] == rng_after(outcome.draws - 334).to_bytes(4, 'big'),
          f'{case}: police share or RNG')
    taps(game, 'ASS')  # dismiss Fahndung, skip chapter and Briggs's call
    check(struct.unpack_from('>H', data, 724)[0] + 167 == outcome.minute, f'{case}: inquiry clock')


def bag_recovery(game, title, world, glyphs):
    gx.open_kiosk(game)
    plan = Kiosk(game, world, glyphs)
    plan.route('R23U5', 28)
    plan.text(4, 3, 'Brecheisen einsetzen')
    taps(game, 'CD')  # the two-person menu starts at Switch
    plan.text(3, 2, 'Warten')
    plan.text(20, 2, '1 Sek.')
    plan.route('A', 31)
    plan.action(2, 3, 0)  # WAIT

    taps(game, 'Z')
    plan.text(3, 2, 'Werkzeug Brecheisen')
    plan.text(12, 5, '15')
    taps(game, 'B')  # cancel without using the tool
    plan.expect(31)
    plan.text(4, 3, 'Brecheisen einsetzen')
    taps(game, 'Z')
    plan.route('A', 76)
    plan.action(5, 45, 20032, 9510)  # USE crowbar
    plan.route('CU3A', 85)
    plan.action(9, 9, 20032)  # CLOSE
    plan.route('U', 85)
    plan.text(3, 2, 'Weg versperrt')
    plan.route('A', 94)
    plan.action(8, 9, 20032)  # OPEN by hand

    plan.route('U32R5A', 161)
    plan.action(5, 30, 20039, 9510)
    plan.route('A', 170)
    plan.text(8, 1, '190')
    plan.route('CU2A', 179)
    plan.action(7, 9, 9701, 9602)  # DROP into the first bag
    plan.text(8, 1, '0  ')
    plan.text(4, 3, 'Ziel schliessen')
    plan.text(7, 7, 'Kasse')
    plan.route('L5D5U', 190)  # face the bag at (100,100) from (90,108)
    plan.text(4, 3, 'Geld nehmen')
    plan.route('A', 199)
    plan.action(6, 9, 9701, 9602)  # TAKE from the bag, not the register
    plan.text(8, 1, '190')
    plan.route('D33L23', 255)
    plan.text(30, 1, 'Am Auto')
    plan.escape(256, [(44, 174), (64, 174)])
    plan.totals(0, 132, 3, 120)
    plan.totals(1, 0, 0, 0)
    police(game, Panel(title), 'bag')
    checkpoint(game, 'bag')
    taps(game, 'DAAS')  # leave for Holland Street and skip to the sailor question
    reply = game.screen()[-80*320*game.pixel_size:]
    taps(game, 'D')
    check(not game.screen().endswith(reply), 'Start skipped the sailor decision')
    taps(game, 'U')
    check(game.screen().endswith(reply), 'could not reselect the first sailor answer')
    taps(game, 'AC')  # confirm, then skip the remaining prose
    check(game.screen() == title, 'showing Gludo the loot did not end the game')
    data = gx.campaign(game)
    check(data[865] == 2 and data[877] == 1, 'showing the goods did not lead to prison')
    gx.contact_order(data, (21, *gx.KIOSK_ORDER))
    print(f'{game.hz} Hz: wait, crowbar, close/reopen, drop/recover, idle Justin, escape at 256 OK', flush=True)


def hire_justin(game):
    game.tap(*gx.TO_ROOM, wait=25)
    taps(game, 'AU2AYD2A2DA4B', wait=25)  # back to Fat Man's; speak to Justin and accept


def preview_crowbar(game, panel):
    before = gx.campaign(game)
    shop = game.screen()[-320*80*game.pixel_size:]
    taps(game, 'S')
    panel.capture(game, 'Mary before the kiosk')
    panel.text(80, 160, 'Darüber gibt es nicht viel zu sagen.', panel.paper, 6)
    taps(game, 'B')
    check(game.screen().endswith(shop), 'crowbar explanation changed the purchase list')
    taps(game, 'SAA')
    panel.capture(game, 'crowbar before purchase')
    panel.text(52, 188, 'Holztür', panel.paper, 6)
    panel.text(238, 188, '00:15', panel.gold, 6)
    taps(game, 'B')
    check(game.screen().endswith(shop), 'crowbar inspection changed the purchase list')
    gx.same_campaign(before, gx.campaign(game), 'crowbar preview')


def preview_jeep(game, panel):
    taps(game, 'DAUAUAUAA', wait=25)  # taxi to Cars & Vans, parking lot, buy
    before = gx.campaign(game)
    stock = game.screen()[-320*80*game.pixel_size:]
    taps(game, 'S')
    panel.capture(game, 'Marc before the kiosk')
    panel.text(52, 157, 'Jeep 1940', panel.gold, 6)
    panel.text(238, 166, '$1010', panel.gold, 6)
    taps(game, 'B')
    check(game.screen().endswith(stock), 'Jeep inspection changed the purchase list')
    gx.same_campaign(before, gx.campaign(game), 'Jeep preview')
    taps(game, 'BDADAD3A3B', wait=25)  # keep the Fiat, taxi home


def justin_tools(game, world, glyphs, *, reopen=False, preview=None):
    hire_justin(game)
    taps(game, 'ADA4RAD2ADA', wait=25)  # free taxi to Watling Street, Mary's purchase list
    crowbar = preview is not None
    if crowbar:
        taps(game, 'D3')
        preview_crowbar(game, preview)
        taps(game, 'A2U2A2UA2BUA')  # buy crowbar, axe and hammer, leave the shop
        preview_jeep(game, preview)
        gx.arrival(game, 915, 0x333bf6e3, money=5)
    else:
        taps(game, 'DA2UA2BUADAD2A3B', wait=25)  # axe and hammer only, taxi home
        gx.arrival(game, 863, rng_after(SHOP_DRAWS), money=11)
    gx.select_kiosk(game)
    plan = Kiosk(game, world, glyphs)
    if reopen:  # desktop AXE: Matt waits a minute while Justin does the job
        plan.wait(180)
    plan.route('CA', 0)
    plan.text(11, 0, 'Justin White')
    for walk, tick, name, tool, target, seconds in (
            ('R13U5', 18, 'Axt', 9504, DOOR, 31),
            ('U32R5', 166 if reopen else 148, 'Hammer', 9503, TILL, 15)):
        plan.route(walk, tick)
        taps(game, 'Z')
        if crowbar:
            plan.text(12, 2, 'Brecheisen')
            taps(game, 'R')
        plan.text(12, 2, name)
        plan.text(12, 5, str(seconds))
        plan.route('A', tick + 3 * seconds)
        plan.action(5, 3 * seconds, target, tool, slot=1)
        if reopen:
            plan.close_reopen(target, slot=1)
    plan.text(4, 3, 'Geld nehmen')
    return plan


def tools(game, title, world, glyphs):
    plan = justin_tools(game, world, glyphs, preview=Panel(title))
    plan.route('CA', 0)  # Matt's track is still empty
    leave_organization(game, 'B')
    data = gx.campaign(game)
    check(struct.unpack_from('>2I', data, 270) == (0x100020d, 1 << 14), 'lost tools or Fiat on cancel')
    gx.password(game)
    taps(game, 'A2S')
    plan.expect(0)
    plan.route('CA', 193)  # Justin's work survived B on Matt's empty track
    plan.action(5, 45, TILL, 9503, slot=1)
    gx.same_campaign(data, gx.campaign(game), 'resume after tool preview')
    leave_organization(game, 'CYA')  # explicitly discard before the next campaign
    taps(game, 'B')
    check(game.screen() == title, 'hotel did not return to title after cancelling')
    print(f'{game.hz} Hz: Mary and Marc previews, Justin used axe and hammer, cancelled to hotel OK', flush=True)


def checkpoint(game, case, *, home=False):
    data = gx.campaign(game)
    outcome = OUTCOMES[case]
    four = case == 'four'
    no_tools = case in ('empty', 'four')
    sold = home and outcome.cash
    # FOUR is a legacy password. Only meetings during this session count.
    order = () if four else gx.KIOSK_ORDER[2:] if no_tools else gx.KIOSK_ORDER
    if home:
        order = (21, *order)  # Gludo
    if sold:
        order = (13, *order)  # Maloya
    gx.contact_order(data, order)
    # Campaign.shop.owned follows 131 two-byte history entries and stock.
    tools, cars = struct.unpack_from('>2I', data, 262 + 8)
    bought = () if no_tools else (9504, 9503) if case in ('driver', 'axe') else (9510,)
    expected = sum(1 << (tool - 9501) for tool in (9501, 9525, *bought))  # hand, foot, purchases
    check(tools == expected, f'expected tools {expected:#x}, got {tools:#x}')
    check(cars == 1 << (16 if four else 14), f'{case}: wrong car mask {cars:#x}')
    roster = (9801, 9814, 9840, 9845) if four else (9801, 9840)
    learned_skills(data, roster, outcome.locks)
    police_memory(data, roster, outcome.recognition, 17 if four else 15, 255 if case == 'register' else 90)
    for person in roster[1:]:
        check(data[281+4*(person-9801)] == 7, f'{case}: crew member {person} not released')
    check(data[730:732] == bytes([0, 1]) and data[862:866] == bytes([1, 1, 0, 0]),
          'expected completed kiosk and first London milestone')
    money, gross, payout = struct.unpack_from('>III', data, 512)
    share = data[861]
    clock = struct.unpack_from('>IH', data, 720)
    inventory = struct.unpack_from('>49I', data, 524)
    cash = 0 if sold else outcome.cash
    check((inventory[2], inventory[10], sum(inventory)) == (cash, outcome.cigars, cash + outcome.cigars),
          f'{case}: London loot {inventory}')
    check(share == outcome.share and (gross, payout) == ((outcome.gross, outcome.payout) if sold else (0, 0)),
          f'{case}: £{gross} at {share}% paid £{payout}')
    cost = 0 if no_tools else 6 if bought == (9510,) else 5 + 2
    check(money == 18 - cost + payout, f'£18 less £{cost} plus £{payout} left £{money}')
    day, minute, draws = 712897, outcome.minute, outcome.draws
    if home:
        # Walk home directly or via Maloya. The late draft resumes after closing.
        minute += 81 if sold else 48
        draws += 284 + bool(outcome.cigars) if sold else 173
        if case == 'standard':
            day += 1
            minute += 11 * 60 - 1440
            draws += 22
    check(clock == (day, minute), f'{case}: expected minute {minute}, got {clock}')
    rng, = struct.unpack_from('>I', data, 886)
    check(rng == rng_after(draws), f'{case}: expected {draws} draws, got RNG {rng:#x}')
    counts = struct.unpack_from('>131H', data)
    holland = 3 if four else 5 if no_tools else 6
    check((counts[53], counts[6], counts[55]) ==
          (holland + home + bool(sold), 0 if no_tools else 2, int(not no_tools)),
          f'{case}: Holland, taxi or free ride history')
    check((counts[63:67], counts[49]) == ((0, 1, int(home), 1), int(bool(sold))),
          f'{case}: police, first job, sailor, call or dealer history')
    check(data[873:885] == bytes([1, 2, 0, 0, 2 if home else 0, 1, 0, 0, 0, 0, 0, int(bool(sold))]),
          f'{case}: unexpected choices or dealer')
    return data


def driver_job(game, title, world, glyphs):
    plan = justin_tools(game, world, glyphs)
    plan.route('A', 202)
    plan.action(6, 9, 20039, 9602, slot=1)
    plan.text(8, 1, '190')
    plan.route('L5D37L13', 257)
    plan.text(30, 1, 'Am Auto')
    plan.escape(258, [(44, 174), (64, 174)])
    plan.totals(0, 0, 0, 0)
    plan.totals(1, 110, 0, 147)
    return london(game, title, 'driver')


def adventure(game, title, world, glyphs):
    gx.open_kiosk(game)
    before = gx.campaign(game)
    plan = Kiosk(game, world, glyphs)
    plan.pins((44, 174))
    plan.route('R23U5AU32R5A2', 149)
    plan.action(6, 9, TILL, CASH)
    plan.pins((100, 100))
    game.tap('start')
    plan.text(1, 0, 'VORSCHAU')
    plan.pins((44, 174))
    taps(game, 'SB')  # decline commitment; B again returns to editing
    plan.text(1, 0, 'VORSCHAU')
    gx.same_campaign(before, gx.campaign(game), 'cancel commitment')
    plan.route('B', 149)  # return to editing the same track
    plan.action(6, 9, TILL, CASH)
    plan.route('B', 140)  # undo the TAKE
    plan.action(5, 30, TILL, 9510)
    plan.text(4, 3, 'Geld nehmen')
    taps(game, 'C')
    plan.text(3, 2, 'Wechseln zu')
    plan.text(20, 2, 'Justin White')
    plan.route('A', 0)
    plan.text(11, 0, 'Justin White')
    gx.same_campaign(before, gx.campaign(game), 'editing kiosk plan')
    leave_organization(game, 'B')  # leave on Justin's empty track
    gx.password(game)
    taps(game, 'A2S')  # the hotel remembers Justin and the only car
    plan.expect(0)
    plan.text(11, 0, 'Justin White')
    plan.route('SAZ', 140)  # review the retained Matt track from the empty partner
    plan.text(1, 3, 'Spurende')
    plan.route('B', 0)
    plan.text(11, 0, 'Justin White')
    plan.route('CA', 140)
    plan.action(5, 30, TILL, 9510)
    plan.route('AL5D37L23', 214)
    plan.route('CA', 0)
    plan.text(11, 0, 'Justin White')
    plan.wait(214)  # reproduce reference/driver.json: 180 + 30 + 3 + 1
    plan.route('CA', 214)
    plan.text(11, 0, 'Matt Stuvysunt')
    plan.text(8, 1, '190')
    plan.text(30, 1, 'Am Auto')
    plan.escape(215, [(44, 174), (64, 174)], live_pins=True)
    plan.totals(0, 130, 0, 84)
    plan.totals(1, 0, 214, 0)
    code, state = london(game, title, 'standard')
    check(code == STANDARD_PASSWORD, f'unexpected Justin password: {code}')
    print(f'{game.hz} Hz: pins, undo, cancel, Justin WAIT 214, escape at 215 and police OK', flush=True)
    return code, state


def open_door(game, world, glyphs, *, justin=False, prepared=False):
    if not prepared:
        gx.open_kiosk(game)
    plan = Kiosk(game, world, glyphs)
    if justin:
        plan.wait(180)
        plan.route('CA', 0)
        plan.text(11, 0, 'Justin White')
        plan.route('R13U5A', 63)
    else:
        plan.route('R23U5A', 73)
    plan.action(5, 45, DOOR, 9510, slot=int(justin))
    return plan


def open_safe(game, world, glyphs, *, justin=False, prepared=False):
    plan = open_door(game, world, glyphs, justin=justin, prepared=prepared)
    plan.route('U39A', 126 if justin else 136)
    plan.action(5, 24, SAFE, 9510, slot=int(justin))
    # TOBAETA0.REL lists the cigar box before cash at safe 20036.
    plan.text(4, 3, 'Eine Zigarren')
    return plan


def london(game, title, case):
    outcome = OUTCOMES[case]
    police(game, Panel(title), case)
    state = checkpoint(game, case)
    code = job_password(game)
    taps(game, 'B')
    check(game.screen() == title, f'{case}: hotel did not return to title')
    print(f'{game.hz} Hz: {case} police {outcome.recognition}, £{outcome.cash}/£{outcome.cigars} unsold, '
          f'{outcome.share}%, hotel {outcome.minute // 60}:{outcome.minute % 60:02}, '
          f'{outcome.draws} draws OK', flush=True)
    return code, state


def visit(game, title, case):
    outcome = OUTCOMES[case]
    taps(game, 'DAASDAA')  # leave room, fast forward and deny knowing the sailor
    check(gx.campaign(game)[877] == 2, f'{case}: missing denial')
    if outcome.cash:
        if case == 'standard':
            taps(game, 'C11')  # wait on Holland Street until Maloya opens
        taps(game, 'D3ADADA')  # Maloya → Handel → request offers
        panel = Panel(title)
        panel.capture(game, f'{case} cash offer')
        for i, text in enumerate(('Sie haben Geld', f'im Wert von {outcome.cash} Pfund.',
                                  f'Ich biete Ihnen {outcome.gross} Pfund.', f'Matt: ${outcome.payout}')):
            panel.text(80, 160 + 11*i, text, panel.paper, 6)
        before = gx.campaign(game)
        taps(game, 'A')
        if case == 'register':
            reply = game.screen()[-320*80*game.pixel_size:]
            taps(game, 'D')
            check(not game.screen().endswith(reply), 'missing refusal choice')
            taps(game, 'U')
            check(game.screen().endswith(reply), 'cannot reselect acceptance')
        gx.same_campaign(before, gx.campaign(game), 'unconfirmed sale')
        taps(game, 'A')
        if outcome.cigars:
            taps(game, 'ADA')  # keep every cigar
        taps(game, 'BUA')
    taps(game, 'AAB')  # home via reception
    return checkpoint(game, case, home=True)


def review(plan):
    """Review Matt's register route alongside a single 214-tick wait."""
    game = plan.game
    before = gx.campaign(game)
    plan.route('CDL3ZU11R', 0)  # 180 + 11 seconds + 1 tick
    plan.text(20, 2, '71    + 1/3 Sek.')
    plan.text(20, 3, '214   Ticks')
    plan.route('A', 214)
    plan.action(2, 214, 0, slot=1)
    game.frames(game.hz, 'start')
    game.frames(12)
    plan.expect(0)
    plan.text(1, 0, 'VORSCHAU')
    plan.text(11, 0, 'Justin White')
    plan.text(20, 2, 'Dauer 214')
    plan.text(1, 3, 'Wartet')
    plan.route('AY2', 28)
    plan.text(11, 0, 'Matt Stuvysunt')
    plan.text(20, 2, 'Dauer 45')
    plan.text(14, 3, 'Brecheisen')
    plan.pins((90, 164))
    plan.route('D2LU', 30)
    plan.route('Z', 214)
    plan.text(1, 3, 'Spurende')
    plan.text(8, 1, '190')
    taps(game, 'X3', wait=55)
    plan.expect(149)
    state = plan.actor(0), plan.actor(1)
    plan.route('L', 148)
    plan.text(8, 1, '0  ')
    plan.text(14, 3, 'Geld')
    plan.route('R', 149)
    plan.text(8, 1, '190')
    check(state == (plan.actor(0), plan.actor(1)), 'seek changed a burglar at tick 149')
    plan.route('A', 149)
    plan.text(11, 0, 'Justin White')
    plan.text(1, 3, 'Wartet')
    plan.route('CA', 0)
    plan.route('B', 214)
    plan.text(1, 0, 'PLANUNG')
    plan.text(11, 0, 'Justin White')
    plan.route('B', 0)  # undo only the wait to restore the SDL REGISTER plan
    gx.same_campaign(before, gx.campaign(game), 'review and undo')
    print(f'{game.hz} Hz: 214-tick wait, both tracks, pins, till at 148/149, resume and undo OK', flush=True)


def register_plan(game, world, glyphs):
    plan = open_door(game, world, glyphs)
    plan.route('U32R5A', 140)
    plan.action(5, 30, TILL, 9510)
    plan.take(149, TILL, CASH, 190)
    plan.route('L5D37L23', 214)
    plan.route('CA', 0)  # desktop REGISTER switches but leaves Justin idle
    plan.text(11, 0, 'Justin White')
    review(plan)
    plan.escape(215, [(44, 174), (64, 174)])
    plan.totals(0, 130, 0, 84)
    plan.totals(1, 0, 0, 0)


def register_job(game, title, world, glyphs):
    register_plan(game, world, glyphs)
    return london(game, title, 'register')


def safe_only_job(game, title, world, glyphs):
    plan = open_safe(game, world, glyphs, justin=True)
    plan.take(135, SAFE, CIGARS, 100, slot=1)
    plan.take(144, SAFE, CASH, 190, slot=1)
    plan.route('D7D37L13', 201)
    plan.escape(202, [(44, 174), (64, 174)])
    plan.totals(0, 0, 180, 0)
    plan.totals(1, 114, 0, 87)
    return london(game, title, 'safe')


def axe_job(game, title, world, glyphs):
    plan = justin_tools(game, world, glyphs, reopen=True)
    plan.take(238, TILL, CASH, 190, slot=1)
    plan.route('L5D37L13', 293)
    plan.escape(294, [(44, 174), (64, 174)])
    plan.totals(0, 0, 180, 0)
    plan.totals(1, 110, 0, 183)
    return london(game, title, 'axe')


def both_containers(game, world, glyphs, *, handoff=False, prepared=False):
    # BOTH and HANDOFF take the safe cash first, then the cigars and till.
    plan = open_safe(game, world, glyphs, prepared=prepared)
    taps(game, 'Z')
    plan.text(3, 2, 'Nehmen')
    plan.text(12, 2, 'Eine Zigarren')
    plan.text(12, 3, 'Geld')
    plan.text(3, 4, 'Schliessen')
    for key, name in (('R', 'Geld'), ('L', 'Eine Zigarren'), ('R', 'Geld')):
        plan.route(key, 136)
        plan.text(12, 2, name)
    plan.take(145, SAFE, CASH, 90)
    plan.take(154, SAFE, CIGARS, 190)
    if handoff:
        plan.close_reopen(SAFE)
    plan.route('D7R5A', 214 if handoff else 196)
    plan.action(5, 30, TILL, 9510)
    plan.take(223 if handoff else 205, TILL, CASH, 380)
    return plan


def both_job(game, title, world, glyphs, *, prepared=False):
    # BlastEm resumes the pre-job password and calls select_kiosk before entry.
    plan = both_containers(game, world, glyphs, prepared=prepared)
    plan.route('L5D37L23', 270)
    plan.route('CA', 0)
    plan.wait(180)
    plan.escape(271, [(44, 174), (64, 174)], loot=380)
    plan.totals(0, 144, 0, 126)
    plan.totals(1, 0, 180, 0)
    code, state = london(game, title, 'both')
    check(code == SAFE_PASSWORD, f'unexpected safe and register password: {code}')
    return code, state


def handoff_job(game, title, world, glyphs):
    plan = both_containers(game, world, glyphs, handoff=True)
    plan.route('CU2', 223)
    plan.text(20, 2, 'Eine Zigarren')
    plan.route('R', 223)
    plan.text(20, 2, 'Geld')
    plan.route('A', 232)
    plan.action(7, 9, BAG, CASH)
    plan.text(8, 1, '100')  # Matt keeps the cigar box, drops both cash links
    plan.text(4, 3, 'Ziel schliessen')
    plan.route('L5D37L23', 297)
    plan.route('CA', 0)
    plan.wait(180)
    plan.route('R13U33', 226)
    plan.text(8, 1, '380')
    plan.text(4, 3, 'Keine Aktion in Reichweite')
    plan.wait(6)  # Matt's drop completes at 232
    plan.text(8, 1, '100')
    plan.text(4, 3, 'Geld nehmen')
    plan.wait(3)
    plan.take(244, BAG, CASH, 380, slot=1)
    plan.route('D33L13', 290)
    plan.escape(298, [(44, 174), (64, 174)], loot=380)
    plan.totals(0, 144, 0, 153)
    plan.totals(1, 92, 189, 9)
    return london(game, title, 'handoff')


def cigars_job(game, title, world, glyphs):
    plan = open_safe(game, world, glyphs)
    # Face two separate bags and the open safe from (86,86). Browse without
    # advancing the clock, then clear Matt's track for the desktop case.
    before = gx.campaign(game)
    plan.route('ACU2AACU2AL2DU', 176)
    plan.text(7, 7, 'Beutesack')
    plan.text(4, 3, 'Eine Zigarren')
    plan.route('X', 176)
    plan.text(7, 7, 'Wertschrank')
    plan.route('Y', 176)
    plan.text(4, 3, 'Eine Zigarren')
    plan.route('Y', 176)
    plan.text(4, 3, 'Geld nehmen')
    game.tap('x+y', wait=12)
    plan.text(4, 3, 'Geld nehmen')
    plan.route('ZB', 176)
    plan.text(4, 3, 'Geld nehmen')
    plan.route('ZA', 185)
    plan.action(6, 9, BAG + 1, CASH)
    plan.route('B', 176)
    plan.text(4, 3, 'Eine Zigarren')
    plan.route('CUAA', 0)
    gx.same_campaign(before, gx.campaign(game), 'cycle targets, undo and clear')
    plan.route('R23U5AU39A', 136)
    plan.take(145, SAFE, CIGARS, 100)
    plan.text(4, 3, 'Geld nehmen')  # leave all the cash behind
    plan.route('D7D37L23', 212)
    plan.route('CA', 0)
    plan.wait(180)
    plan.escape(213, [(44, 174), (64, 174)], loot=100)
    plan.totals(0, 134, 0, 78)
    plan.totals(1, 0, 180, 0)
    return london(game, title, 'cigars')


def empty_job(game, title, world, glyphs):
    # Desktop EMPTY: no tools, one second for Matt, no actions for Justin.
    hire_justin(game)
    taps(game, 'A3B')  # walk home without visiting Mary
    gx.arrival(game, 773, rng_after(PUB_DRAWS), money=18)
    gx.select_kiosk(game)
    plan = Kiosk(game, world, glyphs)
    plan.wait(3)
    plan.action(2, 3, 0)
    plan.route('CA', 0)
    plan.escape(4, [(44, 174), (64, 174)], loot=0)
    plan.totals(0, 0, 3, 0)
    plan.totals(1, 0, 0, 0)
    return london(game, title, 'empty')


def four_tracks(game, title, world, glyphs):
    # Synthetic pre-job password from fullCrew() in tests/organize.c.
    # A four-seat Morris and three recruits; Justin drives from slot 2.
    gx.enter(game, FOUR)
    taps(game, 'A2DADADAADAAS')
    plan = Kiosk(game, world, glyphs)
    names = ('Matt Stuvysunt', 'Frank Maloya', 'Justin White', 'Richard Doil')
    for who in names[1:]:
        plan.route('CA', 0)
        plan.text(11, 0, who)
    plan.wait(3)
    plan.route('CA', 0)
    plan.text(11, 0, names[0])
    plan.escape(4, [(44, 174), (64, 174), (84, 174), (104, 174)], loot=0)
    for slot in range(4):
        plan.totals(slot, 0, 3 if slot == 3 else 0, 0)
    return london(game, title, 'four')


def restore(core, rom, symbols, hz, code, case, home):
    with console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, code)  # also read the hotel password back through the UI
        state = checkpoint(game, case, home=home)
        onward = None
        if not home:
            after = visit(game, title, case)
            onward = job_password(game), after
        taps(game, 'B')
        check(game.screen() == title, 'restored hotel did not return to title')
        return state, onward


def hud_font(rom, symbols):
    font, = addresses(symbols, 'speech_font')
    return rom.read_bytes()[font:font + 98 * 7]


def run(core, rom, symbols, hz, review_only=False):
    world = world_offset(symbols)
    glyphs = hud_font(rom, symbols)
    if review_only:
        with console(core, rom, symbols, hz) as (game, _):
            register_plan(game, world, glyphs)
            print(f'{hz} Hz: register playback, escape at tick 215 OK')
        return
    with console(core, rom, symbols, hz) as (game, title):
        bag_recovery(game, title, world, glyphs)
        tools(game, title, world, glyphs)
        saves = {
            'standard': adventure(game, title, world, glyphs),
            'driver': driver_job(game, title, world, glyphs),
            'register': register_job(game, title, world, glyphs),
            'safe': safe_only_job(game, title, world, glyphs),
            'both': both_job(game, title, world, glyphs),
            'handoff': handoff_job(game, title, world, glyphs),
            'axe': axe_job(game, title, world, glyphs),
            'cigars': cigars_job(game, title, world, glyphs),
            'empty': empty_job(game, title, world, glyphs),
            'four': four_tracks(game, title, world, glyphs),
        }
    for case, (code, before) in saves.items():
        for home in (False, True):
            with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
                after, onward = pool.submit(restore, core, rom, symbols, hz, code, case, home).result()
            gx.same_campaign(before, after, f'{case} cold restore')
            day, minute = struct.unpack_from('>IH', after, 720)
            wallet, gross, net = struct.unpack_from('>III', after, 512)
            stage = 'home' if home else 'pending'
            print(f'{hz} Hz: {case} {stage} cold restore {code} ({len(code)} characters), '
                  f'{day} {minute // 60}:{minute % 60:02}, £{gross} gross, £{net} net, '
                  f'£{wallet} wallet, RNG {after[886:890].hex()} OK', flush=True)
            if onward:
                code, before = onward


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    parser.add_argument('--review-only', action='store_true',
                        help='check the two-track timeline through escape and stop at Fahndung')
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz, args.review_only)
