"""Verify campaign information on the six-button controller in GX and BlastEm."""

from copy import copy
import re
import struct
import sys

import cartridge as gx
from longplay import taps
from password_ui import Panel, read_ilbm

sys.path.insert(0, str(gx.TESTS.parents[1] / 'tools/genesis'))
try:
    from convert_cars import sheet as car_sheet
finally:
    sys.path.pop(0)


class CampaignClock:
    """Predict AddVTime effects from the pre-action save and converted Profi tables."""

    def __init__(self, game):
        table = (gx.BUILD / 'project/inc/residents_data.h').read_text('ascii')

        def values(name):
            body = table.split(name + '[] = {', 1)[1].split('};', 1)[0]
            return list(map(int, re.findall(r'\d+', body)))

        self.first, self.likes = values('firstPlace'), values('likes')
        self.data = bytearray(gx.campaign(game))
        self.day, self.minute = struct.unpack_from('>IH', self.data, 720)
        self.rng, = struct.unpack_from('>I', self.data, 886)
        # Keep oldest first so a move is a remove followed by an append.
        pairs = values('places')
        person = pairs[::2]  # (person, location) pairs indexed by token
        self.tokens = {pair: i for i, pair in enumerate(zip(person, pairs[1::2]))}
        self.places = {person[t]: t for t in reversed(self.data[890:947]) if t}
        self.residents = int.from_bytes(self.data[851:859], 'little')  # low bit first

    def place(self, person, location):
        index = person - 9801  # MARKET_MATT
        self.places.pop(index, None)
        self.places[index] = self.tokens[index, location]

    def draw(self, limit):
        self.rng ^= (self.rng << 13) & 0xffffffff
        self.rng ^= self.rng >> 17
        self.rng ^= (self.rng << 5) & 0xffffffff
        return (self.rng >> 16) * limit >> 16

    def advance(self, minutes):
        days, self.minute = divmod(self.minute + minutes, 1440)
        self.day += days
        time = self.minute
        for _ in range(2):
            person = 1 + self.draw(57)
            if self.likes[person] and self.residents & (1 << person):
                # tcMovePersons reuses the scaled time on the second draw.
                time = time * self.likes[person] // 1441
                self.places.pop(person, None)
                self.places[person] = self.first[person] + time

    def verify(self, game, label):
        struct.pack_into('>IH', self.data, 720, self.day, self.minute)
        struct.pack_into('>I', self.data, 886, self.rng)
        self.data[890:947] = bytes(reversed(self.places.values())).ljust(57, b'\0')
        gx.same_campaign(self.data, gx.campaign(game), label)


def home_from_emma(game, taxi):
    """From the facade, select the taxi, ride to Holland and walk to the room."""
    expected = CampaignClock(game)
    # Each departure records the scene. None of the four arrivals interrupts:
    # after Dan's greeting narrativeInterrupt tests all 52 story scenes.
    for scene, minutes in ((11, 5), (6, 20), (53, 8), (50, 3)):
        visits, = struct.unpack_from('>H', expected.data, 2 * scene)
        struct.pack_into('>H', expected.data, 2 * scene, visits + 1)
        expected.advance(minutes)
        for _ in range(52):
            expected.draw(255)
        # residentsMenu puts each host first on arrival, independent of the rolls.
        if scene == 6:
            expected.place(9814, 0)  # Maloya on Holland Street
        elif scene == 53:
            expected.place(9844, 48)  # hotel reception
    taps(game, taxi + 'R2UAAAB', wait=20)
    expected.verify(game, 'Tante Emma → taxi → Holland → hotel')


def vehicle(panel, parking, name, x, y):
    # Check every pixel against the transparency mask, including the
    # background above the car. The lot itself has no animation.
    rows = car_sheet(name)
    colors = {}
    for pos, background in enumerate(parking):
        py, px = divmod(pos, 320)
        pixel = panel.pixels[pos]
        index = 0
        if 0 <= py-y < len(rows) and 0 <= px-x < len(rows[0]):
            index = rows[py-y][px-x]
        expected = colors.setdefault(index, pixel) if index else background
        gx.check(expected == pixel, f'{name}: incorrect overlay at {px},{py}')
    gx.check(len(set(colors.values())) >= 5, f'{name}: missing car colors')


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
    taps(game, 'DAADA4D3A', wait=25)
    # Baker Street: ten poses in a 40x35 rectangle. Sampling the live
    # display also catches a stopped VBlank clock or a stale plane.
    before = gx.campaign(game)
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
    gx.same_campaign(before, gx.campaign(game), 'Baker Street animation')
    taps(game, 'DAR2UAAABB', wait=20)
    gx.check(struct.unpack_from('>H', gx.campaign(game), 724)[0] == 994, 'Baker Street return')
    gx.check(game.screen() == title, 'Baker Street did not return to title')
    print(f'{game.hz} Hz: all ten Baker Street poses confined to the source rectangle', flush=True)


