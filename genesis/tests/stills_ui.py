#!/usr/bin/env python3
"""Time the visible stills and sample GX sound using synthetic hotel passwords."""
import argparse
import ctypes as C
import struct
import subprocess

import cartridge as gx
from crown import addresses, ram
from longplay import console, taps


def still(game, label, ticks, *, skip=False):
    hz = game.hz
    pending, = addresses(gx.SYMBOLS, 'pending')
    blast, = addresses(gx.SYMBOLS, 'pcm_BLAST')
    music, = addresses(gx.SYMBOLS, 'song')
    score = {'kiss': 'SABIEN', 'Jaguar': 'CARS'}.get(label, 'HOTEL')
    expected, = addresses(gx.SYMBOLS, 'score_' + score)
    voc = (gx.TESTS.parents[1] / 'gamedata/SAMPLES/EXPLOSIO.VOC').read_bytes()
    end = blast + (len(voc) - 33) * (256 - voc[30]) * 6000 // 1000000
    runs, pcm, sound, tracks = [], [], [], {}

    def observe(frame):
        source, left = struct.unpack('>IH', ram(game, pending & 65535, 6))
        if source + left == end and left:
            pcm.append((frame, source, left))

    @C.CFUNCTYPE(C.c_size_t, C.c_void_p, C.c_size_t)
    def capture(ptr, frames):
        sound.append(C.string_at(ptr, 4 * frames))
        return frames

    # Treat a static upper scene with empty text rows as visible. Short runs
    # can occur during the panel upload or while the old scene is fading.
    pitch = 320 * game.pixel_size
    game.core.retro_set_audio_sample_batch(capture)
    try:
        game.tap('a', wait=0)
        last = None
        for frame in range(1, sum(ticks) * hz // 60 + 100):
            if skip and frame == 81:
                # Sample the fresh advance too: an attack can occur this frame.
                game.frames(1, 'a')
                observe(frame)
                continue
            image = game.screen()
            observe(frame)
            if image != last:
                last = image
                background = image[:140*pitch]
                text = len(set(image[160*pitch:204*pitch])) > 2
                if frame > 40 and text:
                    break
                visible = not text and len(set(background[:80*pitch:4])) > 2
            if visible:
                tracks[frame], = struct.unpack('>I', ram(game, music & 65535, 4))
                if not runs or runs[-1][1] != background:
                    runs.append([frame, background, 0])
                runs[-1][2] += 1
        else:
            raise RuntimeError(f'{label} did not return to dialogue')
    finally:
        game.core.retro_set_audio_sample_batch(game.callbacks['audio_sample_batch'])
    stable = [(start, count) for start, _, count in runs if count > 10]
    actual = [count for _, count in stable]
    # After the kiss the Walrus score resumes during the menu upload.
    # Check the score against the visible poses, excluding the transition.
    for start, count in stable:
        for i in range(start + 1, start + count - 1):
            gx.check(tracks[i] == expected, f'{label} frame {i}: expected {score}, got {tracks[i]:#x}')
    if skip:
        gx.check(stable and 80 < frame < 110, f'early Jaguar skip failed: {stable}, {frame}')
    else:
        gx.check(len(actual) == len(ticks), f'{label} phase count: {stable}')
        for i, count in enumerate(actual):
            # The final burning car stays behind the next page during its upload.
            tolerance = 20 if label == 'Jaguar' and i == 2 else 2
            gx.check(abs(count - ticks[i]*hz/60) <= tolerance, f'{label} duration: {stable}')
    gx.check(any(any(buf) for buf in sound[50:-10]), f'silent {label}')
    # Keep observing through the following line: a displaced dialogue hook
    # could restart the sample even after the uninterrupted animation ends.
    for extra in range(1, 1 + (3 * hz if skip else 55)):
        game.frames(1)
        observe(frame + extra)
    if label == 'Jaguar':
        flash = 81 if skip else stable[1][0]
        gx.check(pcm and abs(pcm[0][0] - flash) <= 1, f'blast vs flash {pcm[:1]} / {flash}')
        # A panel upload can straddle a VBlank without feeding the DAC.
        # Allow a repeated pointer but never a rewind, gap or truncated tail.
        for a, b in zip(pcm, pcm[1:]):
            gx.check(b[0] == a[0]+1 and b[1] >= a[1] and b[2] <= a[2],
                     f'blast restarted or interrupted: {a} -> {b}')
        gx.check(pcm[0][1] <= blast + 176 and pcm[-1][2] <= 176,
                 f'incomplete blast: {pcm[0]} -> {pcm[-1]}')
    else:
        gx.check(not pcm, f'unexpected blast during {label}')
    print(f'{hz} Hz: {label} {"skip" if skip else "full"} frames {actual}, score {score}, '
          f'{len(pcm)} blast buffers' + (f', one attack at {pcm[0][0]}' if pcm else ''))


def run(hz):
    codes = subprocess.check_output([gx.ROM.parent / 'check-story', '--pictures'], text=True)
    fixtures = [line.split() for line in codes.splitlines()]
    gx.check(sorted(scene for scene, _ in fixtures) == ['68', '79', '84', '87', '90', '95'],
             'expected six distinct story checkpoints')
    for scene, code in fixtures:
        with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
            gx.enter(game, code)
            if scene == '68':
                pitch = 320 * game.pixel_size
                pages = []
                for _ in range(7):
                    taps(game, 'A')
                    image = game.screen()
                    pages.append(b''.join(image[y*pitch+120*game.pixel_size:y*pitch+200*game.pixel_size]
                                          for y in range(60, 124)))
                gx.check(len(set(pages[:6])) == 1 and pages[-1] != pages[0], 'newspaper or station restore')
                gx.check(gx.campaign(game)[136:138] == b'\0\1', 'missing job three')
                print(f'{hz} Hz: job three newspaper and station restore')
                continue
            if scene == '79':
                taps(game, 'A3')
                still(game, 'suitcase', [150])
                # Leave the hotel, hear Matt's decision, take the taxi to
                # Cars & Vans and walk into the car park.
                taps(game, 'A8DADAUA')
                still(game, 'Jaguar', [150, 200, 260])
                taps(game, 'A')
                gx.check(gx.campaign(game)[204:206] == b'\0\1', 'missing Jaguar event')
                # The last taxi choice was Cars & Vans. Go back one stop
                # for Lisson Grove. Skip the confession up to the choice.
                taps(game, 'DAUAAC')
                choice = game.screen()
                taps(game, 'D')
                gx.check(game.screen() != choice, 'missing second confession answer')
                taps(game, 'AA')
                family = game.screen()
                taps(game, 'A')
                card = game.screen()
                top = 140 * 320 * game.pixel_size
                gx.check(card[:top] != family[:top] and len(set(card[:top])) > 2, 'missing THE END overlay')
                game.frames(2 * hz)
                gx.check(game.screen() == card, 'family end card dismissed without input')
                taps(game, 'A')
                data = gx.campaign(game)
                gx.check(data[883] == 2 and data[865] == 5 and game.screen() == title, 'family ending')
                print(f'{hz} Hz: confession, family overlay, fresh advance and title')
                gx.enter(game, code)
                taps(game, 'A4')
                game.frames(3 * hz)
                taps(game, 'A8DADAUA')
                still(game, 'Jaguar', [150, 200, 260], skip=True)
                taps(game, 'A')
                gx.check(gx.campaign(game)[204:206] == b'\0\1', 'Jaguar skip changed outcome')
                continue
            route, label, ticks = {
                '84': ('DADAA', 'morning', 10*(546-187-113)),
                '87': ('DADAA', 'dream', 10*(517-113)),
                '90': ('DAADAAUA4', 'kiss', 180),
                '95': ('DADA6', 'rain', 6440),
            }[scene]
            taps(game, route)
            still(game, label, [ticks])
            if label == 'kiss':
                gx.check(gx.campaign(game)[180:182] == b'\0\1', 'missing Walrus event')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
