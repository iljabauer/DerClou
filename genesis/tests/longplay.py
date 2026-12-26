#!/usr/bin/env python3
"""Play Victoria Station through the Tower, Starford and ending in Genesis Plus GX.

Run python3 -B genesis/tests/longplay.py after building the ROM. Uses the same
local six-button libretro setup as cartridge.py. Only pad input drives play;
checkpoints read the live campaign, generated passwords and final missions' crew.
"""

import argparse
from contextlib import contextmanager
import ctypes as C
import os
from pathlib import Path
import re
import struct
from tempfile import TemporaryDirectory
from typing import NamedTuple

import cartridge as gx


class Job(NamedTuple):
    building: int
    taxi: str        # from a fresh taxi list, or from Cars & Vans for job nine
    target: str      # from the first unlocked building
    justin: str      # walk to the car
    matt: str        # enter, take, return
    pages: int       # A presses, starting with the police report
    day: int
    minute: int
    share: int
    money: int
    loot: int
    retained: int    # cumulative value of this loot ID
    rng: int         # after the police report and follow-up scenes

    def building_state(self, data):
        index = self.building - (509081 if self.building >= 509101 else 509000)
        return tuple(data[728 + 4 * index:732 + 4 * index])


# Observe each target to full knowledge. The agent's advance after job
# eight pays for the mandatory Jaguar without a single further dealer visit.
JOBS = (
    # Pink Villa
    Job(509004, 'U6', 'R2', 'R18', 'R53UAR7U41A2LD30L12D9L10D',
        7, 712937, 1381, 69, 129, 9608, 20, 0xcb40ed01),
    # Seniorenheim
    Job(509005, 'U6', 'R2', 'R18', 'R105UAR5U9L15U34L6D2A2R21D31L15D9L58',
        7, 712959, 247, 71, 129, 9602, 439, 0x433fc7f3),
    # 221 B Baker Street
    Job(509101, 'U6', 'L5', 'D70', 'R4D25RD3RU2RU22RA2LD71',
        5, 712979, 565, 72, 129, 9611, 10, 0xaf7226ab),
    # Madame Tussaud
    Job(509102, 'D4', 'L5', 'L20', 'U3LU16A2D6LDLD12',
        1, 712999, 558, 72, 129, 9602, 440, 0xea2c7e14),
    # Downing Street 10
    Job(509104, 'RD3', 'L3', 'D15', 'R4U8RUR4U8R34U18AD17L18DL8D25',
        1, 713019, 535, 73, 129, 9600, 50, 0x2aca668d),
    # Victoria & Albert Museum
    Job(509016, 'RU', 'L6', 'R18', 'R53U3RUR6U27A2D3L2DL12D9L9D18',
        5, 713039, 509, 74, 15129, 9607, 1000, 0xdfb1765c),
    # Old Curiosity Shop. The A presses include the flight and Southampton.
    Job(509003, 'U2', 'R', 'R18', 'R86U2AR7U10L8U48A2R8D47L56D11',
        38, 713537, 973, 25, 4779, 9606, 150, 0x2a4a147f),
)
V1_SOUTHAMPTON = JOBS[-1]._replace(day=713521, minute=771, money=4779)


def skills(data):
    # V5 stores existing abilities only: Matt's locks, safes, electronics,
    # lookout and Justin's driving. Crowbar practice affects locks.
    return (*data[1082:1086], data[1162])


def learned(game, number):
    # Continue cartridge.py's register and Tante Emma checks through London.
    matt, justin = (
        ((85, 50, 60, 80), 146),
        ((100, 60, 70, 90), 160),
        ((110, 70, 80, 100), 176),
        ((121, 80, 90, 110), 193),
        ((133, 90, 100, 121), 212),
        ((146, 100, 110, 133), 233),
        ((161, 110, 121, 146), 255),
    )[number - 3]
    gx.learned(gx.campaign(game), matt, justin)


