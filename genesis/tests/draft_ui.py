"""Exercise the one session draft via real six-button input in Genesis Plus GX."""
import argparse
import struct
from unittest.mock import patch

import cartridge as gx
import longplay
from cartridge import check
from longplay import taps
from profile_rom import HEAP_END, STACK, Profiler, layout

# B8 Victoria -> Justin by phone -> two street visits to Tante Emma.
EMMA = ('GJAGV6FBVKFAKAAPN2VAJAAAAAABMB6AALWAFAAAEAAAAACAAAACQFNHVFSDPRSC'
        'WYBKF2AS99BKM2S372FYTPBFXLFAE6TZTAFQ6PW34NY5MXLNPDXXA5KKVD4KHB6DV')
# organize.c:fullCrew, synthetic four-seat Morris with two eligible drivers.
FOUR = ('GAFU2588CFABAAESEVEVMN6FKX2SAAZAAUNSB44ADAMSE5QC2TBV5S5F2E7JKPK8'
        'UFHA7LMF3WQU4YVS8APF')


def editor(game):
    """68000 Editor: building, four 18-byte actors, used, count, byte pool."""
    if 'editor' not in game.symbols:
        for line in gx.SYMBOLS.read_text().splitlines():
            fields = line.split()
            if len(fields) == 3 and fields[2].split('.')[0] == 'editor':
                game.symbols['editor'] = int(fields[0], 16) & 65535
    header = gx.ram_bytes(game, 'editor', 79)
    used, count = struct.unpack_from('>HB', header, 76)
    check(used <= 8064 and count <= 4, 'invalid editor header')
    roster = tuple(struct.unpack_from('>I', header, 8 + i*18)[0] for i in range(count))
    return roster, gx.ram_bytes(game, 'editor', 79 + used)[79:]


class Monitor(Profiler):
    def frames(self, count, button=None):
        if not hasattr(self, 'samples'):
            self.symbols.update(layout(gx.ROM, gx.SYMBOLS))
            self.stack = memoryview(self.ram).cast('B')[-STACK:]
            check(not any(self.stack), 'expected a cold core')
            self.high_water = 0
            self.heap_ready = False
            self.samples = []
        super().frames(count, button)

    def report(self):
        peak, stack, dma, entries = map(max, zip(*self.samples))
        check(self.heap_ready and stack < STACK, 'heap/stack reservation')
        print(f'{self.hz} Hz: {len(self.samples)} frames, minimum free heap '
              f'{HEAP_END - self.symbols["_bend"] - peak}, stack estimate {stack}, '
              f'queued DMA {dma} units / {entries} entries')


def four(hz):
    from kiosk_ui import Kiosk, hud_font

    roster = (9801, 9814, 9840, 9845)
    wait = bytes([2, 0, 3])
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, FOUR)
        taps(game, 'A2DADADAADAAS')  # Justin drives, Frank and Richard help
        plan = Kiosk(game, game.symbols['world'], hud_font(gx.ROM, gx.SYMBOLS))
        check(editor(game) == (roster, b''), 'initial four-seat roster')
        before = gx.campaign(game)
        for name in ('Matt Stuvysunt', 'Frank Maloya', 'Justin White', 'Richard Doil'):
            plan.text(11, 0, name)
            plan.wait(3)
            if name != 'Richard Doil':
                plan.route('CA', 0)
        taps(game, 'CX')
        check(editor(game) == (roster, wait * 4), 'four saved tracks')
        gx.same_campaign(before, gx.campaign(game), 'four-seat draft exit')
        selected = gx.password(game)
        taps(game, 'B')
        check(game.screen() == title, 'four-seat title')
        gx.enter(game, selected)
        taps(game, 'A2S')  # ambiguous driver in the password; session restores Justin
        plan.expect(3)
        plan.text(11, 0, 'Richard Doil')
        check(editor(game) == (roster, wait * 4), 'lost four-seat tracks')
        for name in ('Matt Stuvysunt', 'Frank Maloya', 'Justin White'):
            plan.route('CA', 3)
            plan.text(11, 0, name)
            plan.route('B', 0)
        taps(game, 'B')  # leave on Justin's empty track
        check(gx.password(game) == selected, 'actions entered the opening password')
        taps(game, 'A2S')
        plan.expect(0)
        plan.text(11, 0, 'Justin White')
        check(editor(game) == (roster, wait), 'fourth track lost')
        plan.route('S', 0)
        plan.text(1, 3, 'Leere Spur')
        plan.route('A', 0)
        plan.text(11, 0, 'Richard Doil')
        plan.text(20, 2, 'Dauer 3')
        plan.route('Z', 3)
        plan.route('B', 0)
        plan.text(11, 0, 'Justin White')
        check(editor(game) == (roster, wait), 'review changed fourth track')
        plan.escape(4, [(44, 174), (64, 174), (84, 174), (104, 174)], loot=0)
        for slot in range(4):
            plan.totals(slot, 0, 3 if slot == 3 else 0, 0)
        game.report()
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        gx.enter(game, selected)
        taps(game, 'A2S')
        check(editor(game) == ((), b''), 'cold checkpoint guessed an ambiguous driver')
        taps(game, 'ADADAADAAS')  # Start put the cursor on the missing driver
        check(editor(game) == (roster, b'') and game.ticks() == 0, 'cold four-seat restore')
        print(f'{hz} Hz: four kiosk tracks, driver on track 3, fourth alone at escape, cold re-selection OK')


