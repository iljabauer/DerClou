"""Pad-only London and Tower observation routes, shared by the emulator checks."""

import re
import struct

import cartridge as gx
from cartridge import check
from information_ui import CampaignClock, home_from_emma
from longplay import taps
from password_ui import Panel


def state(game, offset=732):
    data = gx.campaign(game)
    return (*struct.unpack_from('>IH', data, 720), *data[offset:offset+4])


def watch(clock, offset, first, *, minutes=1440, knowledge=255, strikes=0):
    # Search draws for residents before strike, including one last strike
    # without advancing at the match. On watch the order reverses.
    for _ in range((first - clock.minute) % 1440):
        clock.advance(1)
        strikes += clock.draw(6) == 1
    strikes += clock.draw(6) == 1
    for _ in range(minutes):
        strikes += clock.draw(6) == 1
        clock.advance(1)
    clock.data[offset:offset+3] = bytes([knowledge, min(255, strikes), 1])


def schedule(building, minute):
    """Predict the first match, report count and gain from the converted Profi data."""
    table = (gx.BUILD / 'project/inc/observation_tables.h').read_text('ascii')
    times = list(map(int, re.findall(r'    \{(\d+), "', table)))
    row = re.search(rf'{building}UL, \{{events \+ (\d+), (\d+), (\d+)', table)
    check(row, f'{building}: missing observation schedule')
    start, count, guarding = map(int, row.groups())
    events = times[start:start+count]
    period = (270 - guarding) // 4 + 1
    patrols = len(range(0, 1440, period))
    gain = 255 // (patrols + count) + 3
    # Search takes the last matching line. During the watch a duplicate
    # or malformed time can prevent all later lines from appearing.
    first = min((m for m in events if m < 1440), key=lambda m: (m - minute) % 1440)
    cursor = max(i for i, m in enumerate(events) if m == first)
    delay = (first - minute) % 1440
    reports = sum((minute + i) % 1440 % period == 0 for i in range(1, delay + 1))
    reports += (first % period == 0) + patrols
    for i in range(1440):
        if events[cursor] == (first + i) % 1440:
            reports += 1
            cursor = (cursor + 1) % count
    return first, reports, gain, period


def observe_target(game, building):
    """From the first street exit, earn full knowledge and stay on Beobachten."""
    offset = 728 + 4 * (building - (509081 if building >= 509101 else 509000))
    clock = CampaignClock(game)
    check(not any(clock.data[offset:offset+4]), f'{building}: expected a fresh target')
    for visit in range(2):
        first, reports, gain, period = schedule(building, clock.minute)
        # Solo Tussaud: 36 reports × 7. B on the next 10:45 report suffices.
        stop = visit and clock.data[offset] + gain >= 255
        taps(game, 'A' if visit else 'UA', wait=25)
        if stop:
            taps(game, 'B')
        else:
            game.tap('c', wait=150)
        knowledge = min(255, clock.data[offset] + gain * (1 if stop else reports))
        # A patrol on the matching minute can stop the search itself.
        minutes = int(first % period != 0) if stop else 1440
        watch(clock, offset, first, minutes=minutes, knowledge=knowledge,
              strikes=clock.data[offset+1])
        clock.verify(game, f'{building}: observation from {first}')
        taps(game, 'A' if stop else 'AA')
        clock.verify(game, f'{building}: observation summary')
        if knowledge == 255:
            break
    check(clock.data[offset] == 255, f'{building}: incomplete observation')
    return clock.data[offset+1]


def restore(game, title, offset=732, *, cold_restore=False):
    before = state(game, offset)
    saved = gx.campaign(game)
    code = gx.password(game)
    taps(game, 'B')
    check(game.screen() == title, 'observation did not return to title')
    if cold_restore:  # BlastEm reenters in a fresh process (4,000-frame limit).
        return code
    gx.enter(game, code)
    gx.same_campaign(saved, gx.campaign(game), 'observation restore')
    check(state(game, offset) == before, f'observation changed on restore: {code}')
    taps(game, 'B')
    check(game.screen() == title, 'restored campaign did not return to title')
    return code


def london(game, saved, title, *, cold_restore=False):
    panel = Panel(title)
    gx.enter(game, saved)
    taps(game, 'DAADA4D4A', wait=25)  # hotel, first taxi, Tante Emma
    expected = CampaignClock(game)
    taps(game, 'UA', wait=25)  # Beobachten
    panel.capture(game, 'Tante Emma')
    panel.text(40, 169, '15:50', panel.gold, 6)
    panel.text(82, 169, 'Bobby macht Routinegang', panel.gold, 6)
    report = gx.campaign(game)
    game.frames(game.hz)
    gx.same_campaign(report, gx.campaign(game), 'reading the observation log')
    taps(game, 'BA')  # end watch; acknowledge the summary
    early = state(game)
    check(early == (712897, 951, 10, 2, 1, 0), f'early stop: {early}')
    check(struct.unpack_from('>I', gx.campaign(game), 886)[0] == 0xe65fb4c4,
          'wrong draw count after stopping observation')
    watch(expected, 732, 950, minutes=1, knowledge=10)
    expected.verify(game, 'stopped observation')
    home_from_emma(game, 'UA')
    code = restore(game, title, cold_restore=cold_restore)
    print(f'{game.hz} Hz: Bobby at 15:50, stopped at 15:51: {early}, {code}', flush=True)
    return code