def taps(game, route, wait=55):
    keys = dict(U='up', D='down', L='left', R='right', A='a', B='b', C='c',
                X='x', Y='y', Z='z', S='start')
    if not re.fullmatch(r'([UDLRABCXYZS](?:[1-9][0-9]*)?)+', route):
        raise ValueError(f'bad route: {route}')
    for key, count in re.findall(r'([UDLRABCXYZS])([0-9]*)', route):
        # A crowbar action can take several preview slices on the 68000.
        game.tap(*([keys[key]] * int(count or 1)), wait=55 if key in 'AC' else wait)


def streets(game, code, title, *, trip='both'):
    """Run both trips in GX or one per BlastEm process to fit its frame budget."""
    from information_ui import home_from_emma

    def clock(minute, rng):
        data = gx.campaign(game)
        now = struct.unpack_from('>IH', data, 720)
        gx.check(now == (712897, minute), f'London: expected minute {minute}, got {now}')
        gx.check(struct.unpack_from('>I', data, 886)[0] == rng, f'London: wrong RNG at {minute}')

    def press(route):
        taps(game, route, wait=20)  # keep BlastEm below 4,000 frames

    # Taxi to Watling Street. Inside Mary's shop C cannot wait and
    # B closes Handel without leaving the shop.
    if trip != 'emma':
        gx.enter(game, code)
        press('DAADA4RD2AD2A')  # first taxi includes Dan's free ticket
        clock(957, 0x844f01b8)
        press('CDAB')
        clock(966, 0x40c483eb)
        press('UABB')
        clock(973, 0xa8d9c11b)  # B stays on Watling Street
        press('DARUAAABB')  # taxi → Holland → hotel → title
        clock(1012, 0x8e22a6f1)
        gx.check(game.screen() == title, 'tool shop route did not return to title')
        if trip == 'shop':
            print(f'{game.hz} Hz: Watling Street taxi and tool shop OK', flush=True)
            return

    gx.enter(game, code)
    press('DAADA4D4A')
    clock(949, 0x253d73f8)
    press('UABADAA')  # stop at Bobby's first report, enter, leave
    clock(963, 0x8821ea57)
    press('C2')  # past the 18:00 closing time
    closed = game.screen()[-320*80*game.pixel_size:]
    press('A')
    clock(1083, 0x75316ffa)
    gx.check(game.screen().endswith(closed), 'Tante Emma let Matt in after closing')
    press('B')
    gx.check(game.screen().endswith(closed), 'B left the closed shop facade')
    home_from_emma(game, 'DA')
    clock(1119, 0xcdc98642)
    before = gx.campaign(game)
    gx.check(struct.unpack_from('>H', before, 55 * 2)[0] == 1, 'missing free ticket')
    observed = gx.password(game)
    press('B')
    gx.check(game.screen() == title, 'street observation did not return to title')
    gx.check(before[732:736] == bytes([10, 2, 1, 0]), 'missing street observation')
    if trip == 'emma':  # BlastEm checks the entire campaign in a fresh process.
        return observed
    gx.enter(game, observed)
    clock(1119, 0xcdc98642)
    gx.check(gx.campaign(game) == before, 'street checkpoint changed on restore')
    press('B')
    gx.check(game.screen() == title, 'street observation did not return to title')
    print(f'{game.hz} Hz: London exits, taxi, observation, closing time and password OK', flush=True)
    return observed


def checkpoint(game, number, job, *, strike=10):
    # Historical V1 passwords reconstruct completed buildings at strike 10.
    data = gx.campaign(game)
    phase = 3 if number == 9 else 0  # CAMPAIGN_TOWER_JOB / CAMPAIGN_LONDON
    state = (struct.unpack_from('>IH', data, 720), tuple(data[861:866]),
             struct.unpack_from('>I', data, 512)[0],
             struct.unpack_from('>I', data, 524 + 4 * (job.loot - 9600))[0],
             job.building_state(data))
    expected = ((job.day, job.minute), (job.share, number, number, phase, 0),
                job.money, job.retained, (255, strike, 0, 1))
    gx.check(state == expected,
             f'job {number} ({job.building}): expected {expected}, got {state}')