@patch.object(gx, 'Console', Monitor)
def run(hz):
    from password_ui import V2_LATE

    four(hz)
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, EMMA)
        before = gx.campaign(game)
        taps(game, 'A6S')  # choose the Fiat and Justin
        check(editor(game) == ((9801, 9840), b''), 'initial roster')
        taps(game, 'R3CACDACX')
        both = editor(game)
        check(both[1] == bytes([1, 0, 3, 2, 2, 0, 3]), 'Matt and Justin streams')
        gx.same_campaign(before, gx.campaign(game), 'leaving the planner')
        check(gx.password(game) == EMMA, 'draft changed password')
        taps(game, 'B')
        check(game.screen() == title, 'return to title')
        gx.enter(game, V2_LATE)
        taps(game, 'A')
        check('ersetzen?' in game.hud_text(2, 1, 38), 'missing replacement confirmation')
        taps(game, 'B')
        check(editor(game) == both, 'cancelled replacement wrote tracks')
        taps(game, 'B')
        gx.enter(game, EMMA)
        taps(game, 'AAS')  # previous car and driver, no re-selection
        check(editor(game) == both and game.ticks() == 3 and
              'Justin' in game.hud_text(0, 11, 17), 'wrong resumed selection')
        taps(game, 'CDZURA')  # append seven ticks to Justin
        edited = editor(game)
        check(edited[1] == both[1] + bytes([2, 0, 7]), 'fine wait changed previous draft')
        taps(game, 'SY')
        check(game.ticks() == 3 and 'Dauer 7' in game.hud_text(2, 1, 38), 'second wait missing')
        taps(game, 'AZ')
        check(game.ticks() == 3 and 'Spurende' in game.hud_text(3, 1, 38), 'Matt timeline')
        taps(game, 'B')
        check(game.ticks() == 10 and editor(game) == edited and
              'Justin' in game.hud_text(0, 11, 17), 'review changed editor')
        taps(game, 'CXAAS')
        check(editor(game) == edited and game.ticks() == 10, 'resumed wait')
        taps(game, 'B')
        check(editor(game) == both, 'undo adjusted wait')
        taps(game, 'CY')
        check('verwerfen?' in game.hud_text(2, 1, 38), 'missing discard confirmation')
        taps(game, 'BX')
        check(editor(game) == both, 'cancelled discard wrote tracks')
        taps(game, 'AASCYA')
        taps(game, 'A6S')
        check(editor(game)[1] == b'' and game.ticks() == 0, 'confirmed discard failed')
        # Alternate steps so every input needs a new four-byte GO record.
        for _ in range(1008):
            game.tap('right', 'left', wait=6)
        expected = bytes([1, 0, 1, 2, 1, 0, 1, 1]) * 1008
        check(editor(game)[1] == expected, f'full track: {len(editor(game)[1])} bytes')
        taps(game, 'R')
        check('Plan voll' in game.hud_text(2, 1, 38), 'overflow not refused')
        taps(game, 'CX')
        check(gx.password(game) == EMMA, 'full editor entered password')
        taps(game, 'AAS')
        for _ in range(160):
            if game.ticks() == 2016:
                break
            game.frames(8)
        check(game.ticks() == 2016 and editor(game)[1] == expected, 'full resume')
        game.frames(20)
        taps(game, 'SZ')
        for _ in range(160):
            if game.ticks() == 2016:
                break
            game.frames(8)
        game.frames(20)
        check(game.ticks() == 2016 and editor(game)[1] == expected and
              'Spurende' in game.hud_text(3, 1, 38), 'full timeline')
        taps(game, 'CB')
        for _ in range(160):
            if game.ticks() == 2016:
                break
            game.frames(8)
        check(game.ticks() == 2016 and editor(game)[1] == expected, 'resume editing after review')
        game.frames(20)
        taps(game, 'CXB')
        check(game.screen() == title, 'full draft did not leave for title')
        gx.enter(game, V2_LATE)
        taps(game, 'AA')
        check(len(editor(game)[0]) == 4 and not editor(game)[1], 'confirmed replacement')
        taps(game, 'CDACX')
        check(editor(game)[1] == bytes([2, 0, 3]), 'Tower wait')
        saved = gx.password(game)
        taps(game, 'ASZA')
        check(game.ticks() == 3 and 'Leere Spur' in game.hud_text(3, 1, 38), 'Tower partner')
        taps(game, 'BCX')
        check(game.ticks() == 3 and gx.password(game) == saved, 'Tower draft after review')
        game.report()
    with longplay.console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, _):
        check(editor(game) == ((), b''), 'draft present on cold boot')
        gx.enter(game, saved)
        taps(game, 'A')
        check(len(editor(game)[0]) == 4 and not editor(game)[1] and game.ticks() == 0,
              'password restored a draft')
        print(f'{hz} Hz: resume, cancel, discard, 8064-byte track, replacement and cold restore OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), required=True)
    args = parser.parse_args()
    run(args.hz)
