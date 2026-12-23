"""Pad-only London and Tower observation routes, shared by the emulator checks."""

import struct

import cartridge as gx
from cartridge import check
from information_ui import CampaignClock, home_from_emma
from longplay import taps
from password_ui import Panel


def state(game, offset=732):
    data = gx.campaign(game)
    return (*struct.unpack_from('>IH', data, 720), *data[offset:offset+4])


def watch(clock, offset, first, *, early=False):
    # Search draws for residents before strike, including one last strike
    # without advancing at the match. On watch the order reverses.
    strikes = 0
    for _ in range((first - clock.minute) % 1440):
        clock.advance(1)
        strikes += clock.draw(6) == 1
    strikes += clock.draw(6) == 1
    for _ in range(1 if early else 1440):
        strikes += clock.draw(6) == 1
        clock.advance(1)
    clock.data[offset:offset+3] = bytes([10 if early else 255, min(255, strikes), 1])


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
    taps(game, 'U2A', wait=25)  # Beobachten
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
    watch(expected, 732, 950, early=True)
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
    taps(game, 'U2A', wait=25)
    panel = Panel(title)
    panel.capture(game, 'patrol before the first event')
    panel.text(40, 169, '15:14', panel.gold, 6)
    panel.text(82, 169, 'Eine Patrouille fährt vorbei...', panel.gold, 6)
    taps(game, 'A')
    panel.capture(game, 'event log')
    panel.text(82, 163, 'Bobby macht Routinegang', panel.gold, 6)
    panel.text(82, 177, 'Eine Patrouille fährt vorbei...', panel.paper, 6)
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
    check(state(game) == (712897, 954, 0, 0, 0, 0), 'entering Tante Emma granted knowledge')
    expected = CampaignClock(game)
    taps(game, 'B')
    expected.advance(19)
    expected.verify(game, 'LOOK without knowledge')
    taps(game, 'UA')
    check(state(game)[1] == 980, 'wrong LOOK or exit charge')
    taps(game, 'UABDADA')  # one quick survey; return to the same interior
    door = game.screen()
    check(door != unknown, 'partial knowledge did not reveal the door')
    before = gx.campaign(game)
    taps(game, 'A')
    check(door == game.screen(), 'more than one accessible object with 128 knowledge')
    gx.same_campaign(before, gx.campaign(game), 'cycling interior targets')
    expected = CampaignClock(game)
    taps(game, 'B')
    expected.advance(19)
    expected.verify(game, 'LOOK with partial knowledge')
    taps(game, 'UA')
    end = state(game)
    check(end == (712897, 1071, 128, 5, 1, 0), f'LOOK changed investigation: {end}')
    home_from_emma(game, 'DA')
    taps(game, 'B')
    check(game.screen() == title, 'interior did not return to title')
    print(f'{game.hz} Hz: interior LOOK at 0 and 128 knowledge, 19 minutes each', flush=True)


def tower(game, saved, title):
    gx.enter(game, saved)
    expected = CampaignClock(game)
    day, minute, *_ = state(game, 800)
    taps(game, 'D3A')  # Tower beobachten
    game.tap('c', wait=150)
    # INVESTID.TXT: 02:40 occurs twice. Either match starts the same
    # 24-hour clock. Both journeys make a travel roll and two resident draws.
    events = (160, 273, 280, 360, 420, 510, 540, 570, 600, 690, 880, 960, 1080,
              1081, 1150, 1220, 1410)
    expected.advance(560 + expected.draw(270))
    first = next((t for t in events if t >= expected.minute), events[0])
    watch(expected, 800, first)
    expected.verify(game, 'Tower before the return journey')
    taps(game, 'AA')
    end = state(game, 800)
    elapsed = (end[0] - day)*1440 + end[1] - minute
    check(2560 <= elapsed < 4538 and end[2] == 255 and end[3] and end[4:] == (1, 0), f'Tower: {end}')
    expected.advance(560 + expected.draw(270))
    expected.verify(game, 'Tower observation and both journeys')
    code = restore(game, title, 800)
    print(f'{game.hz} Hz: Tower observation with travel: {end}, {code}', flush=True)
    return code
