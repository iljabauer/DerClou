#!/usr/bin/env python3
"""Replay the short and delayed Seniorenheim plans in German Profi SDL and GX."""

import argparse
import json
import struct
import textwrap

import capture
import compare as pc
from cartridge import check
from crown import addresses
from longplay import JOBS, commit, console, gx, taps, world_offset
from lookout import hud
from observation_ui import observe_target
from phone_ui import rehire


# Fixed V3 Pink Villa checkpoint. Independent of later full-campaign clock changes.
PINK = ('G2AKAGY7TSD5FAKAAPQ2V2AA2EBAAAAAAF6AALRAAF6YABJAABAAAAAASAAAAWBMB4KLJ4D6A7R'
        'SLKQAJJSCJAWEA98L8EGQUCF2YPBNKMC45B9UCPHAE2DXFC54XEE33GNPPCJLBW49KE6HS34')
LINES = ('Aaaaaahhhh!!! Uuuuh!!! Bahhh!!!', 'Verdammt, der Karate-Opa hat uns erwischt.',
         'Wir müssen verschwinden, Leute!', 'Aaahhahahah!!!')


def desktop(delay):
    job = next(j for j in json.loads(pc.REFERENCE.read_text())['jobs'] if j['building'] == 509005)
    # This V3 start uses the original abilities. Check its own gains in play().
    del job['skills_before'], job['skills_after']
    job['clock'] = [712918, 99]  # 712899, 05:06 plus the 27,153-minute charge
    if delay:
        job.update(ticks=600, flags=32, escape_bits=32)
        job['actors'][0]['actions'].append([2, 540])
        job['actors'][0]['times'][1] = 216
    directory = pc.BUILD / ('delayed' if delay else 'short')
    rows = pc.run(job, 1, directory)
    check(rows['say'][:3] == ['I_ESCAPED', 'A_BURGLARY_SIR', 'START_EVIDENCE'], 'SDL escape/inquiry')
    rows['say'] = rows['say'][:1]  # compare() checks through escape
    differences = pc.compare(job, rows)
    check(not differences, str(differences))
    lines = (directory / 'desktop.log').read_bytes().decode('cp437').splitlines()
    events = [s for s in lines if s.startswith(('picture ', 'message ', 'speech ', 'flags ',
                                                'inquiry ', 'practice ', 'training '))]
    expected = ['picture 600 200 217 0', 'message 600 PLAYER_ACTION_1 0',
                'speech 7 200 ' + ' '.join(LINES), 'flags 600 32'] if delay else []
    expected += ['inquiry 1 0', 'practice 2', 'training 0 55 30 40 60 121 62']
    check(events == expected, f'wrong SDL interruption or inquiry: {events}')
    actions = [s for s in lines if s.startswith(('action ', 'delay '))]
    expected = ['action 600 213 0', 'delay 80', 'action 600 215 0', 'delay 80'] if delay else []
    check(actions == expected + [f"action {job['ticks']} 211 0", 'delay 120'], str(actions))
    if delay:
        for i in (213, 215):
            check((directory / f'{i}.rgb').read_bytes() == (directory / f'1{i}.rgb').read_bytes(),
                  f'SDL did not retain {i}')
    print('Profi SDL:', ', '.join(actions))
    print(f"Profi SDL: {job['ticks']} ticks, escape {job['escape_bits']:#04x}, £311, Fahndung")
    return job, (directory / '217.rgb').read_bytes() if delay else None


def crop(game, frame, left):
    # GX normal intensity, high three bits of each RGB565 / XRGB8888 channel.
    pixels = memoryview(frame).cast('H' if game.pixel_size == 2 else 'I')
    shifts = (13, 8, 2) if game.pixel_size == 2 else (21, 13, 5)
    return bytes((pixels[y*320+x] >> s) & 7 for y in range(61, 125) for x in range(left, left+80) for s in shifts)


