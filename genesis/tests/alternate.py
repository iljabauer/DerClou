#!/usr/bin/env python3
"""Play the badge detour, kiosk and ring sales, Dart, family and Starford prison endings in GX.

Run python3 -B genesis/tests/alternate.py --hz 60 and repeat with --hz 50.
"""

import argparse
from copy import copy
from pathlib import Path
import struct
import textwrap

import cartridge as gx
import longplay
from cartridge import check
from longplay import taps
from password_ui import Panel
from sabien import restore, scenes
from convert_story import sections


# V1 hotel passwords obtained with pad input: longplay after Baker Street,
# sabien after the walk and after the Tower (without the Crown).
BAKER = 'DJAKBPAE7WCXDLJCRSFALKQAJKAG53ACUMALEA98N7F2ABH'
WALK = 'DSMCABVBVZ5S5JF6ZXHNNV8CBCUMSCABUSUAP2T4A9JUAFEYAWJB9634V3Y2SA6Z'
STARFORD = ('DSMCAB5KVZ5S567ALDHSCEXMDEEUGEH3Z9999EJ6TC'
            'JSANWESDQENKPDWB8TEALKNBJSD93F4234ZTY2SAK3')
# V7 from the badge route below, with Frank as driver instead of Justin.
BADGE_PREPARED = ('QAEZK27GAJJTAAESASESJSP2AAYNUPRAADKY4P4QCQXVYV2XGZCAAD5WC3UADJGCUM'
                  'SAKY6FBDCWTBL2SX6JMCECTL8SU5AVDZYZLKLT7KTNZGT66K7KSAAAS2MVJTAXLL2PG')
BADGE_PENDING = ('QJAF3934QDJJTAAFY3HSABJAAAAAAAAT6AAP4VPAJAABAAAAAASAAAAVR4AMJAAAA'
                 'WAPA2LKQAJJZ2KYREUJ8LCGFGV2L8EFST6N8DCUDRFZGFAX7LM24LFCP3E4YKNYT'
                 'A67T6TSTY4WX5DKBJLJRN6BABZD2WD2PD59SSANVJABQMJS2MVJTAXLL2F4')
BADGE_SOLD = ('QJAFGRD7E8JJ3AAPYKHSABJAAAAAAABNHSACHLPWCSAACAAAAABAAAABHCFBJU6SK'
              'BJA4BSWU6ACPV3FUHUSTTM2S36GFEG8MNYLCYUHNQNL8XF6PFCTG6UPYTA67T6TST'
              'Y4WX4SWS832CADQHTJHS4HZ9BAA3GSAC6YTBSZGTCBLWXSGA')
BADGE_RETURN = ('QJAHBLDLAFJJ3AAPZSABNV2AAWAAAAAAAAYV2ABHXG4BJAABAAAAAASAAAAVTPAWKQ'
                'JESWAPA2LKQABG36U3D3JJ2X6JN8DCUDRFZJLPFXPEQ262X7LM24LFCP3MJSQQ28J2'
                'J5PLL7JLJRN6BABZD2WD2PD59SSANVJABQMJS2MVJTAXLL2JD')
STARFORD_PRISON = [('STORY_1D', key) for key in ('ST_28_OLD_1', 'THE_END_PRISON', 'THE_END_MONASTERY')]


def panel(game):
    # Compare only the dialogue body within a run. Exclude animated scenery,
    # speaker portraits, headers and controls; no fixed palette or art hashes.
    frame = game.screen()
    size = game.pixel_size
    return b''.join(frame[(320*y+80)*size:(320*y+312)*size] for y in range(160, 204))


def exits(game):
    # Compare street menus without the clock or animated scenery.
    return game.screen()[-320*65*game.pixel_size:]


def script(book, key):
    # Reflow the German text from the original file, including the distinct
    # STORY_0D ("das") and STORY_1D ("dies") monastery speeches.
    table = str.maketrans({'Ä': 'Ae', 'Ö': 'Oe', 'Ü': 'Ue', 'ß': 'ss'})
    return [line.translate(table) for line in sections(book)[key]]