def waiting(game, saved, title, *, cold_restore=False):
    gx.enter(game, saved)
    expected = CampaignClock(game)
    taps(game, 'DAD')  # London erkunden → hotel room, second exit
    # Hold through the cap and Matt's warning. Releasing C must not
    # dismiss the dialogue, enter the selected door or start another hour.
    game.frames(20 * game.hz, 'c')
    game.frames(10)
    panel = Panel(title)
    panel.capture(game, '16 hours at the hotel')
    panel.text(80, 160, 'Wenn ich hier noch weiter herumstehe,', panel.paper, 6)
    panel.text(80, 171, 'wachse ich früher oder später an.', panel.paper, 6)
    for _ in range(16):
        expected.advance(60)
    gx.check((expected.day, expected.minute, expected.rng) == (712898, 421, 0x8123c71b),
             'unexpected overnight route')
    expected.verify(game, '16 hourly waits')
    taps(game, 'AB')
    code = gx.password(game)
    taps(game, 'B')
    gx.check(game.screen() == title, 'waiting did not return to title')
    if cold_restore:
        # BlastEm enters this code in a fresh process to stay below 4000 frames.
        expected.verify(game, 'overnight wait before cold restore')
        return code
    gx.enter(game, code)
    expected.verify(game, 'overnight wait restore')
    taps(game, 'B')
    gx.check(game.screen() == title, 'restored wait did not return to title')
    print(f'{game.hz} Hz: 16-hour wait, warning and 07:01 restore {code}', flush=True)
    return code


def shop(game, saved, title):
    gx.enter(game, saved)
    taps(game, 'DAADA4RD2AD2ADA', wait=20)  # Watling → Mary → Handel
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
    gx.same_campaign(before, gx.campaign(game), 'hammer preview')
    taps(game, 'BA')
    gx.check(struct.unpack_from('>I', gx.campaign(game), 512)[0] == 108, 'wrong purchase after reading')
    taps(game, 'ABUA', wait=20)  # acknowledge Mary, close Handel, leave the shop
    taps(game, 'DAUAUAUAA', wait=20)  # taxi one up from Watling → Cars & Vans → parking → buy
    before, catalog = gx.campaign(game), menu()
    panel.capture(game, 'parking lot')
    parking = panel.pixels[:320*144]
    taps(game, 'S')
    panel.capture(game, 'Jeep specifications')
    vehicle(panel, parking, 'JEEP', 88, 52)
    panel.text(52, 157, 'Jeep 1940', panel.gold, 6)
    panel.text(238, 166, '$1010', panel.gold, 6)
    taps(game, 'A')
    panel.capture(game, 'Jeep condition')
    vehicle(panel, parking, 'JEEP', 88, 52)
    panel.text(52, 193, 'Motor', panel.paper, 6)
    panel.text(256, 193, '90', panel.gold, 6)
    taps(game, 'B')
    gx.check(menu() == catalog and gx.campaign(game) == before, 'inspection changed car stock or cost time')
    gx.check(game.screen().startswith(parking.tobytes()), 'Jeep remained over the parking lot')
    taps(game, 'US')  # last car: the largest of the Profi overlays
    panel.capture(game, 'Fiat truck')
    panel.text(52, 157, 'Fiat 634 N 1936', panel.gold, 6)
    vehicle(panel, parking, 'FIAT.CAR', 39, 10)
    taps(game, 'AB')
    gx.check(game.screen().startswith(parking.tobytes()), 'truck remained over the parking lot')
    # A two-frame tap as soon as the detail panel appears must survive
    # the remaining VBlanks used to load the truck.
    stock = game.screen()
    for key, delay in (('b', 0), ('start', 5)):
        game.frames(2, 'start')
        for _ in range(20):
            if game.screen() != stock:
                break
        else:
            raise RuntimeError('truck details never appeared')
        game.frames(delay)
        game.tap(key, wait=25)
        if key == 'start':
            panel.capture(game, 'truck condition after second Start')
            panel.text(52, 193, 'Motor', panel.paper, 6)
            game.tap('b', wait=25)
        gx.check(game.screen() == stock, 'B lost while loading the truck')
    gx.check(gx.campaign(game) == before, 'truck preview changed the campaign')
    taps(game, 'BDADARUAAABB', wait=20)  # leave stock, Cars & Vans, taxi to Holland, hotel
    gx.check(struct.unpack_from('>H', gx.campaign(game), 724)[0] == 1064, 'parking lot return')
    gx.check(game.screen() == title, 'car shop did not return to title')
    print(f'{game.hz} Hz: Mary, lock pick requirements, hammer purchase, Jeep and truck OK', flush=True)


