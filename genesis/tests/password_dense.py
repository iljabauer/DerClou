#!/usr/bin/env python3
"""Use the host dense V7 checkpoint for a six-button GX pixel test."""
import argparse
import os
import subprocess

import cartridge as gx
from longplay import console
from password_ui import Panel, type_code


def run(hz):
    log = subprocess.check_output([gx.BUILD / 'check-passwords'], cwd=gx.TESTS.parents[1],
                                  text=True, env=dict(os.environ, CLOU_PRINT_DENSE='1'))
    code, = [line for line in log.splitlines() if len(line) > 2100]
    gx.check(len(code) == 2177 and code[0] == 'R', 'wrong host fixture')
    with console(gx.CORE, gx.ROM, gx.SYMBOLS, hz) as (game, title):
        panel = Panel(title)
        type_code(game, panel, code)
        gx.check(gx.ram_bytes(game, 'passwordText', len(code)) == code.encode(), 'password entry')
        # A full-buffer checksum and decode span many frames on the 68000.
        game.tap('start', wait=1)
        for frames in range(1, 601):
            if gx.campaign(game)[1280:] == bytes(range(57, 0, -1)):
                break
            game.frames(1)
        print(f'{hz} Hz: restore after {frames} release frames', flush=True)
        game.frames(90)
        data = gx.campaign(game)
        gx.check(data[1280:] == bytes(range(57, 0, -1)), f'guest order: {data[1280:]}')
        gx.check(sum(bool(x) for x in data[1082:1195]) == 83, 'learned abilities')
        game.tap('c', wait=400)
        gx.check(gx.password_text(game) == code, '68000 re-encode')
        pages = (len(code) + 139) // 140
        panel.page(game, code, 1)
        for key, numbers in [('right', [*range(2, pages+1), pages]),
                             ('left', [*range(pages-1, 0, -1), 1])]:
            for number in numbers:
                game.tap(key, wait=15)
                panel.page(game, code, number)
        game.tap('a', wait=45)
        gx.same_campaign(data, gx.campaign(game), 'reading V7 pages')
        game.tap('b', wait=45)
        gx.check(game.screen() == title, 'return to title')
        print(f'{hz} Hz: pad entry, {len(code)} symbols, V7 re-encode, {pages} pages '
              'in both directions, guest order, learned skills and title OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    run(parser.parse_args().hz)