def buy_jaguar(game):
    # Job nine resets the clock to 09:00. Check both charges before the flight.
    from information_ui import CampaignClock
    taps(game, 'U5AU')  # Cars & Vans; parking is open 08:00–19:00
    before = gx.campaign(game)
    day, minute = struct.unpack_from('>IH', before, 720)
    hours = 0
    if not 480 <= minute <= 1140:
        closed = game.screen()[-320*65*game.pixel_size:]
        taps(game, 'A')
        gx.same_campaign(before, gx.campaign(game), 'closed parking lot')
        gx.check(game.screen().endswith(closed), 'entered parking lot after closing')
        hours = ((480 - minute) % 1440 + 59) // 60
        taps(game, f'C{hours}')
    taps(game, 'A')  # parking
    state = CampaignClock(game)
    days, arrival = divmod(minute + 60 * hours + 5, 1440)
    gx.check((state.day, state.minute) == (day + days, arrival),
             'wrong opening time or trip to the parking lot')
    data = state.data
    taps(game, 'UAARD3A')  # Handel → buy → Jaguar XK 1950
    state.verify(game, 'Jaguar before confirmation')
    taps(game, 'DA')
    state.advance(7)
    stock, owned = struct.unpack_from('>I4xI', data, 266)
    jaguar = 1 << (10 - 1)
    struct.pack_into('>I', data, 266, stock & ~jaguar)
    struct.pack_into('>I', data, 274, owned | jaguar)
    money, = struct.unpack_from('>I', data, 512)
    struct.pack_into('>I', data, 512, money - 10350)
    state.verify(game, 'Jaguar purchase')
    taps(game, 'ADA')  # receipt → goodbye
    state.advance(9)
    state.verify(game, 'return from Marc')
    taps(game, 'DA')  # parking → Cars & Vans
    visits, = struct.unpack_from('>H', data, 48 * 2)  # Autoh_parking
    after = gx.campaign(game)
    gx.check(struct.unpack_from('>H', after, 48 * 2)[0] == visits + 1 and
             struct.unpack_from('>H', after, 724)[0] == state.minute + 13, 'return to Cars & Vans')
    taps(game, 'DA')  # taxi


def commit(game, *, forced=False):
    """Review is free. Only confirmed London jobs advance the organization clock."""
    from information_ui import CampaignClock
    state = CampaignClock(game)
    game.tap('start', 'start', wait=30)
    state.verify(game, 'review and commit prompt')
    game.tap('a', wait=8)
    if not forced:
        state.advance(27153)
    state.verify(game, 'confirmed job')


def fast_batches(game, limit):
    # Any fresh alarm (including a silent one), injury, lookout or forced rest
    # can leave held C at 1x. Allow several VBlanks for a sampled release.
    for batch in range(limit):
        if batch and batch % 16 == 0:
            game.frames(8)
        game.frames(16, 'c')
        yield


def start_job(game, number, job):
    from phone_ui import rehire
    from observation_ui import observe_target
    rehire(game)
    taps(game, 'DAADA')  # room → Holland Street → taxi
    if number == 9:
        buy_jaguar(game)
    taps(game, job.taxi + 'A')
    strike = observe_target(game, job.building)
    taps(game, 'UA')  # Beobachten → taxi
    taps(game, 'R4UAA')  # last page → Holland Street → lobby
    if number == 7 and not gx.campaign(game)[867]:
        taps(game, 'A3')  # angry Briggs and the present if we missed the tombola
        gx.check(gx.campaign(game)[867], 'missing hotel present')
    taps(game, 'ABU')  # room → hotel
    before = gx.campaign(game)
    gx.check(job.building_state(before) == (255, strike, 1, 0),
             f'job {number}: missing observation at {job.building}')
    taps(game, 'A' + job.target + 'SA4S')
    if before[1082]:  # alternate.py also starts job nine from a V1 password
        people = gx.ram_bytes(game, 'mission', 264)[204:]
        gx.check(people[8::30] == bytes([210, 200]) and people[18::30] == bytes([80, 100]),
                 f'job {number}: health or panic carried into the next job')
        gx.check((people[23], *people[25:28], people[52]) == skills(before),
                 f'job {number}: crew did not use restored skills')
    taps(game, 'CA' + job.justin + 'CA' + job.matt, wait=12)
    commit(game)
    # Busy floors can take several VBlanks to draw at x32. Wait until
    # settlement updates the burglary count before pressing through the report.
    for _ in fast_batches(game, 200):
        if gx.campaign(game)[862] == number:
            break
    else:
        raise RuntimeError(f'job {number} ({job.building}): replay did not settle')
    game.frames(60)
    return strike