def full_day(game, saved, title, *, cold_restore=False):
    gx.enter(game, saved)
    # Wait until 14:01 tomorrow so the 48-minute trip still leaves time
    # for the 15:14 search patrol before Bobby's 15:50 routine.
    taps(game, 'DA')
    game.tap(*(['c'] * 23), wait=18)
    taps(game, 'ADA4D4A', wait=25)
    expected = CampaignClock(game)
    check((expected.day, expected.minute, expected.rng) == (712898, 889, 0x7c8a7f3d),
          'wrong arrival for full-day observation')
    taps(game, 'UA', wait=25)
    panel = Panel(title)
    panel.capture(game, 'patrol before the first event')
    panel.text(40, 169, '15:14', panel.gold, 6)
    panel.text(82, 169, 'Eine Patrouille fährt vorbei...', panel.gold, 6)
    taps(game, 'A')
    panel.capture(game, 'event log')
    panel.text(82, 163, 'Bobby macht Routinegang', panel.gold, 6)
    panel.text(82, 177, 'Eine Patrouille fährt vorbei...', panel.paper, 6)
    taps(game, 'AS')
    panel.capture(game, 'last three reports after four events')
    for row, time in enumerate(('17:17', '16:16', '15:50')):
        color = panel.paper if row else panel.gold
        panel.text(40, 160 + row*12, time, color, 6)
        panel.text(82, 160 + row*12, 'Bobby macht Routinegang' if row == 2 else
                   'Eine Patrouille fährt vorbei...', color, 6)
    game.tap('c', wait=150)
    end = state(game)
    check(end == (712899, 950, 255, 254, 1, 0), f'full day: {end}')
    # Three draws per minute to Bobby and on watch, plus one at the match.
    check(struct.unpack_from('>I', gx.campaign(game), 886)[0] == 0x934e7b84,
          'wrong draw count after full-day observation')
    watch(expected, 732, 950)
    expected.verify(game, 'full-day observation')
    gx.portrait(game, game.screen())
    taps(game, 'AA')  # Matt's full-day message, report, back to the facade
    expected.verify(game, 'reading the full-day report')
    home_from_emma(game, 'UA')
    code = restore(game, title, cold_restore=cold_restore)
    print(f'{game.hz} Hz: 24 hours after the first event: {end}, {code}', flush=True)
    return code


def interior(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'DAADA4D4AADA', wait=25)
    unknown = game.screen()
    game.tap('x', 'y', 'z', wait=30)
    check(game.screen() == unknown, 'unknown interior exposed details or overlays')
    check(state(game) == (712897, 954, 0, 0, 0, 0), 'entering Tante Emma granted knowledge')
    expected = CampaignClock(game)
    taps(game, 'B')
    expected.advance(19)
    expected.verify(game, 'LOOK without knowledge')
    taps(game, 'UA')
    check(state(game)[1] == 980, 'wrong LOOK or exit charge')
    taps(game, 'UA' 'A12BA')  # 13 reports, stopping at 03:04 tomorrow
    check(state(game) == (712898, 184, 130, 95, 1, 0), 'overnight observation')
    taps(game, 'C5DADA')  # wait for the shop to reopen, then LOOK
    door = game.screen()
    check(door != unknown, 'partial knowledge did not reveal the door')
    before = gx.campaign(game)
    taps(game, 'A')
    check(door == game.screen(), 'more than one accessible object with 130 knowledge')
    gx.same_campaign(before, gx.campaign(game), 'cycling interior targets')
    expected = CampaignClock(game)
    taps(game, 'B')
    expected.advance(19)
    expected.verify(game, 'LOOK with partial knowledge')
    taps(game, 'UA')
    end = state(game)
    check(end == (712898, 515, 130, 95, 1, 0), f'LOOK changed investigation: {end}')
    home_from_emma(game, 'DA')
    taps(game, 'B')
    check(game.screen() == title, 'interior did not return to title')
    print(f'{game.hz} Hz: interior LOOK at 0 and 130 knowledge, 19 minutes each', flush=True)


def watch_tower(game):
    expected = CampaignClock(game)
    check(expected.data[802:804] == bytes([1, 0]), 'Tower must be assigned and unfinished')
    taps(game, 'DA')  # Tower beobachten
    game.tap('c', wait=150)

    def leave(index, minutes):
        # PlayStory: EventDidHappen, AddVTime and all 52 GetStoryScene rolls.
        n, = struct.unpack_from('>H', expected.data, index * 2)
        struct.pack_into('>H', expected.data, index * 2, min(n + 1, 65535))
        expected.advance(minutes)
        for _ in range(52):
            expected.draw(255)

    # INVESTID.TXT: 02:40 occurs twice. Either match starts the same clock.
    events = (160, 273, 280, 360, 420, 510, 540, 570, 600, 690, 880, 960, 1080,
              1081, 1150, 1220, 1410)
    expected.draw(120)  # tcDoneSouthhampton rolls actionTime even for Gehen
    expected.advance(560 + expected.draw(270))
    leave(107, 7)
    first = next((t for t in events if t >= expected.minute), events[0])
    strike = expected.data[801]
    watch(expected, 800, first)
    expected.data[801] = min(255, expected.data[801] + strike)
    expected.verify(game, 'Tower before the return journey')
    taps(game, 'AAU')
    end = state(game, 800)
    leave(45, 5)
    expected.advance(560 + expected.draw(270))
    expected.verify(game, 'Tower observation and both journeys')
    return end


def tower(game, saved, title):
    gx.enter(game, saved)
    end = watch_tower(game)
    code = restore(game, title, 800)
    print(f'{game.hz} Hz: Tower observation with travel: {end}, {code}', flush=True)
    return code