def picture(game, rgb):
    frame = game.screen()
    actual = crop(game, frame, 20)
    check(actual == bytes((v*7 + 127) // 255 for v in rgb), 'GX picture 217 differs from SDL')
    font, = addresses(gx.SYMBOLS, 'speech_font')
    glyphs = gx.ROM.read_bytes()[font:font + 98*7]
    hud(frame, glyphs, 11, 0, 'Matt Stuvysunt')
    for row, line in enumerate((line for s in LINES for line in textwrap.wrap(s, 38)), 1):
        hud(frame, glyphs, 1, row, line.replace('ü', '\x81'))
    game.frames(game.hz, 'c')
    check(game.screen() == frame, 'held C dismissed the event')


def escape(game, delayed, before):
    directory = pc.BUILD / ('delayed' if delayed else 'short')
    expected = [(213, 20, 80), (215, 220, 80)] if delayed else []
    expected.append((211, 120, 120))
    target = {n: bytes((v*7+127)//255 for v in (directory / f'{n}.rgb').read_bytes())
              for n, _, _ in expected}
    old = None
    counts = []
    for i in range(320):
        game.capture = True
        game.frames(1, 'b' if delayed and i < 2 else 'c+a' if i % 8 < 4 else 'c')
        game.capture = False
        frame = game.image
        if frame != old:
            visible = [n for n, x, _ in expected if crop(game, frame, x) == target[n]]
            if not visible:
                if counts:
                    break
                old = frame
                continue
            check(visible == [n for n, _, _ in expected[:len(counts)+1]],
                  f'wrong ACTION composition: {visible}, counts {counts}')
            (directory / f'{game.hz}-{visible[-1]}.raw').write_bytes(frame)
            counts.append(0)
            old = frame
        if counts:
            counts[-1] += 1
            gx.same_campaign(before, gx.campaign(game), 'settled during ACTION')
    ticks = frames = 0
    durations = []
    for _, _, wait in expected:
        ticks += wait
        end = (ticks * game.hz + 59) // 60
        durations.append(end - frames)
        frames = end
    check(counts == durations, f'{game.hz} Hz: expected {durations}, saw {counts}')
    print(f'{game.hz} Hz GX: ACTION {list(target)} matched SDL pixels, frames {counts}')
    game.frames(80)


def plan(game):
    route = next(j for j in JOBS if j.building == 509005)
    rehire(game)
    taps(game, 'DAADA' + route.taxi + 'A')
    strike = observe_target(game, route.building)
    taps(game, 'UAR4UAAABU')  # taxi to Holland Street, hotel
    check(strike == 255 and route.building_state(gx.campaign(game)) == (255, 255, 1, 0),
          'Seniorenheim watch')
    taps(game, 'A' + route.target + 'SA4S')
    taps(game, 'CA' + route.justin + 'CA' + route.matt, wait=12)


def play(hz, job, rgb):
    world = world_offset(gx.SYMBOLS)
    reports = [a & 65535 for a in addresses(gx.SYMBOLS, 'report') if a >= 0xff0000]
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        gx.enter(game, PINK)
        plan(game)
        if rgb:
            taps(game, 'CDL2A', wait=12)
        ticks = game.ticks
        game.frames(60)  # let the 16-tick preview slices finish the wait
        check(ticks() == (923 if rgb else 383), f'wrong edit length: {ticks()}')
        commit(game)
        check(ticks() == 0, 'review did not rewind')
        before = gx.campaign(game)
        check(not any(before[1082:1195]), 'V3 checkpoint should use default skills')
        check((before[1195],before[1234],before[1267]) == (0,0,50), 'V3 police defaults')
        for i in range(3000):
            game.frames(1, 'c' if i % 240 < 232 else None)
            if ticks() >= job['ticks']:
                break
        check(ticks() == job['ticks'], f'wrong playback length: {ticks()}')
        if rgb:
            game.frames(60, 'c')
            picture(game, rgb)
            gx.same_campaign(before, gx.campaign(game), 'settled before acknowledgement')
        escape(game, bool(rgb), before)
        after = gx.campaign(game)
        check(after[862:866] == bytes([4, 3, 0, 0]) and after[748:752] == bytes([255, 255, 0, 1]),
              'missing job four settlement')
        skills = bytearray(113)
        skills[:4] = bytes([55, 30, 40, 60])  # two lock practices; three unused skills
        skills[80] = 121  # Justin: driving
        check(after[1082:1195] == skills and after[861] == 62, 'job four training or share')
        from d7_gx import report
        result = report(game)
        check((result[232],result[268],result[30]) == (0,0,50), 'first inquiry after V3')
        check((after[1195],after[1234],after[1267]) == (result[226],result[262],result[25]),
              'wrong recognition or raw strike after job four')
        actual = capture.snapshot(game.ram, world, reports)
        check(actual is not None, 'missing police report')
        old, = struct.unpack_from('>I', before, 532)
        new, = struct.unpack_from('>I', after, 532)
        actual.update(clock=list(struct.unpack_from('>IH', before, 720)), knowledge=before[748],
                      loot={'9602': new - old})
        check(actual == job, f'{hz} Hz GX mismatch: {actual}')
        taps(game, 'A7ADAU2AAAB')  # report, police station, taxi home
        check(gx.campaign(game)[862:866] == bytes([4, 4, 0, 0]), 'job four milestone not completed')
        code = gx.password(game)
        check(gx.ALPHABET.index(code[0]) >> 1 == 6, 'missing police extension')
        settled = gx.campaign(game)
        taps(game, 'B')
        check(game.screen() == title, 'did not return to title')
        gx.enter(game, code)
        gx.same_campaign(settled, gx.campaign(game), 'Seniorenheim restore')
        print(f"{hz} Hz GX: {actual['ticks']} ticks, escape {actual['escape_bits']:#04x}, "
              f"£{new-old}, restore OK" + (', message and 5,120 pixels matched' if rgb else ''))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--desktop-only', action='store_true')
    args = parser.parse_args()
    pc.BUILD /= 'seniorenheim'
    pc.BUILD.mkdir(parents=True, exist_ok=True)
    pc.build(extra=['-DTRACE_SENIORENHEIM'])
    for delay in (False, True):
        reference, rgb = desktop(delay)
        if not args.desktop_only:
            for hz in (50, 60):
                play(hz, reference, rgb)