def finish_job(game, number, job, strike):
    learned(game, number)
    taps(game, f'A{job.pages}')
    if number == 3:
        taps(game, 'AAAB')  # Victoria Station → Holland Street → lobby → room
    elif number == 4:
        taps(game, 'ADAU2AAAB')  # police station → Watling Street → taxi home
    elif number == 5:
        game.frames(100)  # advance residents overnight during Beautiful Morning
    checkpoint(game, number, job, strike=strike)
    # Historical passwords also use checkpoint(), but predate the live RNG.
    gx.arrival(game, job.minute, job.rng, day=job.day, money=job.money)


def continuing_jobs(game, codes, title, expected=None):
    gx.enter(game, codes[-1])
    if expected is not None:
        gx.same_campaign(expected, gx.campaign(game), 'Tante Emma cold restore')
    for number, job in enumerate(JOBS, 3):
        strike = start_job(game, number, job)
        finish_job(game, number, job, strike)
        before = gx.campaign(game)
        codes.append(gx.password(game))
        game.tap('b', wait=55)
        gx.check(game.screen() == title, 'return to title after job')
        gx.enter(game, codes[-1])
        gx.check(gx.campaign(game) == before, f'job {number}: campaign changed on restore')
        checkpoint(game, number, job, strike=strike)
        print(f'{game.hz} Hz: job {number} ({job.building}), £{job.money}, '
              f'loot {job.loot} £{job.retained}, restored {len(codes[-1])} characters', flush=True)
    game.tap('b', wait=55)
    gx.check(game.screen() == title, 'return to title after Southampton')


def world_offset(symbols):
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2].partition('.lto_priv.')[0] == 'world':
            address = int(fields[0], 16)
            if address & 0xff0000 == 0xff0000:
                return address & 0xffff
    raise RuntimeError(f'missing career world in {symbols}')


class Finale:
    # Job starts with Crew. On 68000: a pointer, eight 42-byte actors, then
    # ticks, alarmSecond, flags, calls, changes, patrols, alarmMinutes, result.
    def __init__(self, game, world, starford):
        self.game = game
        self.world = world
        self.clock = world + 4 + 8 * 42
        self.starford = starford
        self.duration = 1  # planner menu remembers the previous wait
        game.tap('a', wait=100)
        self.expect(0)

    def ticks(self):
        high, low = struct.unpack_from('=2H', self.game.ram, self.clock)
        return high * 65536 + low

    def expect(self, tick):
        # A long wait may take many VBlanks per 16-tick preview slice.
        for _ in range(250):
            if self.ticks() >= tick:
                break
            self.game.frames(8)
        gx.check(self.ticks() == tick, f'expected tick {tick}, got {self.ticks()}')
        self.game.frames(12)

    def wait(self, ticks):
        # In Starford the partners have mandatory tracks: C starts at Wait,
        # not Switch. Use the same seven durations as planner.c.
        durations = (1, 3, 15, 30, 90, 180, 540)
        for index in reversed(range(len(durations))):
            n, ticks = divmod(ticks, durations[index])
            for _ in range(n):
                end = self.ticks() + durations[index]
                delta = (index - self.duration) % len(durations)
                move = 'R' * delta if delta <= 3 else 'L' * (7 - delta)
                taps(self.game, ('C' if self.starford else 'CD') + move + 'A', wait=12)
                self.duration = index
                self.expect(end)

    def route(self, keys, tick):
        taps(self.game, keys, wait=12)
        self.expect(tick)

    def replay(self, tick, calls, expected_flags, positions):
        commit(self.game, forced=True)
        for _ in fast_batches(self.game, 1500):
            if self.ticks() >= tick:
                break
        self.game.frames(80)
        self.expect(tick)
        flags, actual, _, _, status = struct.unpack_from('=5H', self.game.ram, self.clock + 8)
        gx.check(status & 255 == 1 and actual == calls and flags == expected_flags,
                 f'at {tick}: status={status:#x} flags={flags:#x} calls={actual}')
        for i, expected in enumerate(positions):
            xy = struct.unpack_from('=2H', self.game.ram, self.world + 4 + i * 42 + 28)
            gx.check(xy == expected, f'at {tick}: actor {i}, expected {expected}, got {xy}')


