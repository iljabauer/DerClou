#!/usr/bin/env python3
"""Play the police badge detour and Dart, family and Starford prison endings in GX.

Run python3 -B genesis/tests/alternate.py --hz 60 and repeat with --hz 50.
"""

import argparse
from pathlib import Path
import struct

import cartridge as gx
import longplay
from cartridge import check
from longplay import taps
from password_ui import Panel
from sabien import restore, scenes


# V1 hotel passwords obtained with pad input: longplay after Baker Street,
# sabien after the walk and after the Tower (without the Crown).
BAKER = 'DJAKBPAE7WCXDLJCRSFALKQAJKAG53ACUMALEA98N7F2ABH'
WALK = 'DSMCABVBVZ5S5JF6ZXHNNV8CBCUMSCABUSUAP2T4A9JUAFEYAWJB9634V3Y2SA6Z'
STARFORD = ('DSMCAB5KVZ5S567ALDHSCEXMDEEUGEH3Z9999EJ6TC'
            'JSANWESDQENKPDWB8TEALKNBJSD93F4234ZTY2SAK3')


def panel(game):
    # Compare only the dialogue body within a run. Exclude animated scenery,
    # speaker portraits, headers and controls; no fixed palette or art hashes.
    frame = game.screen()
    size = game.pixel_size
    return b''.join(frame[(320*y+80)*size:(320*y+312)*size] for y in range(160, 204))


def exits(game):
    # Compare street menus without the clock or animated scenery.
    return game.screen()[-320*65*game.pixel_size:]


def finish(game, title, pages, state, clock, label):
    seen = set()
    for i in range(pages):
        body = panel(game)
        pixels = memoryview(body).cast('H' if game.pixel_size == 2 else 'I')
        check(body not in seen and len(set(pixels)) > 1, f'{label}: missing page {i+1}')
        seen.add(body)
        taps(game, 'A')
    data = gx.campaign(game)
    # Campaign.burglaries, milestone, phase, ending, then day and minute.
    actual = tuple(data[862:866]), struct.unpack_from('>IH', data, 720)
    check(actual == (state, clock), f'{label}: unexpected outcome {actual}')
    check(game.screen() == title, f'{label}: did not return to title')
    print(f'{game.hz} Hz: {label}, ending {state[-1]}, {pages} pages and title OK', flush=True)


def badge(game, title):
    for accept in (False, True):
        taps(game, 'A9DA4DA4')  # refused at reception, Dan's free ticket
        gx.arrival(game, 606, 0x2df7eeb0)
        taps(game, 'DAD3AUA3')  # Watling Street → police, leave without the loan
        data = gx.arrival(game, 661, 0x67c3934b)
        check(data[860] == 1 and data[875] == 4, 'did not take the police badge')
        taps(game, 'DAUA6')  # Cars & Vans, Danner's £20
        gx.arrival(game, 725, 0x7f71ad2a, money=23)
        taps(game, 'DAU2A10')  # taxi to Holland, pay £10, call home
        gx.arrival(game, 789, 0xf9ec6309, money=13)
        taps(game, 'AU2A7')  # walk to Fat Man's, read up to Briggs's offer
        data = gx.arrival(game, 807, 0x5cddbd88, money=13)
        counts = struct.unpack_from('>131H', data)
        check((counts[6], counts[53], counts[58]) == (3, 4, 2),
              'wrong taxi, Holland or reception count before answering Briggs')
        if accept:
            taps(game, 'A7')  # accept and finish the conversation at the pub
            gx.arrival(game, 840, 0x5cd2f9e8, money=28)
            taps(game, 'A9B')  # Holland → lobby → room, letter, checkpoint
            gx.arrival(game, 902, 0x9a9e2e30, money=28)
            taps(game, 'A3BA4S')
            game.expect(gx.EDIT, gx.START, 'organize after the Danner visit')
            route = gx.read_route()
            for button, end in route:
                game.tap(*([button] * (end.count - game.actor('zoomPlan').count)), wait=3)
                game.expect(gx.EDIT, end, 'kiosk with badge')
            gx.fast_playback(game, route)
            taps(game, 'ASDA4S')  # deny Gludo, sell to Maloya and enter London
            gx.arrival(game, 1073, 0xd2a9d2e1, day=712897, money=128)
        else:
            taps(game, 'DA5DA5')  # refuse, take the ring, resume on Holland Street
            data = gx.arrival(game, 558, 0x544f4a13, day=712880, money=13)
            check(not data[730] and struct.unpack_from('>I', data, 524+34*4)[0] == 320,
                  'expected the ring without a kiosk plan')
            taps(game, 'A4D2A')  # enter the hotel, admit knowing where the ring is
            reply = panel(game)
            taps(game, 'B')
            check(panel(game) == reply and gx.campaign(game)[880] == 3,
                  'B undid the answer to Pooly')
            taps(game, 'A7B')  # finish Pooly's reply and Ben's letter, return to checkpoint
            gx.arrival(game, 605, 0x0d33d768, day=712880, money=13)
        code = restore(game, title)
        scenes(game, 55, 59, 60, 61, 62, 83, 113)  # Dan through Briggs, Pooly and the letter
        data = gx.campaign(game)
        check(data[860] == 1, 'lost police badge')
        counts = struct.unpack_from('>131H', data)
        check((counts[6], counts[50], counts[53], counts[58]) == (3, 1, 5, 2),
              'wrong taxi, lobby, Holland or reception count after detour')
        expected = [2, 0, 4, 1, 2, 1, 0, 0, 0, 0, 0, 1] if accept else [2, 0, 4, 1, 0, 2, 2, 3, 0, 0, 0, 0]
        check(data[873:885] == bytes(expected), 'lost badge route answers or dealer')
        check(struct.unpack_from('>III', data, 512) == ((128, 172, 106) if accept else (13, 0, 0)),
              'wrong balance after Danner and hotel payment')
        check(struct.unpack_from('>I', data, 524 + 34*4)[0] == (0 if accept else 320), 'ring')
        # A second walk through Holland and reception cannot repeat the call or letter.
        taps(game, 'DAAAAB')
        restore(game, title)
        after = gx.campaign(game)
        scenes(game, 83, 113)
        check(after[860] == 1 and after[873:885] == data[873:885], 'lost badge detour on return')
        check(after[512:720] == data[512:720], 'hotel return changed money or loot')
        check(struct.unpack_from('>H', after, 724)[0] == (1094 if accept else 626),
              'wrong time after the second hotel visit')
        taps(game, 'B')
        check(game.screen() == title, 'badge route did not return to title')
        print(f'{game.hz} Hz: badge, Danner and {"kiosk" if accept else "ring"} restored: {code}', flush=True)