def check_choice(game, title, book, key, cursor=0):
    speech = Panel(title)
    speech.capture(game, key)
    selected = copy(speech)
    selected.ink = speech.wine
    lines = [(i, line) for i, answer in enumerate(script(book, key))
             for line in textwrap.wrap(answer.removeprefix('*'), 36)]
    top, pitch = {2: (168, 16), 3: (160, 16), 4: (158, 12)}[len(lines)]
    for row, (i, line) in enumerate(lines):
        target = selected if i == cursor else speech
        target.text(96, top + row*pitch, line, speech.gold if i == cursor else speech.paper, 6)


def finish(game, title, cues, state, clock, label, *, family_card=False):
    speech = Panel(title)
    pages = 0
    for book, key in cues:
        lines = textwrap.wrap(' '.join(script(book, key)), 38)
        while lines:
            count = 7 if len(lines) > 8 else len(lines)
            top, pitch = {5: (159, 9), 6: (156, 9), 7: (155, 8),
                          8: (153, 8)}.get(count, (160, 11))
            speech.capture(game, key)
            for row, line in enumerate(lines[:count]):
                speech.text(80, top + row*pitch, line, speech.paper, 6)
            lines = lines[count:]
            pages += 1
            taps(game, 'A')
    if family_card:
        family = speech.pixels[:140*320]
        card = game.screen()
        top = memoryview(card).cast('H' if game.pixel_size == 2 else 'I')[:140*320]
        check(top != family and len(set(top)) > 2, 'missing family THE END overlay')
        game.frames(2 * game.hz)
        check(game.screen() == card, 'family end card dismissed without input')
        taps(game, 'A')
    data = gx.campaign(game)
    # Campaign.burglaries, milestone, phase, ending, then day and minute.
    actual = tuple(data[862:866]), struct.unpack_from('>IH', data, 720)
    check(actual == (state, clock), f'{label}: unexpected outcome {actual}')
    check(game.screen() == title, f'{label}: did not return to title')
    print(f'{game.hz} Hz: {label}, ending {state[-1]}, {pages} pages and title OK', flush=True)


def badge_kiosk(game, title):
    taps(game, 'A7')  # accept and finish the conversation at the pub
    gx.arrival(game, 840, 0x5cd2f9e8, money=28)
    taps(game, 'AYA6B')  # Holland Street → hire Frank Maloya
    gx.arrival(game, 862, 0x6f851ca8, money=28)
    taps(game, 'DAD3AD2ADAD3A2')  # taxi to Watling Street, buy Mary's £6 crowbar
    gx.arrival(game, 898, 0xb0c141fb, money=22)
    taps(game, 'BUADAD2A9B')  # taxi home, Pooly and Ben's letter
    data = gx.arrival(game, 989, 0x2e9c74c0, money=22)
    frank = 281 + 4*(9814 - 9801)  # MarketContact.flags
    tools = sum(1 << (tool - 9501) for tool in (9501, 9510, 9525))  # hand, crowbar, foot
    check(struct.unpack_from('>II', data, 270) == (tools, 1 << (15 - 1)),
          'missing crowbar or Briggs Fiat')
    check(data[860] == 1 and data[frank] == 14 and data[510] == 1,
          'expected badge and Frank recruited but not selected')
    check((data[1195], data[1195 + 13], data[1253 + 14]) == (0, 110, 50),
          'unexpected initial Matt/Frank recognition or Fiat strike')
    check(data[1280:] == bytes([24, 23, 13, 4, 16, 21, 20, 43]).ljust(57, b'\0'),
          'badge preparation introductions')
    check(restore(game, title) == BADGE_PREPARED, 'badge preparation password')
    taps(game, 'A2DAAS')  # kiosk → driver → Frank → start with the only owned car
    game.expect(gx.START, 'organize after the Danner visit')
    check(gx.campaign(game)[frank] == 30, 'Frank was not selected as driver')
    route = gx.read_route()
    gx.record(game, route)  # Matt takes the cash; Frank's track stays empty
    gx.start_playback(game)
    longplay.fast_play(game, lambda: game.ticks() >= 215, 16)
    game.expect(route[-1][1]._replace(ticks=215), 'badge kiosk escape', finished=True)
    gx.wait_for_report(game)
    gx.arrival(game, 845, 0xe2d1e4cb, day=712897, money=22)
    taps(game, 'ASS')
    pending = gx.arrival(game, 1012, 0x73fce9c3, day=712897, money=22)
    check(pending[1082:1086] == bytes([55, 30, 40, 60]), 'Matt lost his kiosk training')
    check(pending[1116:1118] == bytes([30, 255]), 'Frank lost his kiosk training')
    check((pending[1195], pending[1195 + 13], pending[1253 + 14]) == (25, 0, 90),
          'wrong Matt/Frank recognition or Fiat strike after the kiosk')
    check(pending[861:866] == bytes([10, 1, 1, 0, 0]) and not pending[877] and not pending[884]
          and struct.unpack_from('>5I', pending, 516) == (0, 0, 0, 0, 190), 'expected unsold register cash')
    check(restore(game, title) == BADGE_PENDING, 'badge pending password')
    taps(game, 'DAASDAAD3ADADAA')  # deny Gludo, visit Maloya and read the quote
    offer = gx.arrival(game, 1057, 0xb8e616da, day=712897, money=22)
    check(offer[512:720] == pending[512:720] and offer[877] == 2 and not offer[884], 'premature trade')
    taps(game, 'ABUAAAB')
    after = gx.arrival(game, 1093, 0x4cf1f49e, day=712897, money=40)
    check(after[270:278] == data[270:278] and after[frank] == 7 and after[861] == 10,
          'wrong inventory, driver release or share after the kiosk')
    check(after[1082:] == pending[1082:], 'trade changed training, police memory or introductions')
    check(not any(after[524:720]), 'sold cash remained in inventory')
    scenes(game, 4, 49, 64, 65, 66)  # tools, Maloya and first-job events


