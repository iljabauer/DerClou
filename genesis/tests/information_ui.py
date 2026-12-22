"""Verify campaign information on the three-button controller in GX and BlastEm."""

import struct

import cartridge as gx
from longplay import taps
from password_ui import Panel, read_ilbm


def inset(panel, sheet, left, top):
    # Compare visible pixels with the original 62x67 PICT.LST crop. The
    # palette is reduced, so several indices may share a display color.
    rows = read_ilbm(sheet, indexed=True)
    colors = {}
    for y, row in enumerate(rows[top:top+67], 34):
        for x, index in enumerate(row[left:left+62], 129):
            if index:
                pixel = panel.pixels[y*320+x]
                gx.check(colors.setdefault(index, pixel) == pixel,
                         f'{panel.label}: inset differs at {x},{y}')
    gx.check(len(set(colors.values())) >= 5, f'{panel.label}: missing inset colors')


def baker_street(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'D2ASADAD3A', wait=25)
    # Baker Street: ten poses in a 40x35 rectangle. Sampling the live
    # display also catches a stopped VBlank clock or a stale plane.
    frames = set()
    outside = None
    for _ in range(45):
        image = game.screen()
        width = game.pixel_size
        frames.add(image)
        rest = bytearray(image)
        for y in range(80, 115):
            rest[(y*320+131)*width:(y*320+171)*width] = bytes(40*width)
        if outside is None:
            outside = rest
        gx.check(rest == outside, 'animation overwrote the street or panel')
        game.frames(9)
    gx.check(len(frames) == 10, f'Baker Street: expected ten poses, got {len(frames)}')
    taps(game, 'BB')
    gx.check(game.screen() == title, 'Baker Street did not return to title')
    print(f'{game.hz} Hz: all ten Baker Street poses confined to the source rectangle', flush=True)


def waiting(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'D2ASD')  # London besuchen → hotel room, second exit
    before = bytearray(gx.campaign(game))
    # Hold through the cap and Matt's warning. Releasing C must not
    # dismiss the dialogue, enter the selected door or start another hour.
    game.frames(20 * game.hz, 'c')
    game.frames(10)
    panel = Panel(title)
    panel.capture(game, '16 hours at the hotel')
    panel.text(80, 160, 'Wenn ich hier noch weiter herumstehe,', panel.paper, 6)
    panel.text(80, 171, 'wachse ich früher oder später an.', panel.paper, 6)
    struct.pack_into('>IH', before, 720, 712898, 412)
    gx.check(gx.campaign(game) == before, 'waiting should advance only the clock')
    taps(game, 'AB')
    code = gx.password(game)
    taps(game, 'B')
    gx.check(game.screen() == title, 'waiting did not return to title')
    gx.enter(game, code)
    gx.check(gx.campaign(game) == before, 'overnight wait lost on restore')
    taps(game, 'B')
    gx.check(game.screen() == title, 'restored wait did not return to title')
    print(f'{game.hz} Hz: 16-hour wait, warning and 06:52 restore {code}', flush=True)
    return code


def shop(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'DAA')  # hotel → trade → Mary, first stocked tool is the lock pick
    before = gx.campaign(game)

    def menu():
        return game.screen()[-320*80*game.pixel_size:]

    catalog = menu()
    taps(game, 'S')
    first = menu()
    mary = gx.portrait(game, game.screen())
    panel = Panel(title)
    panel.capture(game, 'Dietrich')
    panel.text(80, 155, 'Ein Dietrich ist im Prinzip nichts', panel.paper, 6)
    taps(game, 'A')
    gx.check(menu() != first and gx.portrait(game, game.screen()) == mary, 'second explanation page')
    taps(game, 'B')
    gx.check(menu() == first, 'B did not return to first explanation page')
    taps(game, 'B')
    gx.check(menu() == catalog and gx.campaign(game) == before, 'reading changed the shop')
    taps(game, 'SAA', wait=25)
    panel.capture(game, 'lock pick skill')
    inset(panel, 'TOOLS2', 0, 0)
    panel.text(184, 198, 'Schlösser', panel.paper, 6)
    panel.text(250, 198, '100', panel.gold, 6)
    taps(game, 'R', wait=25)
    panel.capture(game, 'lock pick times')
    inset(panel, 'TOOLS2', 0, 0)
    panel.text(52, 184, 'Mauertor', panel.paper, 6)
    panel.text(238, 184, '00:20', panel.gold, 6)
    taps(game, 'A')
    gx.check(menu() == catalog and gx.campaign(game) == before, 'preview changed the shop')
    taps(game, 'DS')
    panel.capture(game, 'Hammer')
    panel.text(80, 160, 'Hierbei handelt es sich um ein', panel.paper, 6)
    taps(game, 'BA')
    gx.check(struct.unpack_from('>I', gx.campaign(game), 512)[0] == 127, 'wrong purchase after reading')
    taps(game, 'BDA')  # Marc's stock
    before, catalog = gx.campaign(game), menu()
    taps(game, 'S')
    panel.capture(game, 'Jeep specifications')
    panel.text(52, 157, 'Jeep 1940', panel.gold, 6)
    panel.text(238, 166, '$1010', panel.gold, 6)
    taps(game, 'A')
    panel.capture(game, 'Jeep condition')
    panel.text(52, 193, 'Motor', panel.paper, 6)
    panel.text(256, 193, '90', panel.gold, 6)
    taps(game, 'B')
    gx.check(menu() == catalog and gx.campaign(game) == before, 'inspection changed car stock or cost time')
    taps(game, 'BBB')
    gx.check(game.screen() == title, 'car shop did not return to title')
    print(f'{game.hz} Hz: Mary, lock pick requirements, hammer purchase and Marc’s Jeep OK', flush=True)