def dealers(game, title):
    gx.enter(game, BAKER)
    taps(game, 'DAA')
    holland = exits(game)
    taps(game, 'D3AA')
    scenes(game, 74)
    check(exits(game) == holland, 'Maloya did not send Matt back to Holland Street')
    taps(game, 'B')
    check(exits(game) == holland, 'B left Holland Street')
    # Both "...doch nicht!" and B show LOVELY_TAXI before the 20-minute charge.
    speech = Panel(title)
    for cancel, minute in (('UA', 612), ('B', 640)):
        taps(game, 'DA')
        before = gx.campaign(game)
        check(struct.unpack_from('>H', before, 724)[0] == minute, 'wrong taxi pickup time')
        taps(game, cancel)
        speech.capture(game, 'LOVELY_TAXI')
        for i, line in enumerate(('Entschuldigen Sie, aber ich wollte nur',
                                  'mal ein Taxi von innen sehen.', 'Wiedersehen.')):
            speech.text(80, 160 + 11*i, line, speech.paper, 6)
        gx.same_campaign(before, gx.campaign(game), 'taxi cancellation dialogue')
        taps(game, 'A')
        check(exits(game) == holland and struct.unpack_from('>H', gx.campaign(game), 724)[0] == minute + 20,
              'taxi cancellation after dealer refusal lost the departure point or time')
    taps(game, 'AABB')  # lobby → room → hotel menu → title
    check(game.screen() == title, 'walking route did not return to title')

    gx.enter(game, BAKER)
    before = gx.campaign(game)
    taps(game, 'DAAD3AA')  # after job five Maloya sends Matt back to Holland Street
    scenes(game, 74)
    data = gx.campaign(game)
    check(data[512:720] == before[512:720] and struct.unpack_from('>H', data, 724)[0] == 604,
          'frightened Maloya traded or charged the wrong time')
    taps(game, 'DAU4AD3A17')  # Watling Street → police; Gludo burns the office
    scenes(game, 72)
    taps(game, 'DARUAD3A')  # taxi to Holland Street, enter Maloya's
    taps(game, 'DADA7B')  # Handel → request offers → accept all three
    data = gx.campaign(game)
    check(not any(data[524:720]) and struct.unpack_from('>H', data, 724)[0] == 700,
          'unsold goods or wrong time after visiting Maloya')
    check(struct.unpack_from('>III', data, 512) == (395, 623, 383),
          'unexpected balance or stolen totals after three sales')
    taps(game, 'UAAAB')  # leave dealer, walk back through reception
    check(struct.unpack_from('>H', gx.campaign(game), 724)[0] == 725, 'dealer return time')
    restore(game, title)
    check(gx.campaign(game)[512:720] == data[512:720], 'sale lost on restore')
    taps(game, 'B')
    check(game.screen() == title, 'dealer route did not return to title')
    print(f'{game.hz} Hz: dealer refusal, police visit and three sales restored', flush=True)


