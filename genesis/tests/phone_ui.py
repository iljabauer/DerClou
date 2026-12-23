"""Use the room telephone to hire a driver through real pad input."""

import json
import textwrap

import cartridge as gx
from information_ui import CampaignClock
from longplay import console, taps


def rehire(game):
    """From the first hotel row, call Justin until she answers; finish on the same row."""
    state = CampaignClock(game)
    data = state.data
    directory = [9801+i for i in range(1, 58) if data[281 + 4*i] & 2]
    gx.check(data[437] == 7 and 9840 in directory, 'Justin must be known, free and open to offers')
    index = directory.index(9840)
    taps(game, 'DA')
    for _ in range(8):
        state.advance(4)
        game.tap('z', wait=55)
        state.verify(game, 'line not yet selected')
        game.tap('a', wait=55)
        game.tap(*(['down'] * index), wait=18)
        game.tap('a', wait=55)
        if state.draw(9) != 3:
            break
        state.verify(game, 'busy line')
        game.tap('a', wait=55)
    else:
        raise RuntimeError('Justin still busy')
    data[511] = min(255, data[511] + 5)
    state.verify(game, 'Justin answered')
    # Greeting, Job, group of two, quote, accept and close the conversation.
    taps(game, 'A5B')
    data[437] = 14
    data[510] = (data[510] + 1) & 255
    data[511] = min(255, data[511] + 10)
    state.verify(game, 'phone recruitment')
    taps(game, 'BU')
    state.verify(game, 'return to hotel')


def calls(hz):
    from blastem import KIOSK_PASSWORD
    from grave import Screen

    reference = json.loads((gx.TESTS / 'desktop/b5.json').read_text(encoding='utf-8'))
    contacts = ('Herbert Briggs', 'Frank Maloya', 'John Gludo', 'Mary Bolton',
                'Eric Pooly', 'Justin White', 'Ben Riggley')

    def speech(speaker, prefix, quote=None):
        row = next(r for case in reference.values() for r in case
                   if r[0] == 'text' and r[3].startswith(prefix))
        panel.capture(game, prefix)
        panel.heading(speaker, x=80)
        text = ' '.join(' '.join(row[3:]).split())
        if quote:
            # The kiosk route has different capability totals from the SDL pub fixture.
            text = text.replace('47 Prozent', f'{quote} Prozent')
        for i, line in enumerate(textwrap.wrap(text, 38)):
            panel.text(80, 160 + i*11, line, panel.paper, 6)
        taps(game, 'A')

    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        panel = Screen(title)
        gx.enter(game, KIOSK_PASSWORD)
        state = CampaignClock(game)
        data = state.data
        taps(game, 'DA')
        size = 320*144*game.pixel_size
        room = game.screen()[:size]
        taps(game, 'Z')
        phone = game.screen()[:size]
        gx.check(phone != room, 'missing telephone overlay')
        state.advance(4)
        state.verify(game, 'first call before selection')
        speech('Matt Stuvysunt', 'Hallo? Ja...')
        panel.menu(game, 'Telefonieren', contacts, page=1)
        taps(game, 'R')
        panel.menu(game, 'Telefonieren', ('Lieber, doch nicht.',), page=2)
        taps(game, 'LD5A')
        gx.check(state.draw(9) == 3, 'expected busy line')
        state.verify(game, 'busy line')
        speech('Ben Riggley', 'Tut mir leid, aber der Teilnehmer')
        gx.check(game.screen()[:size] == room, 'busy: room not restored')

        taps(game, 'ZAD5A')
        state.advance(4)
        gx.check(state.draw(9) == 1, 'expected answer')
        data[511] += 5
        state.verify(game, 'answered redial')
        gx.check(game.screen()[:size] == phone, 'redial: changed telephone overlay')
        speech('Justin White', 'Mr. Stuvysunt!')
        taps(game, 'A2')
        speech('Justin White', 'Gut, dann will ich 47 Prozent', quote=38)
        taps(game, 'DA')
        data[436] = 20  # 24 minus floor(24/5)
        data[510:512] = bytes([2, 75])
        state.verify(game, 'declined offer')
        speech('Justin White', 'Das war mein Angebot.')
        taps(game, 'BZAD5A6B')
        state.advance(4)
        gx.check(state.draw(9) == 1, 'expected second answer')
        data[437] = 14
        data[510:512] = bytes([3, 90])
        state.verify(game, 'accepted offer')

        taps(game, 'ZAA')
        state.advance(4)
        state.verify(game, 'Briggs absent: no line draw')
        speech('Ben Riggley', 'Tut mir leid, aber dort')
        gx.check(game.screen()[:size] == room, 'absent: room not restored')
        taps(game, 'BU')
        state.verify(game, 'hotel after four calls')
        code = gx.password(game)
        taps(game, 'B')
        gx.check(game.screen() == title, 'phone: return to title')
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, code)
        state.verify(game, 'cold restore of sympathy, offers and roster')
        taps(game, 'DA' 'ADA4' 'D4A' 'UABAB')  # Dan, Tante Emma, two surveys
        gx.check(gx.campaign(game)[732:736] == bytes([255, 10, 1, 0]), 'missing street surveys')
        taps(game, 'U2A' 'R2UA' 'AABU')  # taxi to Holland Street, hotel, first row
        home = CampaignClock(game)
        gx.check((home.day, home.minute, home.rng) == (712897, 1121, 0x8d03d673),
                 'hotel after Tante Emma at 18:41')
        taps(game, 'ASA4S')  # plan with the Fiat and the only available driver
        after = gx.campaign(game)
        from draft_ui import editor
        gx.check(editor(game)[0] == (9801, 9840), 'restored crew must be Matt and Justin')
        home.verify(game, 'preview must not set campaign crew flags')
        gx.check(after[510:512] == bytes([3, 90]), 'organization repeated the offer')
    print(f'{hz} Hz: busy, answered, refused, accepted, absent, 15:17 cold restore, '
          'street surveys, 18:41 hotel and crew OK')
    return code


if __name__ == '__main__':
    gx.check(calls(60) == calls(50), 'regional phone checkpoints differ')
