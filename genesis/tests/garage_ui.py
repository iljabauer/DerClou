"""Service the kiosk Fiat, restore it cold, sell it and inspect Marc's stock."""

import struct

import cartridge as gx
from information_ui import CampaignClock, Panel
from longplay import console, taps


FIAT = 947 + 14 * 5


def repair(game, title, code):
    gx.enter(game, code)
    taps(game, 'D2ASADA4RDAD2AUA')  # Dan's first ride, Cars & Vans, Werkstatt
    expected = CampaignClock(game)
    gx.check(expected.minute == 954 and expected.rng == 0xe9d786ac, 'garage at 15:54')
    data = expected.data
    gx.check(data[FIAT:FIAT+5] == bytes([80, 80, 70, 90, 7]), 'factory Fiat')
    size = 320 * 144 * game.pixel_size
    original = game.screen()[:size]
    money = 110
    # Match the three increments and the separate stop in the SDL trace.
    for part, rate in ((2, 2), (3, 1), (1, 3)):
        game.tap('down', wait=18)
        game.tap('a', wait=0)
        for i in range(4):
            expected.advance(3)
            money -= rate
            struct.pack_into('>I', data, 512, money)
            if i:
                data[FIAT+part] += 1
                data[FIAT] = sum(data[FIAT+1:FIAT+4]) // 3
            expected.verify(game, f'part {part}, increment {i}')
            if i < 3:
                game.frames(game.hz // 2 - 1)
                expected.verify(game, 'no early payment')
                game.frames(1)
        game.frames(12)  # let the fourth sheet finish loading, then stop
        game.tap('b', wait=30)
        expected.verify(game, 'stop without an extra payment')
    taps(game, 'DAAADA')  # approve £8; Hellgrün → Blau
    blue = game.screen()[:size]
    gx.check(blue != original, 'missing repaint')
    taps(game, 'AB')
    expected.advance(137)
    expected.advance(9)
    data[FIAT+4] = 8
    struct.pack_into('>I', data, 512, 78)
    expected.verify(game, 'service exit')
    gx.check(data[FIAT:FIAT+5] == bytes([83, 83, 73, 93, 8]), 'Profi repair-paint')
    taps(game, 'B')
    expected.verify(game, 'back at hotel')
    code = gx.password(game)
    gx.check(gx.ALPHABET.index(code[0]) >> 1 == 4, 'expected a V4 save')
    taps(game, 'B')
    gx.check(game.screen() == title, 'garage did not return to title')
    return code, data, blue


def sell(game, title, code, saved, blue):
    gx.enter(game, code, typo=True)
    gx.same_campaign(saved, gx.campaign(game), 'cold restore with changed car')
    taps(game, 'DADADAAA')  # Handel, Marc, sell, accept
    data = gx.campaign(game)
    gx.check(struct.unpack_from('>I', data, 512)[0] == 515, 'Marc should pay £437')
    gx.check(struct.unpack_from('>H', data, 724)[0] == 1244, '97 + 11 sale minutes')
    stock, owned = (struct.unpack_from('>I', data, offset)[0] for offset in (266, 274))
    gx.check(stock & (1 << 14) and not owned, 'Fiat did not return to stock')
    taps(game, 'A')
    game.tap(*(['down'] * bin(stock & ((1 << 14) - 1)).count('1')), wait=16)
    catalog = game.screen()
    taps(game, 'S')
    panel = Panel(title)
    panel.capture(game, 'repainted Fiat')
    panel.text(244, 166, '$550', panel.gold, 6)
    # Compare only the opaque overlay. Backdrops differ between locations.
    changed = 0
    for i, (a, b) in enumerate(zip(catalog[:len(blue)], game.screen()[:len(blue)])):
        if a != b:
            gx.check(b == blue[i], 'changed paint after restore')
            changed += 1
    gx.check(changed > 1000, 'missing car after sale')
    taps(game, 'A')
    panel.capture(game, 'Fiat condition')
    for i, value in enumerate(('83', '73', '93', '83', '61')):
        panel.text(256, 166+9*i, value, panel.gold, 6)
    taps(game, 'B')
    gx.same_campaign(data, gx.campaign(game), 'Start preview')
    gx.check(game.screen() == catalog, 'Fiat remained on screen')
    taps(game, 'ADAADABB')  # cannot afford the £550 asking price
    after = gx.campaign(game)
    gx.check(after[262:280] == data[262:280] and after[512:516] == data[512:516],
             'unaffordable repurchase changed funds or stock')
    gx.check(struct.unpack_from('>H', after, 724)[0] == 1260, '7 + 9 purchase minutes')
    gx.check(game.screen() == title, 'sale did not return to title')
    print(f'{game.hz} Hz: cold restore {len(code)} characters, £32 service, £437 sale, £550 preview')


if __name__ == '__main__':
    from blastem import KIOSK_PASSWORD
    for hz in (60, 50):
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            result = repair(game, title, KIOSK_PASSWORD)
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            sell(game, title, *result)