def sell_ring(game, title):
    before = gx.campaign(game)
    taps(game, 'DAAD3ADADA2')  # Holland Street → Maloya → Handel → read the offer
    offer = gx.arrival(game, 644, 0x51f091a9, day=712880, money=13)
    check(offer[512:720] == before[512:720], 'Maloya bought the ring before confirmation')
    taps(game, 'ABUAAAB')  # accept, leave Maloya and return to the hotel
    restore(game, title)
    data = gx.arrival(game, 680, 0xd8c91ecd, day=712880, money=128)
    check(data[1280:] == bytes([13]) + before[1280:-1], 'missing Frank after the ring sale')
    check(struct.unpack_from('>III', data, 512) == (128, 115, 115) and not any(data[524:720]),
          'expected £115 for the ring and no remaining loot')
    check(data[860] == 1 and not data[730] and data[873:885] == before[873:885],
          'ring sale changed the badge, kiosk or opening answers')
    scenes(game, 49, 83, 113)  # Maloya, Pooly and the letter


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
            badge_kiosk(game, title)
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
        visits = (5, 2, 8, 2) if accept else (3, 1, 5, 2)
        check((counts[6], counts[50], counts[53], counts[58]) == visits,
              'wrong taxi, lobby, Holland or reception count after detour')
        expected = [2, 0, 4, 1, 2, 1, 0, 0, 0, 0, 0, 1] if accept else [2, 0, 4, 1, 0, 2, 2, 3, 0, 0, 0, 0]
        check(data[873:885] == bytes(expected), 'lost badge route answers or dealer')
        check(struct.unpack_from('>III', data, 512) == ((40, 185, 18) if accept else (13, 0, 0)),
              'wrong balance after Danner and hotel payment')
        check(struct.unpack_from('>I', data, 524 + 34*4)[0] == (0 if accept else 320), 'ring')
        # A second walk through Holland and reception cannot repeat the call or letter.
        taps(game, 'DAAAAB')
        returned = restore(game, title)
        after = gx.campaign(game)
        scenes(game, 83, 113)
        check(after[860] == 1 and after[873:885] == data[873:885], 'lost badge detour on return')
        check(after[512:720] == data[512:720], 'hotel return changed money or loot')
        if accept:
            gx.arrival(game, 1114, 0xc2a1a805, day=712897, money=40)
            check(code == BADGE_SOLD and returned == BADGE_RETURN, 'badge sale or return password')
        else:
            gx.arrival(game, 626, 0x8b83c5c0, day=712880, money=13)
            check(after[1280:] == data[1280:] == bytes([24, 4, 16, 21, 20, 43]).ljust(57, b'\0'),
                  'wrong introductions on the ring route')
            sell_ring(game, title)
        taps(game, 'B')
        check(game.screen() == title, 'badge route did not return to title')
        route = 'Frank and kiosk' if accept else 'ring and £115 sale'
        print(f'{game.hz} Hz: badge, Danner, {route} restored; before second visit: {code}', flush=True)


