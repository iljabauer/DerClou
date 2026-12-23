"""Pad-only London and Tower observation routes, shared by the emulator checks."""

import struct

import cartridge as gx
from cartridge import check
from longplay import taps
from password_ui import Panel


def state(game, offset=732):
    data = gx.campaign(game)
    return (*struct.unpack_from('>IH', data, 720), *data[offset:offset+4])


def restore(game, title, offset=732):
    before = state(game, offset)
    saved = gx.campaign(game)
    code = gx.password(game)
    taps(game, 'B')
    check(game.screen() == title, 'observation did not return to title')
    gx.enter(game, code)
    gx.same_campaign(saved, gx.campaign(game), 'observation restore')
    check(state(game, offset) == before, f'observation changed on restore: {code}')
    taps(game, 'B')
    check(game.screen() == title, 'restored campaign did not return to title')
    return code


def london(game, saved, title):
    panel = Panel(title)
    gx.enter(game, saved)
    taps(game, 'D2ASADA4D4AU2A', wait=25)  # hotel, first taxi, Tante Emma, Beobachten
    panel.capture(game, 'Tante Emma')
    panel.text(40, 169, '15:50', panel.gold, 6)
    panel.text(82, 169, 'Bobby macht Routinegang', panel.gold, 6)
    report = gx.campaign(game)
    game.frames(game.hz)
    gx.same_campaign(report, gx.campaign(game), 'reading the observation log')
    taps(game, 'BA')  # end watch; acknowledge the summary
    early = state(game)
    check(early == (712897, 951, 10, 0, 1, 0), f'early stop: {early}')
    check(struct.unpack_from('>I', gx.campaign(game), 886)[0] == 0xc9bd5831,
          'wrong draw count after stopping observation')
    taps(game, 'B')
    code = restore(game, title)
    print(f'{game.hz} Hz: Bobby at 15:50, stopped at 15:51: {early}, {code}', flush=True)
    return code


def full_day(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'AC')  # hotel target list; C on Tante Emma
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
    check(end == (712898, 950, 255, 234, 1, 0), f'full day: {end}')
    # 49 minutes to Bobby, one matching iteration and 1,440 minutes on watch.
    check(struct.unpack_from('>I', gx.campaign(game), 886)[0] == 0x9f2f8a5d,
          'wrong draw count after full-day observation')
    gx.portrait(game, game.screen())
    taps(game, 'AAB')  # Matt's full-day message, report, back to hotel
    code = restore(game, title)
    print(f'{game.hz} Hz: 24 hours after the first event: {end}, {code}', flush=True)
    return code


def interior(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'D2ASADA4D4AADA', wait=25)
    unknown = game.screen()
    check(state(game) == (712897, 954, 0, 0, 0, 0), 'entering Tante Emma granted knowledge')
    taps(game, 'BUA')
    check(state(game)[1] == 980, 'wrong LOOK or exit charge')
    taps(game, 'UABDADA')  # one quick survey; return to the same interior
    door = game.screen()
    check(door != unknown, 'partial knowledge did not reveal the door')
    before = gx.campaign(game)
    taps(game, 'A')
    check(door == game.screen(), 'more than one accessible object with 128 knowledge')
    gx.same_campaign(before, gx.campaign(game), 'cycling interior targets')
    taps(game, 'BUA')
    end = state(game)
    check(end == (712897, 1071, 128, 5, 1, 0), f'LOOK changed investigation: {end}')
    taps(game, 'BB')
    check(game.screen() == title, 'interior did not return to title')
    print(f'{game.hz} Hz: interior LOOK at 0 and 128 knowledge, 19 minutes each', flush=True)


def tower(game, saved, title):
    gx.enter(game, saved)
    day, minute, *_ = state(game, 800)
    taps(game, 'D3A')  # Tower beobachten
    game.tap('c', wait=150)
    taps(game, 'AA')
    end = state(game, 800)
    elapsed = (end[0] - day)*1440 + end[1] - minute
    check(2560 <= elapsed < 4538 and end[2] == 255 and end[3] and end[4:] == (1, 0), f'Tower: {end}')
    code = restore(game, title, 800)
    print(f'{game.hz} Hz: Tower observation with travel: {end}, {code}', flush=True)
    return code
