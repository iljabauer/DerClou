"""Exercise the one session draft via real six-button input in Genesis Plus GX."""
import argparse
import struct
from unittest.mock import patch

import cartridge as gx
import longplay
from cartridge import check
from crown import addresses, ram
from information_ui import CampaignClock, Panel
from kiosk_ui import FOUR, learned_skills, leave_organization as leave, police_pages
from longplay import taps
from profile_rom import HEAP_END, STACK, Profiler, layout

# B8 Victoria -> Justin by phone -> two street visits to Tante Emma.
EMMA = ('GJAGV6FBVKFAKAAPN2VAJAAAAAABMB6AALWAFAAAEAAAAACAAAACQFNHVFSDPRSC'
        'WYBKF2AS99BKM2S372FYTPBFXLFAE6TZTAFQ6PW34NY5MXLNPDXXA5KKVD4KHB6DV')
# Same recruits, exchanging the Morris for a two-seat Topolino or three-seat Fiat 634 N.
TWO = 'GAFU2588CFABAAESEVEVMN6FKX2SAAZAAUNSB44AC6AE5QC2TBV5S5F2E7JKPK8UFHA7LMF3WQU4YVS8A89'
THREE = 'GAFU2588CFABAAESEVEVMN6FKX2SAAZAAUNSB44ADUMSE5QC2TBV5S5F2E7JKPK8UFHA7LMF3WQU4YVS8A3K'


def editor(game):
    """68000 Editor: building, four 18-byte actors, used, count, byte pool."""
    if 'editor' not in game.symbols:
        for line in gx.SYMBOLS.read_text().splitlines():
            fields = line.split()
            if len(fields) == 3 and fields[2].split('.')[0] == 'editor':
                game.symbols['editor'] = int(fields[0], 16) & 65535
    header = gx.ram_bytes(game, 'editor', 79)
    used, count = struct.unpack_from('>HB', header, 76)
    check(used <= 8064 and count <= 4, 'invalid editor header')
    roster = tuple(struct.unpack_from('>I', header, 8 + i*18)[0] for i in range(count))
    return roster, gx.ram_bytes(game, 'editor', 79 + used)[79:]


class Monitor(Profiler):
    def frames(self, count, button=None):
        if not hasattr(self, 'samples'):
            self.symbols.update(layout(gx.ROM, gx.SYMBOLS))
            self.stack = memoryview(self.ram).cast('B')[-STACK:]
            check(not any(self.stack), 'expected a cold core')
            self.high_water = 0
            self.heap_ready = False
            self.samples = []
        super().frames(count, button)

    def report(self):
        peak, stack, dma, entries = map(max, zip(*self.samples))
        check(self.heap_ready and stack < STACK, 'heap/stack reservation')
        print(f'{self.hz} Hz: {len(self.samples)} frames, minimum free heap '
              f'{HEAP_END - self.symbols["_bend"] - peak}, stack estimate {stack}, '
              f'queued DMA {dma} units / {entries} entries')


def crew(game, roster, car):
    # Mission.crew follows JobPlan, eight tracks, four people and MarketCar.
    address, = addresses(gx.SYMBOLS, 'mission')
    mission = ram(game, address & 65535, 374)
    expected = (509000, *roster, *((0,) * (4-len(roster))), 9840, car, 0)
    check(struct.unpack_from('>I5HBB', mission, 348) == expected and
          mission[12] == mission[346] == len(roster) and mission[372] == 1,
          f'wrong roster, driver, car or capacity for {roster}')
    data = gx.campaign(game)
    check(tuple(9801+i for i in range(58) if data[281+4*i] & 16) == roster, 'crew membership')