def building_record(game, title, knowledge, strike):
    street = game.screen()[-320*65*game.pixel_size:]  # exclude clock and street animation
    taps(game, 'LU2AA', wait=25)
    panel = Panel(title)
    panel.capture(game, 'Tante Emma')
    panel.text(52, 157, 'Tante Emma Laden', panel.gold, 6)
    for row, value in enumerate((knowledge, strike, 700)):
        text = str(value)
        panel.text(268-6*len(text), 166+9*row, text, panel.gold, 6)
    taps(game, 'RLB3', wait=25)
    gx.check(game.screen().endswith(street), 'building record lost the street selection')


def london(game, saved, title):
    gx.enter(game, saved)
    panel = Panel(title)
    before = bytearray(gx.campaign(game))
    taps(game, 'U2AA', wait=25)  # hotel → Information → Allgemeines
    panel.capture(game, 'Matt')
    inset(panel, 'FACES1', 0, 67)
    panel.text(52, 157, 'Matt Stuvysunt', panel.gold, 6)
    for row, value in enumerate(('$129', '$190', '$117', '62%', '1'), 1):
        panel.text(268-6*len(value), 157+9*row, value, panel.gold, 6)
    taps(game, 'BD2AA', wait=25)
    panel.capture(game, 'Briggs without a file')
    inset(panel, 'FACES1', 62, 0)
    panel.text(52, 169, 'Herbert Briggs', panel.gold, 6)
    panel.text(52, 185, 'Mehr weiss ich noch nicht.', panel.paper, 6)
    taps(game, 'BU2AR', wait=25)
    panel.capture(game, 'Justin with a file')
    inset(panel, 'FACES3', 124, 67)
    panel.text(52, 169, 'Justin White', panel.gold, 6)
    panel.text(52, 185, 'Autos', panel.paper, 6)
    panel.text(250, 185, '110', panel.gold, 6)
    taps(game, 'B2DADAA', wait=25)  # owned tools → crowbar → first page of targets
    panel.capture(game, 'Brecheisen')
    inset(panel, 'TOOLS2', 62, 67)
    panel.text(52, 156, 'Brecheisen', panel.gold, 6)
    for row, name, duration in ((4, 'Holztür', '00:15'), (5, 'Kasse', '00:10')):
        panel.text(52, 156 + row*8, name, panel.paper, 6)
        panel.text(238, 156 + row*8, duration, panel.gold, 6)
    taps(game, 'L2', wait=25)
    panel.capture(game, 'last crowbar target')
    inset(panel, 'TOOLS2', 62, 67)
    panel.text(52, 198, 'Holzkiste', panel.paper, 6)
    taps(game, 'B3', wait=25)
    struct.pack_into('>H', before, 724, 893)
    gx.check(gx.campaign(game) == before, 'information must charge exactly one minute')
    taps(game, 'UASADAD4AUAB', wait=25)  # street survey
    building_record(game, title, 128, 5)
    taps(game, 'BB', wait=25)
    gx.check(struct.unpack_from('>H', gx.campaign(game), 724)[0] == 992, 'street information charge')
    gx.check(game.screen() == title, 'information route did not return to title')
    print(f'{game.hz} Hz: hotel balance, contact privacy, abilities and street information OK', flush=True)