def dart(game, title):
    gx.enter(game, BAKER)
    # V1 predates the extra journeys in the new campaign.
    longplay.checkpoint(game, 5, longplay.JOBS[2]._replace(day=712899, minute=565, money=129))
    check(not gx.campaign(game)[860], 'expected Matt without a police badge')
    taps(game, 'DAADAU4AD3A17')  # taxi to Watling Street, Gludo burns the office
    scenes(game, 72)
    watling = exits(game)
    taps(game, 'UA4B')  # cancel before giving a name; the walk still costs eight minutes
    data = gx.campaign(game)
    check(exits(game) == watling and struct.unpack_from('>H', data, 724)[0] == 632,
          'cancelling the raid lost Watling Street or refunded the walk')
    check(struct.unpack_from('>2H', data, 81*2) == (0, 0) and not any(data[881:883]),
          'cancelled raid was committed')
    taps(game, 'UA5B3A')  # confirm the first name, dismiss replies, meet Grull in prison
    scenes(game, 81)
    choice = panel(game)
    taps(game, 'D')
    check(panel(game) != choice, 'missing Dart choice')
    taps(game, 'U')
    check(panel(game) == choice, 'could not reselect the Dimensionsbrecher')
    taps(game, 'AB')  # confirm, then dismiss Grull's reply
    finish(game, title, 8, (5, 5, 0, 4), (712899, 674), 'Dart and monastery')
    scenes(game, 82)
    check(gx.campaign(game)[881:883] == bytes([1, 1]), 'B undid the raid or Dart answer')


def family(game, title):
    gx.enter(game, WALK)
    scenes(game, 100)
    check(gx.campaign(game)[868] == 1, 'lost the walk with Sabien')
    longplay.start_job(game, 9, longplay.JOBS[-1])
    taps(game, 'A20')  # report through to ST_18_MATT_0
    scenes(game, 102, 103)
    first = panel(game)
    taps(game, 'D')
    check(panel(game) != first, 'missing second confession answer')
    taps(game, 'A')  # give up burglary; ST_19_OLD_0
    finish(game, title, 2, (9, 9, 1, 5), (712902, 605), 'Sabien and family')
    scenes(game, 104)
    check(gx.campaign(game)[883] == 2, 'lost retirement answer')
    check(not gx.campaign(game)[872], 'retirement continued to Southampton')


def prison(game, title, world):
    gx.enter(game, STARFORD)
    check(gx.campaign(game)[864:866] == bytes([4, 0]), 'expected Starford available')
    plan = longplay.Finale(game, world, True)
    # Keep Matt at (13,32). Signal Ken and Briggs on schedule, but never
    # switch the power panels. The team finishes and fails the objective.
    plan.wait(2053)
    plan.route('CDA', 2068)
    plan.wait(630)
    plan.route('CDRA', 2713)
    plan.wait(3076)
    plan.route('CDRA', 5804)
    plan.replay(6090, 17, 0x143, [(13, 32), (299, 232), (289, 235), (275, 234)])
    data = gx.campaign(game)
    check(data[865] == 2 and not data[807], 'failed Starford marked complete or escaped prison')
    scenes(game, 115)
    # ST_28_OLD_1, THE_END_PRISON, THE_END_MONASTERY.
    finish(game, title, 3, (9, 9, 4, 2), (719792, 977), 'Starford prison at tick 6090')


def flight(game, title, world):
    gx.enter(game, STARFORD)
    plan = longplay.Finale(game, world, True)
    plan.wait(180)
    game.tap('start')
    matt = game.screen()
    game.tap('a', wait=25)
    # Compare only the name in the first HUD row; ignore clock and scenery.
    def name(frame):
        size = game.pixel_size
        return b''.join(frame[(320*y+88)*size:(320*y+224)*size] for y in range(160, 168))
    check(name(game.screen()) != name(matt), 'partner view did not change')
    game.tap('b', wait=55)
    plan.expect(180)
    game.tap('start', wait=25)
    game.tap('start', wait=25)
    tick = plan.ticks()
    game.frames(game.hz)
    check(plan.ticks() == tick, 'clock advanced during flight confirmation')
    game.tap('b', wait=45)
    check(plan.ticks() > tick, 'cancel did not resume replay')
    game.tap('start', wait=25)
    game.tap('a', wait=90)
    flags = struct.unpack_from('=H', game.ram, plan.clock + 8)[0]
    check(flags & 32 and gx.campaign(game)[865] == 2, 'missing emergency flight or prison')
    taps(game, 'A3')
    check(game.screen() == title, 'flight did not return to title')
    print(f'{game.hz} Hz: partner view, return to plan, pause, resume and flight OK')


def run(core, rom, symbols, hz):
    with longplay.console(core, rom, symbols, hz) as (game, title):
        badge(game, title)
        dealers(game, title)
        dart(game, title)
        family(game, title)
        prison(game, title, longplay.world_offset(symbols))
        flight(game, title, longplay.world_offset(symbols))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
