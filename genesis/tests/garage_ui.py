"""Service the kiosk Fiat, restore it cold, sell it and inspect Marc's stock."""

import struct

import cartridge as gx
from information_ui import CampaignClock, Panel
from longplay import console, taps


FIAT = 947 + 14 * 5


def home(game, before, day, minute, rng):
    # From Werkstatt or Handel, wrap to the street exit. The taxi still
    # points at Cars & Vans. Select Holland, then the lobby and the room.
    taps(game, 'DA' 'DA' 'RUA' 'AAB')
    state = CampaignClock(game)
    gx.check((state.day, state.minute, state.rng) == (day, minute, rng),
             f'garage return: {state.day}, {state.minute}, RNG {state.rng:#x}')
    data = state.data
    gx.check(data[262:280] == before[262:280] and data[512:516] == before[512:516]
             and data[FIAT:FIAT+5] == before[FIAT:FIAT+5], 'travel changed funds, stock or Fiat')
    return data


def repair(game, title, code):
    gx.enter(game, code)
    taps(game, 'DA' 'ADA4' 'RDA' 'D2A' 'UA')  # Dan's first ride, Cars & Vans, Werkstatt
    expected = CampaignClock(game)
    gx.check(expected.minute == 954 and expected.rng == 0x844f01b8, 'garage at 15:54')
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
    painting = game.screen()[:size]
    taps(game, 'A')
    blue = game.screen()[:size]  # compare the entire vehicle after the pose clears
    gx.check(painting != blue, 'missing paint service picture')
    gx.check(blue != original, 'missing repaint')
    taps(game, 'B')
    expected.advance(137)
    expected.advance(9)
    data[FIAT+4] = 8
    struct.pack_into('>I', data, 512, 78)
    expected.verify(game, 'service exit')
    gx.check(data[FIAT:FIAT+5] == bytes([83, 83, 73, 93, 8]), 'Profi repair-paint')
    taps(game, 'B')
    expected.verify(game, 'B stays in the garage')
    data = home(game, data, 712897, 1189, 0x1ce8e3a9)  # 18:56 + 17 + 5 + 20 + 8 + 3
    code = gx.password(game)
    # B6 has no recorded meeting order. Only Dan's free taxi ride adds a
    # new contact before we get home with the repaired car.
    gx.check(gx.ALPHABET.index(code[0]) >> 1 == 7 and data[1280:] == bytes([20]) + bytes(56),
             'expected V7 with Dan Stanford as the first new contact')
    taps(game, 'B')
    gx.check(game.screen() == title, 'garage did not return to title')
    return code, data, blue


def sell(game, title, code, saved, blue):
    gx.enter(game, code, typo=True)
    gx.same_campaign(saved, gx.campaign(game), 'cold restore with changed car')
    # Parking closes at 19:00. Wait in the room until 07:49 tomorrow.
    taps(game, 'DA' 'C12' 'ADA' 'RDA' 'UA' 'UA')  # second taxi, parking, Handel
    lot = CampaignClock(game)
    gx.check((lot.day, lot.minute, lot.rng) == (712898, 512, 0x60616be4), 'parking at 08:32')
    taps(game, 'DAAA')  # sell, accept
    data = gx.campaign(game)
    gx.check(struct.unpack_from('>I', data, 512)[0] == 515, 'Marc should pay £437')
    gx.check(struct.unpack_from('>H', data, 724)[0] == lot.minute + 97 + 11, 'sale minutes')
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
    taps(game, 'ADAADA')  # cannot afford the £550 asking price
    after = gx.campaign(game)
    gx.check(after[262:280] == data[262:280] and after[512:516] == data[512:516],
             'unaffordable repurchase changed funds or stock')
    gx.check(struct.unpack_from('>H', after, 724)[0] == 636, '7 + 9 purchase minutes')
    home(game, after, 712898, 685, 0x2d29e699)  # 10:36 + 13 + 5 + 20 + 8 + 3
    taps(game, 'B')
    gx.check(game.screen() == title, 'sale did not return to title')
    print(f'{game.hz} Hz: £32 service, 19:49 cold restore ({len(code)} characters), '
          '08:32 parking, £437 sale, £550 preview, home 11:25')


if __name__ == '__main__':
    from blastem import KIOSK_PASSWORD
    for hz in (60, 50):
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            result = repair(game, title, KIOSK_PASSWORD)
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            sell(game, title, *result)