def sailor(game, title):
    gx.enter(game, gx.PENDING)
    gx.police_memory(gx.campaign(game), 26, 0)
    taps(game, 'DAAS')
    question, before = panel(game), gx.campaign(game)
    check_choice(game, title, 'STORY_0D', 'SAILOR_MATT_1')
    for keys in ('S', 'C', 'BS'):
        taps(game, keys)
        gx.same_campaign(before, gx.campaign(game), 'sailor choice or repeated departure')
        check(panel(game) == question and not before[877], 'sailor question changed')
    taps(game, 'A')
    finish(game, title, [('STORY_0D', 'SAILOR_GLUDO_2'), ('STORY_1D', 'THE_END_PRISON'),
                         ('STORY_1D', 'THE_END_MONASTERY')],
           (1, 1, 0, 2), (719792, 1104), 'sailor arrest')
    after = gx.arrival(game, 1104, 0x6cb40574, day=719792, money=12)
    gx.police_memory(after, 26, 0)
    check(after[1280:] == bytes([21]) + before[1280:-1], 'Gludo introduction after the sailor choice')
    check(game.screen() == title and after[865] == 2 and after[877] == 1 and not after[884],
          'showing goods did not lead to prison, monastery and title')
    print(f'{game.hz} Hz: sailor replay and showing goods → prison, monastery and title OK', flush=True)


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
    longplay.checkpoint(game, 5, longplay.JOBS[2]._replace(day=712899, minute=565, money=129,
                                                          share=62, retained=10))
    check(not gx.campaign(game)[860], 'expected Matt without a police badge')
    taps(game, 'DAADAU4AD3A17')  # taxi to Watling Street, Gludo burns the office
    scenes(game, 72)
    watling = exits(game)
    taps(game, 'UA4')
    check_choice(game, title, 'STORY_0D', 'RAID_MATT_0')
    taps(game, 'CB')  # skip cannot choose a name; cancelling still costs eight minutes
    data = gx.campaign(game)
    check(exits(game) == watling and struct.unpack_from('>H', data, 724)[0] == 632,
          'cancelling the raid lost Watling Street or refunded the walk')
    check(struct.unpack_from('>2H', data, 81*2) == (0, 0) and not any(data[881:883]),
          'cancelled raid was committed')
    taps(game, 'UA5B3A')  # confirm the first name, dismiss replies, meet Grull in prison
    scenes(game, 81)
    choice = panel(game)
    check_choice(game, title, 'STORY_0D', 'DART_MATT_1')
    taps(game, 'D')
    check(panel(game) != choice, 'missing Dart choice')
    check_choice(game, title, 'STORY_0D', 'DART_MATT_1', 1)
    taps(game, 'CU')
    check(panel(game) == choice, 'could not reselect the Dimensionsbrecher')
    taps(game, 'AB')  # confirm, then dismiss Grull's reply
    finish(game, title, [('STORY_0D', key) for key in ('DART_JAEGER_0', 'DART_JAEGER_1', 'THE_END_MONASTERY')],
           (5, 5, 0, 4), (712899, 674), 'Dart and monastery')
    scenes(game, 82)
    check(gx.campaign(game)[881:883] == bytes([1, 1]), 'B undid the raid or Dart answer')


def visit_sabien(game):
    """Keep the one-hour wait on the historical walk route."""
    taps(game, 'ACA')  # continue the report, skip prose, dismiss the suitcase
    gx.arrival(game, 559, 0xd9756f20, day=712922, money=4779)
    check(gx.campaign(game)[864] == 1, 'expected interrupted journey in the room')
    taps(game, 'CACCDADA')  # wait, walk to Holland Street, taxi to Cars & Vans
    gx.arrival(game, 665, 0xdd77b1ea, day=712922, money=4779)
    taps(game, 'UACA')  # parking, skip prose, dismiss the Jaguar still
    gx.arrival(game, 674, 0x2009151f, day=712922, money=4779)
    taps(game, 'DAUAACC')  # taxi to Lisson Grove, enter the flat, stop at Matt's decision


