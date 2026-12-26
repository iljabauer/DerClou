"""C5: exercise the six-button commitment and flight controls on the patched ROM."""
import argparse
import struct

import cartridge as gx
from crown import JOB_RNG, ram
from kiosk_ui import police_memory
from longplay import console, taps, world_offset

# Frank checkpoint with crowbar and Fiat, and a later Tante Emma checkpoint.
code = 'GAEUTLSMKFABAAESESJSPE3E47G4KZK2LVMTAABVGAG3ABWCECDFKF2AKZ6FKCCZTBNJSK7TXRJKLLTJE2T7ESQXFU666HSUZ'
emma = 'GJAHT8X3DEAAAAAEVQWCWEXGZCAFD5JSGM6HL9AEAWU6AJD9SMB998CARSTQUPT29FGVYLUEFMCC2TJ7GRQTTB7AFC'

def run(hz):
    offset = world_offset(gx.SYMBOLS)

    def clock():
        c = gx.campaign(game)
        return (*struct.unpack_from('>IH', c, 720), struct.unpack_from('>I', c, 886)[0])

    def state():
        # GX exposes the live Crew as native 16-bit words: tick, flags and Matt's position.
        hi, lo, _, _, flags = struct.unpack_from('=5H', game.ram, offset + 340)
        return hi * 65536 + lo, flags, *struct.unpack_from('=2H', game.ram, offset + 32)

    def job_rng():
        return struct.unpack('>I', ram(game, offset + JOB_RNG, 4))[0]

    def finish(expected, charge, *, flight=False):
        # Stop on the terminal tick, before 211 (or 213, 215 and 211).
        if flight:
            game.tap('a', wait=7)
        for _ in range(240):
            if game.ticks() >= expected[0]:
                break
            game.frames(1, None if flight else 'b+c')
        assert state() == expected and clock() == charge, (state(), clock())
        gx.wait_for_report(game, 80, emergency=bool(expected[1] & 32))
        assert state() == expected

    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, emma)
        taps(game, 'A6SR19U4AU2SS')
        assert clock() == (712898,986,0xe3eae464)
        taps(game, 'CBCX')
        assert clock() == (712898,1429,0x0b740274)
        print(hz, 'Emma leave after cancelled confirmation:', clock(), flush=True)
        taps(game, 'B')
        assert game.screen() == title
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, code)
        assert clock() == (712878,819,0x25154169)
        taps(game, 'AB')
        assert clock() == (712878,1262,0x93d21a1e)
        taps(game, 'AAB')
        assert clock() == (712879,265,0x8b11efcc)
        taps(game, 'AASR23SS')
        assert clock() == (712879,265,0x8b11efcc) and state() == (0,0,44,174)
        taps(game, 'BBCX')
        assert clock() == (712879,708,0x4ca672f4) and state() == (23,0,90,174)
        taps(game, 'AAS')
        assert state() == (23,0,90,174)
        taps(game, 'SS')
        assert clock() == (712879,708,0x4ca672f4) and state() == (0,0,44,174)
        # Fixed frame waits put the Start edge one tick later on PAL.
        # Hold B during playback, then pause at the same simulation tick.
        game.tap('a', wait=7)
        for _ in range(2*hz):
            if state()[0] >= 5:
                break
            game.frames(1, 'b')
        assert state() == (5,0,54,174)
        taps(game, 'S')
        assert clock() == (712898,501,0xb247cab7)
        tick = state()[0]
        assert tick == 5
        game.frames(hz)
        assert state() == (tick,0,44+2*tick,174)
        finish((tick+1,32,46+2*tick,174), clock(), flight=True)
        assert clock() == (712898,572,0xd9b7b6a6), clock()
        assert gx.campaign(game)[862:866] == bytes([1,0,0,0])
        print(hz, 'three exits, draft resume, commit, B, flight:', clock(), state(), flush=True)
    for later in (False, True):
        for route, expected in [('', (1,0,44,172 if later else 174)),
                                ('R19U4AU2' if later else 'R23U5AU32',
                                 (71,32,82,160) if later else (106,32,90,100)),
                                ('f', (11,32,66,172 if later else 174))]:
            with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
                gx.enter(game, emma if later else code)
                start = clock()
                taps(game, 'A6S' if later else 'AAS')
                if route:
                    taps(game, ('R19U4AU2' if later else 'R23') if route == 'f' else route)
                taps(game, 'SS')
                assert start == clock() and job_rng() == 0
                assert state() == (0,0,44,172 if later else 174), state()
                game.tap('a', wait=7)
                charge = (712917,779,0x0b740274) if later else (712897,612,0x93d21a1e)
                assert clock() == charge and job_rng() == charge[2], (clock(), job_rng())
                if route == 'f':
                    for _ in range(600):
                        if state()[0] >= 10:
                            break
                        game.frames(1, 'b')
                    assert state()[0] == 10, state()
                    paused_rng = job_rng()
                    game.frames(8, 'start')
                    game.frames(30)
                    assert state()[0] == 10 and clock() == charge, (state(), clock())
                    assert paused_rng != charge[2] and job_rng() == paused_rng
                finish(expected, charge, flight=route == 'f')
                print(hz, 'Emma' if later else 'kiosk', route or 'blank', clock(), state(),
                      list(gx.campaign(game)[861:866]), flush=True)
                assert gx.campaign(game)[862:866] == bytes([1+later,int(later),0,0])
                taps(game, 'AB')
                saved = gx.campaign(game)
                password = gx.password(game)
                gx.contact_order(saved, ())  # legacy inputs have no recorded introductions
                assert gx.ALPHABET.index(password[0]) >> 1 == 6, 'missing police memory'
                taps(game, 'B')
                assert game.screen() == title
                gx.enter(game, password)
                gx.same_campaign(saved, gx.campaign(game), 'pending inquiry restore')
                if not later and not route:
                    empty_password, empty_saved = password, saved
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, empty_password)
        gx.same_campaign(empty_saved, gx.campaign(game), 'cold resume after empty kiosk')
        taps(game, 'A6')
        hotel = gx.campaign(game)
        assert hotel[862:866] == bytes([1,1,0,0]) and hotel[877] == hotel[884] == 0
        print(hz, 'cold restore, first milestone, before sailor:', clock(), flush=True)
        gx.password(game)
        taps(game, 'B')
        assert game.screen() == title

    # Repeat the blank commitment from Victoria on the earned V7 route.
    # Neither idle burglar leaves a trail; both learn passively.
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.prepare_kiosk(game)
        gx.checkpoint(game, gx.PREPARED, 'prepared for blank commitment')
        gx.select_kiosk(game)
        taps(game, 'SS')
        game.tap('a', wait=7)
        assert clock() == (712897,656,0x10a75839)
        finish((1,0,44,174), clock())
        taps(game, 'AB')
        before = gx.arrival(game, 713, 0xd038480e, day=712897, money=12)
        assert before[861:866] == bytes([61,1,0,0,0])
        gx.learned(before, (50,30,40,60), 121)
        gx.contact_order(before, gx.KIOSK_ORDER)
        police_memory(before, (9801,9840), (0,0), 15, 90)
        pending = gx.password(game)
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, pending)
        gx.same_campaign(before, gx.campaign(game), 'V7 pending inquiry')
        taps(game, 'ASS')
        after = gx.campaign(game)
        assert after[862:866] == bytes([1,1,0,0]) and not after[877]
        gx.same_campaign(before[1082:], after[1082:], 'skills, police memory and introductions after call')
        print(hz, 'V7 blank commitment, cold resume and call:', clock(), pending, flush=True)
        taps(game, 'B')
        assert game.screen() == title


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), help='default: both regions')
    rate = parser.parse_args().hz
    for hz in ((rate,) if rate else (60, 50)):
        run(hz)