def tower(game, world):
    # tower.c: let the guard pass, go upstairs, open X3 and disable it.
    plan = Finale(game, world, False)
    for ticks in (180, 180, 90, 30, 15):
        plan.wait(ticks)
    plan.route('L11U4R116U32R15U8R16U35A', 756)
    plan.route('L26U9LD3LUL33U3A', 848)
    plan.route('A', 1022)
    plan.route('CD4AR22D2RD2RU3R32', 1100)  # close X3, return to stairs
    plan.wait(540)
    plan.wait(180)
    plan.route('A', 1844)
    plan.route('L23D32L2D10LD10L107U2L9D34R41D4', 2119)
    plan.replay(2120, 0, 0, [(104, 232)])


def starford(game, world, exhaustion):
    # starford_world.c: follow Briggs through the window, change both power
    # panels and disable the alarm. Matt must stay here, not return to the car.
    plan = Finale(game, world, True)
    plan.wait(775)
    plan.route('DRD13R2D83R177UR9A', 1080)
    plan.route('R36U9RD3RU6R9U28A', 1197)
    plan.route('A', 1275)
    plan.route('D31L46U21L23U15L58U14L24UDA', 1533)
    plan.route('A', 1611)
    plan.route('R10UDA', 1638)
    plan.route('A', 1788)
    plan.wait(265)
    plan.route('CDA', 2068)  # Ken at tick 2054
    plan.wait(630)
    plan.route('CDRA', 2713)  # Briggs at tick 2699
    plan.wait(3076)
    plan.route('CDRA', 5804)  # Briggs at tick 5790
    # Matt stays behind. The planner sets CREW_EMERGENCY before settlement.
    plan.replay(6090, 17, 0x62, [(203, 81), (299, 232), (289, 235), (275, 234)])
    # CrewActor ends with the guardState:exhaustion word. Ken, Briggs and
    # Marc tire on their fixed tracks; the draws depend on the London route.
    actual = tuple(struct.unpack_from('=H', game.ram, world + 4 + 42*i + 40)[0] & 255
                   for i in range(4))
    gx.check(actual == exhaustion, f'Starford: expected exhaustion {exhaustion}, got {actual}')
    learned(game, 9)  # forced missions do not run the London investigation
    print(f'{game.hz} Hz: Starford exhaustion {actual}, retained skills {skills(gx.campaign(game))}')


def inspect_final_job(game, starford):
    before = gx.campaign(game)
    taps(game, 'U2AAR2')  # Information → Allgemeines → skills
    details = game.screen()
    taps(game, 'B2D2')
    gx.check(details != game.screen() and gx.campaign(game) == before, 'final job information')
    taps(game, 'D2')
    roster = game.screen()
    taps(game, 'A')
    gx.check(game.screen() != roster, 'crew details did not open')
    if not starford:
        from observation_ui import watch_tower
        taps(game, 'BU2')  # crew → first Tower row
        gx.same_campaign(before, gx.campaign(game), 'Tower crew details')
        return watch_tower(game)
    taps(game, 'BUA')  # Starford's map is already known
    floor = game.screen()
    taps(game, 'C')
    gx.check(game.screen() != floor, 'Starford map did not change floors')
    taps(game, 'BU')
    gx.same_campaign(before, gx.campaign(game), 'Starford map changed the mandatory job')