def building_record(game, title, knowledge, strike):
    expected = CampaignClock(game)
    street = game.screen()[-320*65*game.pixel_size:]  # exclude clock and street animation
    taps(game, 'LU2AA', wait=25)
    panel = Panel(title)
    expected.advance(1)
    preview = copy(expected)
    estimates = []
    for i in range(2):
        if i:
            taps(game, 'BA', wait=25)  # reopen the same record
        # SDL's signed division truncates toward zero.
        percent = int(((255 - knowledge) // 3) * (preview.draw(255) - 128) / 127)
        estimate = min(1000, 630 + int(630 * percent / 100))
        estimates.append(estimate)
        for scroll in ('', 'RL'):
            if scroll:
                taps(game, scroll, wait=25)
            panel.capture(game, 'Tante Emma')
            panel.text(52, 157, 'Tante Emma Laden', panel.gold, 6)
            panel.text(52, 193, 'Geschätzter Wert', panel.paper, 6)
            for row, value in enumerate((knowledge, strike, 700, f'${estimate}')):
                text = str(value)
                panel.text(268-6*len(text), 166+9*row, text, panel.gold, 6)
            expected.verify(game, 'building preview changed campaign')
    if knowledge == 128:
        gx.check(estimates[0] != estimates[1], 'expected two different estimates')
    else:
        gx.check(estimates == [630, 630], 'uncertain estimate with full knowledge')
    taps(game, 'B3', wait=25)
    expected.verify(game, 'street information one-minute charge')
    gx.check(game.screen().endswith(street), 'building record lost the street selection')
    print(f'{game.hz} Hz: Tante Emma at {knowledge}/255: {estimates}', flush=True)


def london(game, saved, title):
    gx.enter(game, saved)
    panel = Panel(title)
    expected = CampaignClock(game)
    taps(game, 'U2AA', wait=25)  # hotel → Information → Allgemeines
    expected.advance(1)
    gx.check(expected.minute == 902, 'wrong start time for hotel information')
    expected.verify(game, 'hotel information one-minute charge')
    panel.capture(game, 'Matt')
    inset(panel, 'FACES1', 0, 67)
    panel.text(52, 157, 'Matt Stuvysunt', panel.gold, 6)
    for row, value in enumerate(('$110', '$159', '$98', '62%', '1'), 1):
        panel.text(268-6*len(value), 157+9*row, value, panel.gold, 6)
    taps(game, 'BD2AA', wait=25)
    panel.capture(game, 'Briggs without a file')
    inset(panel, 'FACES1', 62, 0)
    panel.text(52, 156, 'Herbert Briggs', panel.gold, 6)
    panel.text(40, 164, 'Briggs wirkt recht gemütlich. Er', panel.paper, 6)
    panel.text(40, 204, 'Geschäft geht.', panel.paper, 6)
    taps(game, 'BU2AR', wait=25)
    panel.capture(game, 'Justin with a file')
    inset(panel, 'FACES3', 124, 67)
    panel.text(52, 169, 'Justin White', panel.gold, 6)
    panel.text(52, 185, 'Autos', panel.paper, 6)
    panel.text(250, 185, '110', panel.gold, 6)
    taps(game, 'R', wait=25)
    panel.capture(game, 'Justin: occupation')
    panel.text(142, 166, 'Hausfrau', panel.gold, 6)
    panel.text(142, 175, 'Weiblich', panel.gold, 6)
    taps(game, 'R', wait=25)
    panel.capture(game, 'Justin: nerves')
    panel.text(52, 188, 'Nerven', panel.paper, 6)
    panel.text(250, 188, '155', panel.gold, 6)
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
    expected.verify(game, 'browsing hotel information')
    taps(game, 'UAADA4D4AUAB', wait=25)  # first taxi and street survey
    building_record(game, title, 128, 5)
    gx.check(struct.unpack_from('>H', gx.campaign(game), 724)[0] == 1011, 'street information charge')
    home_from_emma(game, 'U2A')
    taps(game, 'B', wait=25)
    gx.check(game.screen() == title, 'information route did not return to title')
    print(f'{game.hz} Hz: hotel balance, contact privacy, abilities and street information OK', flush=True)