def family(game, title):
    gx.enter(game, WALK)
    scenes(game, 100)
    check(gx.campaign(game)[868] == 1, 'lost the walk with Sabien')
    longplay.start_job(game, 9, longplay.JOBS[-1])
    inquiry = gx.campaign(game)
    check((inquiry[1195], inquiry[1195 + 39], inquiry[1253 + 9]) == (13, 1, 190),
          'wrong Matt/Justin recognition or Jaguar strike after Old Curiosity')
    visit_sabien(game)
    scenes(game, 102, 103)
    gx.arrival(game, 732, 0x2e8b2cfa, day=712922, money=4779)
    check_choice(game, title, 'STORY_1D', 'ST_18_MATT_0')
    first = panel(game)
    taps(game, 'DC')  # skip cannot confirm the second answer either
    check(panel(game) != first, 'missing second confession answer')
    check_choice(game, title, 'STORY_1D', 'ST_18_MATT_0', 1)
    taps(game, 'A')  # give up burglary; ST_19_OLD_0
    finish(game, title, [('STORY_1D', 'ST_19_OLD_0')], (9, 9, 1, 5), (712922, 766),
           'Sabien and family', family_card=True)
    retired = gx.arrival(game, 766, 0x61c0a60b, day=712922, money=4779)
    check(retired[1195:] == inquiry[1195:] and struct.unpack_from('>I', retired, 274)[0] == 1 << 14,
          'expected Fiat alone after the explosion, with police memory retained')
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
    # Matt never reaches the car, so the finished plan also sets CREW_EMERGENCY.
    plan.replay(6090, 17, 0x163, [(13, 32), (299, 232), (289, 235), (275, 234)])
    data = gx.campaign(game)
    check(data[865] == 2 and not data[807], 'failed Starford marked complete or escaped prison')
    scenes(game, 115)
    finish(game, title, STARFORD_PRISON, (9, 9, 4, 2), (719792, 977), 'Starford prison at tick 6090')
    gx.arrival(game, 977, 0x1cc3d2a7, day=719792, money=4779)


def flight(game, title, world):
    gx.enter(game, STARFORD)
    plan = longplay.Finale(game, world, True)
    plan.wait(180)
    game.tap('start', 'start', 'a')
    matt = game.screen()
    game.tap('a', wait=25)
    # Compare only the name in the first HUD row; ignore clock and scenery.
    def name(frame):
        size = game.pixel_size
        return b''.join(frame[(320*y+88)*size:(320*y+224)*size] for y in range(160, 168))
    check(name(game.screen()) != name(matt), 'partner view did not change')
    tick = plan.ticks()
    game.tap('b', wait=55)
    check(tick < plan.ticks() < 180, 'B interrupted live playback')
    game.tap('start', wait=25)
    tick = plan.ticks()
    game.frames(game.hz)
    check(plan.ticks() == tick, 'clock advanced during flight confirmation')
    game.tap('b', wait=45)
    check(plan.ticks() > tick, 'cancel did not resume replay')
    # Stop on the same simulation tick on PAL and NTSC before confirming.
    for _ in range(game.hz * 4):
        if plan.ticks() >= 10:
            break
        game.frames(1)
    game.tap('start', wait=25)
    plan.expect(10)
    game.tap('a', wait=(280 * game.hz + 59) // 60 + 90)
    plan.expect(11)
    flags = struct.unpack_from('=H', game.ram, plan.clock + 8)[0]
    check(flags & 32 and gx.campaign(game)[865] == 2, 'missing emergency flight or prison')
    finish(game, title, STARFORD_PRISON, (9, 9, 4, 2), (719792, 977), 'Starford flight at tick 11')
    gx.arrival(game, 977, 0x976eb1b8, day=719792, money=4779)
    print(f'{game.hz} Hz: partner view, live B, pause, resume and flight OK')


def run(core, rom, symbols, hz):
    with longplay.console(core, rom, symbols, hz) as (game, title):
        badge(game, title)
        sailor(game, title)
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