def final_jobs(game, codes, title, world):
    # Check the full watch independently. The assignment also allows direct
    # planning with zero knowledge, keeping the original quiet escape route.
    gx.enter(game, codes[-1])
    end = inspect_final_job(game, False)
    gx.check(end == (713539, 1135, 255, 232, 1, 0), f'unexpected Tower watch: {end}')
    before = gx.campaign(game)
    observed = gx.password(game)
    game.tap('b', wait=55)
    gx.enter(game, observed)
    gx.same_campaign(before, gx.campaign(game), 'Tower observation restore')
    game.tap('b', wait=55)
    gx.enter(game, codes[-1])
    gx.check(gx.campaign(game)[800:804] == bytes([0, 0, 1, 0]), 'expected unknown Tower')
    tower(game, world)
    taps(game, 'A15')  # no-Crown briefing
    before = gx.arrival(game, 1400, 0x054809cf, day=713537, money=4779)
    codes.append(gx.password(game))
    game.tap('b', wait=55)
    gx.enter(game, codes[-1])
    data = gx.campaign(game)
    gx.same_campaign(before, data, 'Starford restore')
    gx.check(data[864:866] == bytes([4, 0]) and not data[870] and
             data[803:808] == bytes([1, 255, 0, 1, 0]),
             'expected Tower complete without jewels and Starford available')
    print(f'{game.hz} Hz: Tower quiet escape at tick 2120, Starford briefing OK', flush=True)
    inspect_final_job(game, True)
    starford(game, world, (0, 45, 17, 26))
    data = gx.arrival(game, 1417, 0xb4640ca3, day=713537, money=4779)
    gx.check(data[807] and data[865] == 6 and not data[868], 'expected solo Starford ending')
    epilogue = game.screen()
    game.tap('start', wait=55)
    credits = game.screen()
    game.tap('b', wait=55)
    gx.check(epilogue != credits and credits != title and game.screen() == title,
             'expected epilogue, credits and return to title')
    print(f'{game.hz} Hz: Starford 17 calls, tick 6090, credits and title OK', flush=True)


@contextmanager
def console(core, rom, symbols, hz):
    with TemporaryDirectory() as directory:
        game = gx.Console(core, hz, gx.read_symbols(symbols), directory)
        lib = game.core
        lib.retro_init()
        info = gx.GameInfo(os.fsencode(rom), None, 0, None)
        loaded = False
        try:
            loaded = lib.retro_load_game(C.byref(info))
            gx.check(loaded, f'could not load {rom}')
            lib.retro_set_controller_port_device(0, gx.PAD_6_BUTTON)
            gx.check(lib.retro_get_region() == (hz == 50), f'core did not select {hz} Hz')
            game.ram = game.memory(gx.SYSTEM_RAM)
            game.frames(120)
            game.tap('start', wait=45)
            yield game, game.screen()
        finally:
            if loaded:
                lib.retro_unload_game()
            lib.retro_deinit()


def first_two_jobs(core, rom, symbols, hz):
    """Keep only the passwords and comparison data across cold boots."""
    with console(core, rom, symbols, hz) as (game, title):
        codes = [gx.adventure(game, gx.read_route(), title)]
        before = gx.campaign(game)
    with console(core, rom, symbols, hz) as (game, title):
        codes.append(gx.second_job(game, codes[-1], title, expected=before))
        return codes, gx.campaign(game)


def run(core, rom, symbols, hz):
    codes, before = first_two_jobs(core, rom, symbols, hz)
    with console(core, rom, symbols, hz) as (game, title):
        continuing_jobs(game, codes, title, expected=before)
        final_jobs(game, codes, title, world_offset(symbols))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
