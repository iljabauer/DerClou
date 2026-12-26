#!/usr/bin/env python3
"""Play crown.c from the job-nine password through the Starford handoff in GX.

Run python3 -B genesis/tests/crown.py --hz 60 and repeat with --hz 50.
Requires the local Genesis Plus GX core, cartridge and matching SGDK symbols.
"""

import argparse
from pathlib import Path
import re
import struct
import sys

import cartridge as gx
from cartridge import check
from longplay import Finale, V1_SOUTHAMPTON, checkpoint, console, world_offset
from observation_ui import CampaignClock, watch_tower

sys.path.insert(0, str(gx.TESTS.parents[1] / 'tools/genesis'))
try:
    from convert_story import layout, sections
finally:
    sys.path.pop(0)


# V1 after job nine, before observing the Tower.
SOUTHAMPTON = 'DSMCAB5GVYBZJCSPSGTFL23BEDCN659999UEQJTEJAGLCJBZCGEYT4A9JUAFEYAWJB9634ZSEM'

# SGDK Job layout. CrewJob.afterAction adds a pointer before the tracks.
JOB_RNG = 792 + 40  # Job.plan + JobPlan.rng
JOB_KILL_SECONDS = 940
JOB_LOOKOUT = 1864
JOB_HEALTH = 1944
JOB_PRACTICE = 1949


def ram(game, address, size):
    # GX exposes work RAM as native-endian words; all addresses here are even.
    data = bytearray(game.ram[address:address + size])
    if sys.byteorder == 'little':
        data[::2], data[1::2] = data[1::2], data[::2]
    return data


def addresses(symbols, name):
    return [int(f[0], 16) for line in symbols.read_text().splitlines()
            if len(f := line.split()) == 3 and f[2].split('.')[0] == name]


def tower_plan(game, world):
    # tcDoneSouthhampton rolls actionTime even for Plan and draft resume.
    # Neither the clock nor any other campaign field should change.
    expected = CampaignClock(game)
    expected.draw(120)
    plan = Finale(game, world, False)
    expected.verify(game, 'Tower Plan')
    return plan


def tower(game, world):
    plan = tower_plan(game, world)
    source = (gx.TESTS / 'crown.c').read_text(encoding='utf-8')
    steps = re.findall(r'\{([012]),\s*(\d+),\s*"([A-Z0-9]+)"\}', source)
    check(len(steps) == 42, 'expected all 42 controller checkpoints from crown.c')
    for slot, tick, route in steps:
        tick = int(tick)
        # Wait duration persists across crew switches. Z opens actions.
        if wait := re.match(r'W(\d+)', route):
            plan.wait(int(wait[1]))
            route = route[wait.end():]
        plan.route(route, tick)
        if tick == 4890:
            actor = ram(game, world + 4, 42)
            action = struct.unpack_from('>BxHIII12xHH', actor)
            check(action == (6, 9, 450163, 9633, 508043, 292, 54),
                  f'expected Matt taking the Crown from its case, got {action}')
        if tick in (862, 5551, 4890, 5603):
            print(f'{game.hz} Hz: Tower slot {slot} tick {tick}', flush=True)
    check(not any(ram(game, world + JOB_RNG, 4)), 'preview started live draws')
    plan.replay(5604, 0, 0, [(104, 232)] * 4 + [(57, 120), (115, 126)])
    rng, = struct.unpack('>I', ram(game, world + JOB_RNG, 4))
    warnings = struct.unpack('>IH', ram(game, world + JOB_LOOKOUT, 6))
    check((rng, warnings) == (0xbc20cf1e, (105, 2)),
          f'unexpected Crown draw sequence: {rng:08x}, deviation/count {warnings}')
    guards = ram(game, world + 4 + 4 * 42, 2 * 42)
    check((guards[40], guards[82]) == (0, 2), 'expected first guard patrolling, second knocked out')