def matt_share(data, roster):
    # marketShare: C rounds signed divisions toward zero, including both adjustments.
    def adjust(value, factor, weight):
        percent = int(weight * (factor - 128) / 127)
        return min(90, max(1, value + int(value * percent / 100)))

    people, = addresses(gx.SYMBOLS, 'marketPeople')
    rom = gx.ROM.read_bytes()
    matt, = struct.unpack_from('>H', data, 278)
    total = 0
    for person in roster[1:]:
        i = person - 9801
        skill, known = struct.unpack_from('>HB', data, 278 + 4*i)
        share = (100 // len(roster)) * (skill * 100 // matt) // 92
        share = adjust(share, rom[people + 30*i + 17], 20)
        total += adjust(share, 255 - known, 10)
    return max(1, 100-total)


def report(game, title, roster, clock):
    # Quiet one-second jobs: car strike rises by 40 from 50 (Fiat/Morris)
    # or 120 (Fiat 634 N). Only Justin or Richard leaves a wait trail.
    car, effective, strike, delay, share = {
        2: (15, 59, 90, 9, 61), 3: (26, 116, 160, 0, 10), 4: (17, 44, 90, 9, 1)
    }[len(roster)]
    address, = [a & 65535 for a in addresses(gx.SYMBOLS, 'report') if a & 0xff0000 == 0xff0000]
    data = ram(game, address, 198 + 36*len(roster))
    check(struct.unpack_from('>I', data)[0] == 1, 'elapsed seconds')
    check(data[22:26] == bytes([2, 0, 0, strike]), 'escape, arrest, seizure or strike')
    after = gx.campaign(game)
    learned_skills(after, roster, 50)  # passive gains only, including the idle tracks
    trails = []
    for i, person in enumerate(roster):
        # Only the last burglar waited. Verify the trail and sympathy in track order.
        offset = 198 + 36*i
        trail = (19 if person == 9845 else 24) if person == roster[-1] else 0
        trails.append((0, trail, 0, 0, 0, 0, 0))
        check(struct.unpack_from('>7IB', data, offset) == (*trails[-1], trail//3),
              f'{person}: evidence or suspicion')
        check(after[280+4*(person-9801)] == data[offset+32], f'{person}: learned sympathy')
    police_pages(game, Panel(title), roster, tuple(t[1]//3 for t in trails), car, strike, share, 0,
                 trails=trails, effective=effective, minutes=delay)
    minutes, = struct.unpack_from('>H', data, 18)
    day, minute = struct.unpack_from('>IH', after, 720)
    check(minutes == delay and (day-clock.day)*1440 + minute-clock.minute == 10 + 47 + delay,
          'departure and inquiry duration')
    check(matt_share(after, roster) == share, 'crew share calculation')
    check(after[861:866] == bytes([share, 1, 0, 0, 0]) and
          after[730:732] == bytes([0, 1]) and not any(after[524:720]), 'share or kiosk settlement')
    check(all(after[281+4*(p-9801)] & 25 == 1 for p in roster[1:]), 'crew release')


def commit(game, title, plan, roster):
    clock = CampaignClock(game)
    draft = editor(game)
    taps(game, 'SS')
    check('kein Zur' in game.hud_text(3, 1, 38), 'missing commitment question')
    taps(game, 'BS')
    clock.verify(game, 'review and cancelled confirmation')
    check(editor(game) == draft and not plan.ticks(), 'confirmation changed draft')
    game.tap('a', wait=7)
    clock.advance(27153)
    clock.verify(game, 'commit before playback')
    # Keep B held through the last tick and the unskippable escape picture.
    for _ in range(2 * game.hz):
        if game.ticks() >= 4:
            break
        game.frames(1, 'b')
    check(game.ticks() == 4, 'draft did not reach the escape tick')
    clock.verify(game, 'draft before escape picture')
    gx.wait_for_report(game, 80, button='b')
    plan.expect(4)
    flags, calls, _, _, status = struct.unpack_from('=5H', game.ram, plan.clock + 8)
    check(status & 255 == 1 and not flags and not calls, 'quiet playback completion')
    for slot in range(len(roster)):
        check(struct.unpack_from('>HH', plan.actor(slot), 28) == (44+20*slot, 174), 'car position')
        plan.totals(slot, 0, 3 if slot == len(roster)-1 else 0, 0)
    report(game, title, roster, clock)


def smaller(hz, code, car, roster):
    from kiosk_ui import Kiosk, hud_font

    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, code)
        before = gx.campaign(game)
        # Select one person too many. Start must refuse and focus the car.
        taps(game, 'A2DADA' + 'DAA'*(len(roster)-1) + 'S')
        check(editor(game) == ((), b''), 'over capacity entered planner')
        gx.same_campaign(before, gx.campaign(game), 'refused launch')
        taps(game, 'D'*len(roster) + 'ACS')
        crew(game, roster, car)
        plan = Kiosk(game, game.symbols['world'], hud_font(gx.ROM, gx.SYMBOLS))
        for _ in roster[1:]:
            plan.route('CA', 0)
        plan.wait(3)
        expected = leave(game, 'CX')
        saved = gx.password(game)
        taps(game, 'B')
        check(game.screen() == title, 'seat test: return to title')
        gx.enter(game, saved)
        gx.same_campaign(expected, gx.campaign(game), 'charged crew restore')
        taps(game, 'A2S')
        crew(game, roster, car)
        plan.expect(3)
        check(editor(game) == (roster, bytes([2, 0, 3])), 'lost last track')
        commit(game, title, plan, roster)
        print(f'{hz} Hz: {len(roster)} seats, denied overflow, recalled Justin, inquiry OK', flush=True)


def four(hz):
    from kiosk_ui import Kiosk, hud_font

    roster = (9801, 9814, 9840, 9845)
    wait = bytes([2, 0, 3])
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, FOUR)
        taps(game, 'A2DADADAADAAS')  # Justin drives, Frank and Richard help
        plan = Kiosk(game, game.symbols['world'], hud_font(gx.ROM, gx.SYMBOLS))
        check(editor(game) == (roster, b''), 'initial four-seat roster')
        crew(game, roster, 17)
        before = gx.campaign(game)
        for name in ('Matt Stuvysunt', 'Frank Maloya', 'Justin White', 'Richard Doil'):
            plan.text(11, 0, name)
            plan.wait(3)
            if name != 'Richard Doil':
                plan.route('CA', 0)
        gx.same_campaign(before, gx.campaign(game), 'record four waits')
        charged = leave(game, 'CX')
        check(editor(game) == (roster, wait * 4), 'four saved tracks')
        selected = gx.password(game)
        taps(game, 'B')
        check(game.screen() == title, 'four-seat title')
        gx.enter(game, selected)
        gx.same_campaign(charged, gx.campaign(game), 'four-seat charged restore')
        taps(game, 'A2S')  # ambiguous driver in the password; session restores Justin
        crew(game, roster, 17)
        plan.expect(3)
        plan.text(11, 0, 'Richard Doil')
        check(editor(game) == (roster, wait * 4), 'lost four-seat tracks')
        for name in ('Matt Stuvysunt', 'Frank Maloya', 'Justin White'):
            plan.route('CA', 3)
            plan.text(11, 0, name)
            plan.route('B', 0)
        leave(game, 'B')  # leave on Justin's empty track
        partial = gx.password(game)
        check(partial != selected, 'missing second exit charge')
        taps(game, 'A2S')
        plan.expect(0)
        plan.text(11, 0, 'Justin White')
        check(editor(game) == (roster, wait), 'fourth track lost')
        plan.route('S', 0)
        plan.text(1, 3, 'Leere Spur')
        plan.route('A', 0)
        plan.text(11, 0, 'Richard Doil')
        plan.text(20, 2, 'Dauer 3')
        plan.route('Z', 3)
        plan.route('B', 0)
        plan.text(11, 0, 'Justin White')
        check(editor(game) == (roster, wait), 'review changed fourth track')
        commit(game, title, plan, roster)
        taps(game, 'ASS')
        data = gx.arrival(game, 208, 0xe30a528a, day=712898, money=18)
        check(data[861:866] == bytes([1, 1, 1, 0, 0]), 'four-person settlement after two exits')
        gx.contact_order(data, ())  # legacy FOUR has no recorded introductions
        print(f'{hz} Hz: four-seat draft settlement: {gx.password(game)}', flush=True)
        game.report()
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        gx.enter(game, selected)
        gx.same_campaign(charged, gx.campaign(game), 'cold crew restore')
        taps(game, 'A2S')
        check(editor(game) == ((), b''), 'cold checkpoint guessed an ambiguous driver')
        taps(game, 'ADADAADAAS')  # Start put the cursor on the missing driver
        check(editor(game) == (roster, b'') and game.ticks() == 0, 'cold four-seat restore')
        crew(game, roster, 17)
        leave(game, 'CX')
        check(gx.password(game) == partial, 'fourth track entered the campaign password')
        print(f'{hz} Hz: four kiosk tracks, driver on track 3, fourth alone at escape, cold re-selection OK')


@patch.object(gx, 'Console', Monitor)
def run(hz):
    from password_ui import V2_LATE

    smaller(hz, TWO, 15, (9801, 9840))
    smaller(hz, THREE, 26, (9801, 9814, 9840))
    four(hz)
    # Earned V7 from the register route. Preserve skills and inquiry memory
    # while Justin waits in a draft. Only the organization charge persists.
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, gx.OBSERVED)
        before = gx.campaign(game)
        gx.contact_order(before, gx.MALOYA_ORDER)
        gx.learned(before, (55, 30, 40, 60), 121)
        gx.police_memory(before, 26, 0)
        taps(game, 'A6SCACDA')
        wait = editor(game)
        check(wait == ((9801, 9840), bytes([2, 0, 3])), 'V7 Justin wait')
        charged = leave(game, 'CX')
        check(charged[1082:] == before[1082:], 'draft changed skills, evidence or contacts')
        code = gx.password(game)
        taps(game, 'AAS')
        check(editor(game) == wait and game.ticks() == 3, 'V7 draft not resumed')
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, code)
        gx.same_campaign(charged, gx.campaign(game), 'V7 cold restore after leaving draft')
        taps(game, 'A6S')
        check(editor(game) == ((9801, 9840), b'') and not game.ticks(), 'V7 restored a draft')
        print(f'{hz} Hz: V7 wait, resume and cold loss OK: {code}', flush=True)
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, EMMA)
        before = gx.campaign(game)
        taps(game, 'A6S')  # choose the Fiat and Justin
        check(editor(game) == ((9801, 9840), b''), 'initial roster')
        taps(game, 'R3CACDA')
        gx.same_campaign(before, gx.campaign(game), 'two tracks before exit')
        charged = leave(game, 'CX')
        both = editor(game)
        check(both[1] == bytes([1, 0, 3, 2, 2, 0, 3]), 'Matt and Justin streams')
        resumed = gx.password(game)
        check(resumed != EMMA, 'missing exit charge')
        taps(game, 'B')
        check(game.screen() == title, 'return to title')
        gx.enter(game, V2_LATE)
        tower = CampaignClock(game)
        tower.draw(120)
        taps(game, 'A')
        check('ersetzen?' in game.hud_text(2, 1, 38), 'missing replacement confirmation')
        taps(game, 'B')
        tower.verify(game, 'cancelled Tower replacement')
        check(editor(game) == both, 'cancelled replacement wrote tracks')
        taps(game, 'B')
        gx.enter(game, resumed)
        gx.same_campaign(charged, gx.campaign(game), 'restore charged Tante Emma')
        taps(game, 'AAS')  # previous car and driver, no re-selection
        check(editor(game) == both and game.ticks() == 3 and
              'Justin' in game.hud_text(0, 11, 17), 'wrong resumed selection')
        taps(game, 'CDZURA')  # append seven ticks to Justin
        edited = editor(game)
        check(edited[1] == both[1] + bytes([2, 0, 7]), 'fine wait changed previous draft')
        taps(game, 'SY')
        check(game.ticks() == 3 and 'Dauer 7' in game.hud_text(2, 1, 38), 'second wait missing')
        taps(game, 'AZ')
        check(game.ticks() == 3 and 'Spurende' in game.hud_text(3, 1, 38), 'Matt timeline')
        taps(game, 'B')
        check(game.ticks() == 10 and editor(game) == edited and
              'Justin' in game.hud_text(0, 11, 17), 'review changed editor')
        leave(game, 'CX')
        taps(game, 'AAS')
        check(editor(game) == edited and game.ticks() == 10, 'resumed wait')
        taps(game, 'B')
        check(editor(game) == both, 'undo adjusted wait')
        taps(game, 'CY')
        check('verwerfen?' in game.hud_text(2, 1, 38), 'missing discard confirmation')
        leave(game, 'BX')
        check(editor(game) == both, 'cancelled discard wrote tracks')
        taps(game, 'AAS')
        leave(game, 'CYA')
        taps(game, 'A6S')
        check(editor(game)[1] == b'' and game.ticks() == 0, 'confirmed discard failed')
        # Alternate steps so every input needs a new four-byte GO record.
        for _ in range(1008):
            game.tap('right', 'left', wait=6)
        expected = bytes([1, 0, 1, 2, 1, 0, 1, 1]) * 1008
        check(editor(game)[1] == expected, f'full track: {len(editor(game)[1])} bytes')
        taps(game, 'R')
        check('Plan voll' in game.hud_text(2, 1, 38), 'overflow not refused')
        full = leave(game, 'CX')
        full_code = gx.password(game)
        taps(game, 'AAS')
        for _ in range(160):
            if game.ticks() == 2016:
                break
            game.frames(8)
        check(game.ticks() == 2016 and editor(game)[1] == expected, 'full resume')
        game.frames(20)
        taps(game, 'SZ')
        for _ in range(160):
            if game.ticks() == 2016:
                break
            game.frames(8)
        game.frames(20)
        check(game.ticks() == 2016 and editor(game)[1] == expected and
              'Spurende' in game.hud_text(3, 1, 38), 'full timeline')
        taps(game, 'CB')
        for _ in range(160):
            if game.ticks() == 2016:
                break
            game.frames(8)
        check(game.ticks() == 2016 and editor(game)[1] == expected, 'resume editing after review')
        game.frames(20)
        leave(game, 'CX')
        taps(game, 'B')
        check(game.screen() == title, 'full draft did not leave for title')
        gx.enter(game, V2_LATE)
        tower = CampaignClock(game)
        taps(game, 'AA')
        tower.draw(120)  # Southampton rolls once on Plan, without charging time
        tower.verify(game, 'Tower confirmed replacement')
        check(len(editor(game)[0]) == 4 and not editor(game)[1], 'confirmed replacement')
        taps(game, 'CDACX')
        check(editor(game)[1] == bytes([2, 0, 3]), 'Tower wait')
        tower.verify(game, 'Tower Plan and exit')
        initial = gx.password(game)
        taps(game, 'ASZA')
        tower.draw(120)
        check(game.ticks() == 3 and 'Leere Spur' in game.hud_text(3, 1, 38), 'Tower partner')
        taps(game, 'BCX')
        tower.verify(game, 'Tower draft after review')
        saved = gx.password(game)
        check(game.ticks() == 3 and saved != initial, 'missing second Tower draw')
        game.report()
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        # Same five organization exits with no planner visits or draft data.
        gx.enter(game, EMMA)
        leave(game, 'AB')
        check(gx.password(game) == resumed, 'two tracks entered password')
        for _ in range(4):
            leave(game, 'AB')
        check(gx.password(game) == full_code, 'full editor entered password')
        taps(game, 'B')
        gx.enter(game, full_code)
        gx.same_campaign(full, gx.campaign(game), 'charged full draft checkpoint')
        taps(game, 'A6S')
        check(editor(game) == ((9801, 9840), b'') and not game.ticks(), 'cold Emma draft')
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        check(editor(game) == ((), b''), 'draft present on cold boot')
        gx.enter(game, saved)
        tower.verify(game, 'cold Tower restore')
        taps(game, 'A')
        check(len(editor(game)[0]) == 4 and not editor(game)[1] and game.ticks() == 0,
              'password restored a draft')
        print(f'{hz} Hz: resume, cancel, discard, 8064-byte track, replacement and cold restore OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), required=True)
    args = parser.parse_args()
    run(args.hz)
