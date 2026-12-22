#!/usr/bin/env python3
"""Play the zoom and full kiosk planners with a three-button pad in Genesis Plus GX.

Run python3 -B genesis/tests/kiosk_ui.py --hz 60 and repeat with --hz 50.
Requires the local core, ROM and matching SGDK symbols used by cartridge.py.
Only the hotel password carries over to the fresh emulator process.
"""

import argparse
from concurrent.futures import ProcessPoolExecutor
import multiprocessing
from pathlib import Path
import struct

import cartridge as gx
from cartridge import check
from crown import addresses, ram
from longplay import Finale, console, taps, world_offset
from lookout import hud
from password_ui import Panel


def zoom(game, steps):
    # kiosk.c's SDL action ends. Always use A for quick interactions: C
    # should open the full editor even while facing a usable target.
    for button, end in steps:
        count = end.count - game.actor('plan').count
        game.tap(*([button] * count), wait=3)
        game.expect(gx.EDIT, end, f'zoom at tick {end.ticks}')


class Kiosk(Finale):
    """Share the crew checks for both zoom imports and direct entry."""

    def __init__(self, game, world, glyphs, *, direct=False):
        self.game = game
        self.world = world
        self.clock = world + 4 + 8 * 42  # Crew.job, then eight CrewActors
        self.glyphs = glyphs
        self.duration = 1
        self.starford = False  # Finale.wait is used on Justin's editable track
        end = gx.START
        if not direct:
            end = game.actor('plan')
            game.tap('c', wait=55)
        self.expect(end.ticks)  # import seeks at most 16 ticks per update
        self.text(1, 0, 'PLANUNG')
        self.text(11, 0, 'Matt Stuvysunt')
        self.text(8, 1, f'{end.loot:<3}')
        xy = struct.unpack_from('>HH', self.actor(0), 28)
        check(xy == (end.x, end.y), f'planner entry at tick {end.ticks}: Matt at {xy}')

    def text(self, column, row, expected):
        hud(self.game.screen(), self.glyphs, column, row, expected)

    def actor(self, slot):
        return ram(self.game, self.world + 4 + slot * 42, 42)

    def action(self, kind, ticks, target, param=0, slot=0):
        actual = struct.unpack_from('>BxHII', self.actor(slot))
        expected = kind, ticks, target, param
        check(actual == expected, f'actor {slot} tick {self.ticks()}: expected {expected}, got {actual}')

    def totals(self, slot, walk, wait, work):
        actual = struct.unpack_from('>III', self.actor(slot), 16)
        check(actual == (walk, wait, work), f'actor {slot}: walk/wait/work ticks {actual}')

    def escape(self, tick, positions):
        self.replay(tick, 0, 0, positions)
        self.text(1, 0, 'KIOSK / ERGEBNIS')
        self.text(2, 2, 'Mit der Beute entkommen!')
        self.text(23, 3, str(tick // 3))
        self.text(23, 4, '190')
        self.text(4, 6, 'Zum Titel' if len(positions) == 1 else 'Weiter')


def shortcut(game, title, world, glyphs, route):
    taps(game, 'DA13')  # directly to the pub, accept Briggs's offer
    game.expect(gx.EDIT, gx.START, 'pub shortcut')
    zoom(game, route[:2])
    plan = Kiosk(game, world, glyphs)
    plan.text(4, 3, 'Brecheisen einsetzen')
    taps(game, 'C')
    plan.text(3, 2, 'Warten')
    plan.text(20, 2, '1 Sek.')
    plan.route('A', 31)
    plan.action(2, 3, 0)  # WAIT

    game.tap('c+a', wait=55)
    plan.text(3, 2, 'Werkzeug Brecheisen')
    plan.text(12, 3, '15')
    taps(game, 'B')  # cancel without using the tool
    plan.expect(31)
    plan.text(4, 3, 'Brecheisen einsetzen')
    game.tap('c+a', wait=55)
    plan.route('A', 76)
    plan.action(5, 45, 20032, 9510)  # USE crowbar
    plan.route('CD3A', 85)
    plan.action(9, 9, 20032)  # CLOSE
    plan.route('U', 85)
    plan.text(3, 2, 'Weg versperrt')
    plan.route('A', 94)
    plan.action(8, 9, 20032)  # OPEN by hand

    plan.route('U32R5A', 161)
    plan.action(5, 30, 20039, 9510)
    plan.route('A', 170)
    plan.text(8, 1, '190')
    plan.route('CU3A', 179)
    plan.action(7, 9, 9701, 9602)  # DROP into the first bag
    plan.text(8, 1, '0  ')
    plan.text(4, 3, 'Geld nehmen')
    plan.route('A', 188)
    plan.action(6, 9, 9701, 9602)  # TAKE from the bag, not the register
    plan.text(8, 1, '190')
    plan.route('L5D37L23', 253)
    plan.text(30, 1, 'Am Auto')
    plan.escape(254, [(44, 174)])
    plan.totals(0, 130, 3, 120)
    taps(game, 'A')
    check(game.screen() == title, 'shortcut result did not return to title')
    print(f'{game.hz} Hz: solo wait, crowbar, close/reopen, drop/recover, escape at 254 OK', flush=True)


def organize(game, purchases='A'):
    game.tap(*(['a'] * 7), *gx.HOTEL, *(['a'] * 12), wait=25)
    taps(game, 'A' + purchases + 'BA4S')  # Mary, Justin White, Fiat, start planning


def justin_tools(game, world, glyphs, *, crowbar):
    # Mary's list stays in ID order after purchase. From the crowbar go up
    # past the gloves to the axe (£5), then up again to the hammer (£2).
    organize(game, ('A' if crowbar else '') + 'U2AUA')
    if crowbar:
        game.expect(gx.EDIT, gx.START, 'organization with all three tools')
    plan = Kiosk(game, world, glyphs, direct=not crowbar)
    plan.route('CA', 0)
    plan.text(11, 0, 'Justin White')
    for walk, tick, name, tool, target, seconds in (
            ('R13U5', 18, 'Axt', 9504, 20032, 31),
            ('U32R5', 148, 'Hammer', 9503, 20039, 15)):
        plan.route(walk, tick)
        game.tap('c+a', wait=55)
        if crowbar:
            plan.text(12, 2, 'Brecheisen')
            taps(game, 'R')
        plan.text(12, 2, name)
        plan.text(12, 3, str(seconds))
        plan.route('A', tick + 3 * seconds)
        plan.action(5, 3 * seconds, target, tool, slot=1)
    plan.text(4, 3, 'Geld nehmen')
    return plan


def tools(game, title, world, glyphs):
    plan = justin_tools(game, world, glyphs, crowbar=True)
    plan.route('CA', 0)  # Matt's track is still empty
    taps(game, 'B')
    game.expect(gx.EDIT, gx.START, 'cancel Justin tool route')
    taps(game, 'B')
    check(game.screen() == title, 'empty zoom plan did not return to title')
    print(f'{game.hz} Hz: Justin selected axe and hammer, cancelled to empty zoom plan OK', flush=True)


def checkpoint(game, *, crowbar):
    data = gx.campaign(game)
    # Campaign.shop.owned follows 131 two-byte history entries and stock.
    tools, = struct.unpack_from('>I', data, 262 + 8)
    bought = (9510,) if crowbar else (9504, 9503)
    expected = sum(1 << (tool - 9501) for tool in (9501, 9525, *bought))  # hand, foot, purchases
    check(tools == expected, f'expected tools {expected:#x}, got {tools:#x}')
    check(data[730:732] == bytes([0, 1]) and data[862:866] == bytes([1, 1, 0, 0]),
          'expected completed kiosk and first London milestone')
    money, gross, payout = struct.unpack_from('>III', data, 512)
    share = data[861]
    clock = struct.unpack_from('>IH', data, 720)
    check(not any(data[524:720]), 'loot remained after Maloya sale')
    check(0 < share < 100 and 0 < gross <= 190 and payout == max(1, gross * share // 100),
          f'Maloya sale: £{gross} at {share}% paid £{payout}')
    cost = 6 if crowbar else 5 + 2
    check(money == 18 - cost + payout, f'£18 less £{cost} plus £{payout} left £{money}')
    if crowbar:
        check(gross == 190 and share == 62 and clock == (712897, 892),
              'expected £190 sale, 62% share and hotel at 14:52')
    return tools, money, gross, payout, share, clock


def driver_job(game, title, world, glyphs):
    plan = justin_tools(game, world, glyphs, crowbar=False)
    plan.route('A', 202)
    plan.action(6, 9, 20039, 9602, slot=1)
    plan.text(8, 1, '190')
    plan.route('L5D37L13', 257)
    plan.text(30, 1, 'Am Auto')
    plan.escape(258, [(44, 174), (64, 174)])
    plan.totals(0, 0, 0, 0)
    plan.totals(1, 110, 0, 147)
    taps(game, 'A')
    panel = Panel(title)
    panel.capture(game, 'driver job police report')
    panel.text(58, 178, 'Justin White', panel.paper, 6)
    taps(game, 'SA')  # skip to Maloya and accept the offer
    panel.capture(game, 'driver job settlement')
    taps(game, 'AS')  # hotel, London
    state = checkpoint(game, crowbar=False)
    _, money, gross, payout, share, _ = state
    for y, value in ((172, gross), (184, gross - payout), (196, payout)):
        amount = f'${value}'
        panel.text(256 - 6 * len(amount), y, amount, panel.gold if y == 196 else panel.paper, 6)
    code = gx.password(game)
    taps(game, 'B')
    check(game.screen() == title, 'driver job did not return to title')
    print(f'{game.hz} Hz: Justin alone with axe and hammer, escape at 258, '
          f'£{gross} sale, {share}% paid £{payout}, £{money} in hand OK', flush=True)
    return code, state


def adventure(game, title, world, glyphs, route):
    organize(game)
    game.expect(gx.EDIT, gx.START, 'organization with crowbar')
    zoom(game, route[:7])
    partial = route[6][1]
    before = game.screen()
    # Plan.end, count and every recorded action, including the two crowbar uses.
    saved = gx.ram_bytes(game, 'plan', 12 + partial.count)
    plan = Kiosk(game, world, glyphs)
    plan.action(6, 9, 20039, 9602)
    plan.route('B', 140)  # undo only in the full editor
    plan.action(5, 30, 20039, 9510)
    plan.text(4, 3, 'Geld nehmen')
    taps(game, 'C')
    plan.text(3, 2, 'Wechseln zu')
    plan.text(20, 2, 'Justin White')
    plan.route('A', 0)
    plan.text(11, 0, 'Justin White')
    taps(game, 'B')  # leave on Justin's empty track
    game.expect(gx.EDIT, partial, 'cancel full editor')
    check(gx.ram_bytes(game, 'plan', len(saved)) == saved and game.screen() == before,
          'cancelling changed the zoom commands or display')

    zoom(game, route[7:])
    plan = Kiosk(game, world, glyphs)
    plan.route('CA', 0)
    plan.text(11, 0, 'Justin White')
    plan.wait(214)  # reproduce reference/driver.json: 180 + 30 + 3 + 1
    plan.route('CA', 214)
    plan.text(11, 0, 'Matt Stuvysunt')
    plan.text(8, 1, '190')
    plan.text(30, 1, 'Am Auto')
    plan.escape(215, [(44, 174), (64, 174)])
    plan.totals(0, 130, 0, 84)
    plan.totals(1, 0, 214, 0)
    taps(game, 'A')
    panel = Panel(title)
    panel.capture(game, 'kiosk police report')
    for y, name, recognition in ((168, 'Matt Stuvysunt', '26'), (178, 'Justin White', '15')):
        panel.text(58, y, name, panel.paper, 6)
        panel.text(220, y, recognition, panel.gold, 6)
    panel.text(220, 188, '90', panel.gold, 6)  # Fiat strike
    panel.text(214, 198, '62', panel.gold, 6)
    taps(game, 'SA2S')  # dealer shortcut, accept Maloya's offer, continue to London
    state = checkpoint(game, crowbar=True)
    code = gx.password(game)
    check(code == 'CJAE8BG56EBH2ASFEZAAKT', f'unexpected Justin/Maloya password: {code}')
    taps(game, 'B')
    check(game.screen() == title, 'hotel did not return to title')
    print(f'{game.hz} Hz: import, cancel, Justin WAIT 214, escape at 215, police and sale OK', flush=True)
    return code, state


def restore(core, rom, symbols, hz, code, crowbar):
    with console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, code)  # also read the hotel password back through the UI
        state = checkpoint(game, crowbar=crowbar)
        taps(game, 'B')
        check(game.screen() == title, 'restored hotel did not return to title')
        return state


def run(core, rom, symbols, hz):
    world = world_offset(symbols)
    font, = addresses(symbols, 'speech_font')
    glyphs = rom.read_bytes()[font:font + 98 * 7]
    route = gx.read_route()
    with console(core, rom, symbols, hz) as (game, title):
        shortcut(game, title, world, glyphs, route)
        tools(game, title, world, glyphs)
        standard = adventure(game, title, world, glyphs, route)
        driver = driver_job(game, title, world, glyphs)
    for crowbar, (code, before) in ((True, standard), (False, driver)):
        with ProcessPoolExecutor(1, mp_context=multiprocessing.get_context('spawn')) as pool:
            after = pool.submit(restore, core, rom, symbols, hz, code, crowbar).result()
        check(after == before, f'{code}: checkpoint changed on restore: {before} -> {after}')
        print(f'{hz} Hz: cold restore {code}, tools, wallet, share and clock OK', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