def escape(game, symbols):
    # Multiple functions use static PoliceReports. Identify the Tower report
    # by its duration; a forced story transition alone doesn't guarantee escape.
    reports = [struct.unpack_from('>II4xH8xBB', ram(game, addr & 0xffff, 24))
               for addr in addresses(symbols, 'report') if addr & 0xff0000 == 0xff0000]
    check([r for r in reports if r[0] == 5604 // 3] == [(1868, 0x7fffffff, 0x80, 2, 0)],
          f'expected standard escape without pursuit, got {reports}')


def briefing(game, rom, symbols, paper):
    # Match the visible speech, including the Crown-specific first page and
    # Ken's complete instructions, to the source text and cartridge glyphs.
    story = sections('STORY_1D')
    font, = addresses(symbols, 'speech_font')
    glyphs = rom.read_bytes()[font:font + 98 * 7]
    pages = 0
    for key in ('ST_25_OLD_0', 'ST_25_PATE_0', 'ST_25_OLD_1', 'ST_25_BRIGGS_0',
                'ST_25_MATT_0', 'ST_25_OLD_2', 'ST_26_OLD_0', 'ST_26_PATE_0',
                'KEN_PLAN', 'ST_26_OLD_1'):
        lines = layout(key, story[key])[0].splitlines()
        while lines:
            # narrative.c fits a final eighth line on the current page.
            count = 7 if len(lines) > 8 else len(lines)
            top = (0, 16, 16, 16, 16, 15, 12, 11, 9)[count]
            pitch = (0, 11, 11, 11, 11, 9, 9, 8, 8)[count]
            pixels = memoryview(game.screen()).cast('H' if game.pixel_size == 2 else 'I')
            for i, line in enumerate(lines[:count]):
                for dy in range(7):
                    start = (144 + top + pitch * i + dy) * 320 + 80
                    masks = [glyphs[7 * (ord(ch) - 32) + dy] for ch in line.ljust(38)]
                    expected = [bool(m & bit) for m in masks for bit in (16, 8, 4, 2, 1, 0)]
                    check([p == paper for p in pixels[start:start+228]] == expected,
                          f'{key}: unexpected text on page {pages+1}, line {i+1}, row {dy}')
            lines = lines[count:]
            pages += 1
            game.tap('a', wait=55)
    check(pages == 15, f'unexpected briefing length: {pages}')


def starford(game, world):
    plan = Finale(game, world, True)
    # CrewJob follows Crew. The three mandatory partners and guards must
    # have populated ROM streams, while Matt's editable track starts empty.
    scheduler = ram(game, plan.clock + 18, 24)
    tracks, building, burglars, guards = struct.unpack_from('>I8xI6xBB', scheduler)
    check((building, burglars, guards) == (509019, 4, 3), 'Starford crew missing')
    roster = ram(game, tracks & 0xffff, 7 * 20)
    for slot in range(7):
        actor, stream, size = struct.unpack_from('>I8xIH', roster, slot * 20)
        if slot < 4:
            check(actor == (9801, 9803, 9805, 9832)[slot], f'Starford slot {slot}: {actor}')
        check((size and 0 < stream < 0x400000) if slot else not size,
              f'Starford slot {slot}: unexpected script {stream:#x}, {size} bytes')
    plan.wait(180)
    check(any(struct.unpack_from('>I', ram(game, world + 4 + 42*i + 16, 4))[0]
              for i in (1, 2, 3)), 'mandatory partners did not move')


def run(core, rom, symbols, hz):
    rom, symbols = Path(rom), Path(symbols)
    with console(core, rom, symbols, hz) as (game, title):
        world = world_offset(symbols)
        gx.enter(game, SOUTHAMPTON)
        checkpoint(game, 9, V1_SOUTHAMPTON)
        before = gx.campaign(game)
        check(before[800:804] == bytes([0, 0, 1, 0]) and not before[870]
              and not any(before[656:660]), 'expected unknown Tower without Crown')
        check(watch_tower(game) == (713523, 759, 255, 219, 1, 0), 'unexpected Tower watch')
        before = gx.campaign(game)
        check(struct.unpack_from('>I', before, 886)[0] == 0x3e3b33c7, 'Tower watch RNG')
        observed = gx.password(game)
        game.tap('b', wait=55)
        gx.enter(game, observed)
        gx.same_campaign(before, gx.campaign(game), 'Tower watch restore')
        tower(game, world)
        escape(game, symbols)
        after = gx.campaign(game)
        check(struct.unpack_from('>I', after, 886)[0] == 0x0b3bb579, 'Crown settlement RNG')
        check(before[1280:] == bytes(57) and after[1280:] == bytes([2]) + bytes(56),
              'wrong introduction order at Starford')
        check(after[1082:1195] == before[1082:1195], 'forced Tower job trained the crew')
        expected = before[524:656] + struct.pack('>I', 850000) + before[660:720]
        check(after[524:720] == expected, 'expected only the £850000 Crown added to inventory')
        # tcDoneMafia advances 420 minutes, then SouthHampton charges seven.
        check(struct.unpack_from('>IH', after, 720) == (713523, 1186), 'wrong post-Tower clock')
        check(after[800:803] == before[800:803], 'Tower settlement changed knowledge or strike')
        check(after[864:866] == bytes([4, 0]) and after[870] == 1
              and after[803:808] == bytes([1, 255, 0, 1, 0]), 'Starford not unlocked with jewels')
        briefing(game, rom, symbols, gx.PanelStyle(title).paper)
        code = gx.password(game)
        check(gx.ALPHABET.index(code[0]) >> 1 == 7, 'expected a V7 Crown handoff')
        game.tap('b', wait=55)
        check(game.screen() == title, 'expected title after Starford briefing')
        gx.enter(game, code)
        restored = gx.campaign(game)
        gx.same_campaign(after, restored, 'Crown restore')
        check(restored[524:726] == after[524:726] and restored[800:808] == after[800:808]
              and restored[864:871] == after[864:871], 'lost Crown or Starford on password reload')
        starford(game, world)
        print(f'{hz} Hz: £850,000 Crown, quiet escape 5604, briefing and mandatory Starford OK: {code}')
        return code


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz)
