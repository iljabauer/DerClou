#!/usr/bin/env python3
"""Verify score changes and PCM effects during the Sabien route in GX."""

import argparse
from pathlib import Path
import struct
from unittest.mock import patch

import cartridge as gx
import longplay
import sabien
import story_ui
from alternate import WALK, dart


def run(core, rom, symbols, hz, focused=False):
    scores = {}
    pcm = {}
    song = pending = editor = None
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) != 3:
            continue
        address, kind, name = fields
        name = name.split('.')[0]
        gx.check(not name.startswith(('voice_', 'voiceClip')), 'linked speech data: ' + name)
        if name.startswith('score_'):
            scores[int(address, 16)] = name[6:]
        if name.startswith('pcm_'):
            pcm[int(address, 16)] = name[4:]
        if name == 'pending' and kind.lower() == 'b':
            pending = int(address, 16) & 65535
        if name == 'song' and kind.lower() == 'b':
            song = int(address, 16) & 65535
        if name == 'editor' and kind.lower() == 'b':
            editor = int(address, 16) & 65535
    gx.check(editor is not None, 'missing editor symbol')
    gx.check(song is not None and len(scores) == 31, 'missing music symbols')
    gx.check(pending is not None and set(pcm.values()) == {
        'KNOCK', 'ALARM', 'POLICE', 'CAR', 'TAXI', 'RING', 'BLAST', 'BRILLE',
        'STREICH', 'DARTH', 'BIRTHD1', 'BIRTHD2', 'WC'}, 'wrong sample inventory')
    changes = []
    effects = []
    effect_ticks = []
    durations = []
    finishes = []
    exits = []
    blasts = []

    class Listener(gx.Console):
        sample_end = None
        frame = 0
        last_button = None
        since_button = 0
        exit_frames = 0

        def read_long(self, offset):
            high, low = struct.unpack_from('=2H', self.ram, offset)
            return high * 65536 + low

        def remaining(self):
            return struct.unpack_from('=H', self.ram, pending + 4)[0]

        def duration(self):
            # SGDK Editor: building pointer, four 18-byte EditorActor records,
            # used, burglar count. Read the plan before any live adjustments.
            count = struct.unpack_from('=H', self.ram, editor + 78)[0] >> 8
            gx.check(1 <= count <= 4, f'bad editor count: {count}')
            return max(self.read_long(editor + 12 + i * 18) for i in range(count))

        def frames(self, count, button=None):
            if count and button:
                self.last_button = button
                self.since_button = 0
            for _ in range(count):
                super().frames(1, button)
                self.frame += 1
                self.since_button += 1
                track = scores.get(self.read_long(song))
                # The ACTION escape pictures run after the terminal tick.
                # Keep the replay score until the animation has finished.
                if track in ('BRUCH2', 'FINAL'):
                    status = struct.unpack_from('=H', self.ram, self.clock() + 16)[0] & 255
                    if status == 1:
                        self.exit_frames += 1
                elif self.exit_frames:
                    exits.append((self.ticks(), self.exit_frames))
                    self.exit_frames = 0
                if track and (not changes or changes[-1][0] != track):
                    if track in ('BRUCH1', 'FINAL'):
                        gx.check(self.last_button == 'a' and self.ticks() == 0,
                                 f'{track} before A confirmation or after tick zero')
                    if track == 'BRUCH1':
                        durations.append(self.duration())
                    if track == 'OK':
                        result = struct.unpack_from('=H', self.ram, self.clock() + 16)[0] & 255
                        gx.check(result == 1, 'result score before crew finished')
                        finishes.append(self.ticks())
                    if track == 'FAHNDUNG' and changes and changes[-1][0] == 'OK':
                        elapsed = self.frame - self.switch[0]
                        gx.check(abs(elapsed - 5 * hz) <= 1, f'report after {elapsed} frames')
                    changes.append((track, self.ticks()))
                    self.switch = self.frame, self.remaining()
                # pending.data advances as the 68000 fills the Z80 ring.
                length = self.remaining()
                end = self.read_long(pending) + length
                if length and end != self.sample_end:
                    start = max(address for address in pcm if address < end)
                    effects.append(pcm[start])
                    effect_ticks.append((pcm[start], self.ticks()))
                    if pcm[start] == 'BLAST':
                        blasts.append((self.last_button, self.since_button))
                self.sample_end = end if length else None

        def tap(self, *buttons, **kwargs):
            # Keep each ordinary report open long enough to hear the switch.
            if not focused and changes and changes[-1][0] == 'OK':
                self.frames(5 * hz)
                gx.check(changes[-1][0] == 'FAHNDUNG', 'missing timed report')
            super().tap(*buttons, **kwargs)

    if focused:
        with patch.object(gx, 'Console', Listener), longplay.console(core, rom, symbols, hz) as (game, title):
            route = gx.read_route()
            gx.open_kiosk(game)
            gx.check(effects == ['KNOCK'] * 3, f'opening: {effects}')
            first = len(effects)
            start = len(changes) - 1
            gx.record(game, route)
            gx.cancel_review(game, route)
            gx.check(len(changes) == start + 1 and len(effects) == first,
                     'editing, reviewing or cancelling started a live cue')
            gx.fast_playback(game, route)
            gx.check(changes[-1] == ('OK', 215), f'kiosk result: {changes}')
            gx.check(len(exits) == 1 and exits[0][0] == 215 and exits[0][1] >= 2 * hz,
                     f'kiosk replay music ended during escape: {exits}')
            # FLUCHT lasts 5.606 s. Both the score and the DAC stream must
            # advance, including across the timed switch to FAHNDUNG.
            ok, _ = game.switch
            row, left = game.read_long(game.symbols['row']), game.remaining()
            game.frames(hz)
            gx.check(game.read_long(game.symbols['row']) != row, 'score stalled behind PCM')
            mid = game.remaining()
            game.frames(4 * hz)
            gx.check(changes[-1][0] == 'FAHNDUNG', 'missing timed report before advancing')
            report, tail = game.switch
            gx.check(abs(report - ok - 5 * hz) <= 1, f'report after {report - ok} frames')
            game.frames(hz)
            gx.check(left > mid > tail > game.remaining() == 0, f'chase stalled or cut: {left} {mid} {tail}')
            trace = changes[start:]
            gx.check([entry[0] for entry in trace] ==
                     ['HOTEL', 'BRUCH1', 'BRUCH2', 'OK', 'FAHNDUNG'], f'kiosk: {trace}')
            gx.check(durations == [214] and abs(trace[2][1] - 43) <= 1,
                     f'kiosk BRUCH2: {trace}, durations {durations}')
            gx.check(effects[first:] == ['CAR'], f'kiosk effects: {effects[first:]}')
            print(f'{hz} Hz: opening PCM {effects[:first]}, kiosk {trace}, one chase; '
                  f'report after {report - ok} frames, PCM remaining {left} > {mid} > {tail} > 0')
            # Keep this probe independent of the current password version.
            # Briggs calls before Gludo stops Matt on his way to Maloya.
            after = len(changes)
            gx.arrival(game, 900, 0x29146331, day=712897, money=12)
            longplay.taps(game, 'ASS')
            gx.arrival(game, 1067, 0x4b29234a, day=712897, money=12)
            gx.check(changes[-1][0] == 'HOTEL' and effects[first:] == ['CAR', 'RING'],
                     f'Briggs call: {changes[after:]} {effects[first:]}')
            longplay.taps(game, 'DAASDAA')
            gx.check(gx.campaign(game)[877] == 2, 'missing sailor denial')
            longplay.taps(game, 'D3ADADAAABUAAAB')
            gx.arrival(game, 1148, 0x88a8ec34, day=712897, money=129)
            code = gx.password(game)
            longplay.taps(game, 'B')
            gx.check(game.screen() == title, 'sale did not return to title')
            names = [name for name, _ in changes[after:]]
            gx.check('GLUDO' in names and 'MALOYA' in names and names[-1] == 'TITLE' and
                     'STREET1' in names[names.index('GLUDO'):names.index('MALOYA')],
                     f'sailor and sale: {names}')
            gx.check(effects[first:] == ['CAR', 'RING'], f'unexpected effects: {effects[first:]}')
            print(f'{hz} Hz: after inquiry: {names}, PCM {effects[first:]}')
        # Reuse D7's controlled pursuit and deadlock boundaries on the same
        # sold-register password. The score is decided before the inquiry.
        from d7_gx import plan_shop
        for lost in (True, False):
            with patch.object(gx, 'Console', Listener), longplay.console(core, rom, symbols, hz) as (game, title):
                gx.enter(game, code)
                plan_shop(game)
                first = len(effects)
                for _ in range(1000):
                    if game.ticks() >= 99:
                        break
                    game.frames(1, 'c')
                gx.check(game.ticks() in (99, 100), 'expected live Tante Emma plan')
                if lost:
                    # Quiet patrol dispatch. Release C after the speed reset.
                    struct.pack_into('=3H', game.ram, game.clock() + 4, 0, 33, 0x48)
                    game.frames(12, 'c')
                    gx.check(game.ticks() <= 102, 'quiet dispatch kept fast-forward')
                    game.frames(6)
                else:
                    # No money to replace the seized Fiat, despite escaping.
                    struct.pack_into('=2H', game.ram, game.symbols['campaign'] + 512, 0, 0)
                # The ACTION escape still may precede settlement. Release C
                # before opening any details and wait for the real result.
                for _ in range(8 * hz):
                    if changes[-1][0] in ('OK', 'FAILED'):
                        break
                    game.frames(1, 'c')
                game.frames(45)
                outcome = gx.campaign(game)
                gx.check(outcome[865] == (2 if lost else 3), 'expected prison or deadlock')
                score = 'FAILED' if lost else 'OK'
                gx.check(changes[-1] == (score, 173), f'wrong result: {changes[-3:]}')
                longplay.taps(game, 'CRR')
                game.frames(5 * hz)
                longplay.taps(game, 'B')
                gx.same_campaign(outcome, gx.campaign(game), 'reading police details')
                gx.check(changes[-1] == (score if lost else 'FAHNDUNG', 173),
                         f'wrong inquiry music: {changes[-3:]}')
                gx.check(effects[first:] == ['CAR'], f'repeated chase or siren: {effects[first:]}')
                print(f'{hz} Hz: {score}, detail pages, one chase, {changes[-1][0]} after five seconds')
        with patch.object(gx, 'Console', Listener), longplay.console(core, rom, symbols, hz) as (game, _):
            guard(game, changes, effect_ticks)
        return trips(core, rom, symbols, hz, Listener, effects)

    with patch.object(gx, 'Console', Listener):
        sabien.run(core, rom, symbols, hz)
    names = [name for name, _ in changes]
    # The full planner uses the crew clock from the kiosk through the Tower.
    replays = [i for i, name in enumerate(names) if name == 'BRUCH2']
    gx.check(len(replays) == 10, 'expected ten crew replays before Starford')
    kiosk, *pairs = replays
    after = names[kiosk+1:pairs[0]]
    gx.check(after[:3] == ['OK', 'FAHNDUNG', 'HOTEL'] and 'GLUDO' in after and 'MALOYA' in after and
             'STREET1' in after[after.index('GLUDO'):after.index('MALOYA')],
             f'wrong kiosk report, sailor or dealer sequence: {after}')
    print(f'{hz} Hz: BRUCH2 at', [changes[i][1] for i in replays])
    # Keep E2's independent route expectations. A delayed terminal tick
    # must fail even if the result, chase and escape all move together.
    planned = [214, 172, 243, 383, 153, 80, 156, 175, 358, 2119]
    terminal = [duration + 1 for duration in planned] + [6090]
    gx.check(durations == planned and finishes == terminal[:9],
             f'plans {durations}, London escapes {finishes}')
    print(f'{hz} Hz: planned lengths {durations}, London escapes {finishes}')
    for index, (i, duration) in enumerate(zip(replays, durations)):
        gx.check(names[i-2:i] == ['HOTEL', 'BRUCH1'], f'wrong opening at {i}')
        # A VBlank can fall during a tick or after two ticks at x32.
        tick = changes[i][1]
        gx.check(abs(tick - (duration // 5 + 1)) <= 1, f'BRUCH2 at {tick} for {duration}')
        if i != replays[-1]:
            expected = [('OK', finishes[index]), ('FAHNDUNG', finishes[index])]
            gx.check(changes[i+1:i+3] == expected, f'expected {expected}, got {changes[i+1:i+3]}')
    gx.check('SABIEN' in names[pairs[3]:pairs[4]] and 'SOUTH' in names[pairs[7]:pairs[8]],
             'missing Sabien or Southampton score')
    # Cycling targets in the hotel no longer plays the facade music. Only
    # Baker Street, Madame Tussaud and Downing Street are on this route.
    for i, score in enumerate(('SND25', 'SND23', 'SND28'), 3):
        gx.check(score in names[pairs[i-1]:pairs[i]], f'missing {score} before job {i+2}')
    print(f'{hz} Hz: music', ' '.join(names))
    gx.check(names[-4].startswith('STREET') and names[-3:] == ['FINAL', 'END', 'TITLE'],
             'wrong Starford or ending score')
    print(f'{hz} Hz: PCM', ' '.join(effects))
    chases = [tick for cue, tick in effect_ticks if cue == 'CAR']
    gx.check(chases == terminal[:9], f'wrong chase ticks: {chases}')
    gx.check([tick for cue, tick in effect_ticks if cue == 'BLAST'] == [359], 'wrong Jaguar explosion')
    print(f'{hz} Hz: terminal tick and frames to score change {exits}; Jaguar blast {blasts}')
    gx.check([tick for tick, _ in exits] == terminal, f'wrong terminal ticks during escape: {exits}')
    gx.check(all(frames >= 2 * hz for _, frames in exits[:-1]) and
             exits[-1][1] >= (280 * hz + 59) // 60, 'replay music stopped before escape pictures')
    button, delay = blasts[0]
    gx.check(button == 'c' and 150 * hz // 60 <= delay < 350 * hz // 60,
             f'Jaguar blast outside the flash: {blasts}')
    gx.check([s for s in effects if s.startswith('BIRTHD')] == ['BIRTHD2', 'BIRTHD1'],
             'birthday applause or cork missing on Sabien route')
    gx.check(effects[:5] == ['KNOCK'] * 3 + ['CAR', 'RING'], 'wrong kiosk effects or Briggs call')
    gx.check({'KNOCK', 'RING'} <= set(effects), 'missing story effects')
    gx.check('TAXI' not in effects, 'GO to taxi played CALL_TAXI sample')
    gx.check(names.count('OK') == names.count('FAHNDUNG') == 9, 'wrong number of job results')
    gx.check(set(('STREET1', 'STREET2', 'STREET3')) <= set(names), 'missing street music')
    gx.check('OK' not in names[pairs[-1]:] and 'FAILED' not in names[pairs[-1]:],
             'Tower or Starford played an ordinary result')

    # Visit the other five Profi facades by taxi from the V1 walk checkpoint.
    with patch.object(gx, 'Console', Listener), longplay.console(core, rom, symbols, hz) as (game, title):
        gx.enter(game, WALK)
        longplay.taps(game, 'DAADA')  # hotel room → Holland Street → taxi
        for route, score in (('DA', 'SND21'),     # Bulstrode
                             ('DAD3A', 'SND24'),  # Buckingham Palace
                             ('DAD3A', 'SND22'),  # Tate Gallery
                             ('DARDA', 'SND27'),  # Westminster Abbey
                             ('DAD2A', 'SND26')):  # Postzug
            longplay.taps(game, route)
            gx.check(scores.get(game.read_long(song)) == score, f'missing facade score {score}')
        longplay.taps(game, 'AAAABB')  # Victoria Station → Holland → hotel → title
        gx.check(game.screen() == title, 'Profi music trip did not return to title')
    print(f'{hz} Hz: all eight Profi facade scores OK')
    trips(core, rom, symbols, hz, Listener, effects)


def guard(game, changes, effect_ticks):
    """Wait for the real Tower guard. A paused history cannot dispatch a sound."""
    from lookout import LOOKOUT
    gx.enter(game, LOOKOUT)
    plan = longplay.Finale(game, game.symbols['world'], False)
    plan.wait(2250)
    longplay.taps(game, 'CA')
    plan.wait(1620)
    first = len(effect_ticks)
    start = len(changes)
    game.tap('start', 'start', 'a', wait=20)
    for stop in (620, 2060, 2160):
        for _ in range(3500):
            if game.ticks() >= stop:
                break
            game.frames(1, 'c')
        game.frames(8, 'c')
        gx.check(game.ticks() == stop, f'no speed reset at {stop}, got {game.ticks()}')
        gx.check(len(effect_ticks) == first, 'early siren or sound on a false warning')
        if stop < 2160:
            game.frames(8)
    # Guard sighting happens after this tick's dispatch check. Read history
    # while C remains held and wait for the next ordinary tick to dispatch.
    game.frames(5, 'x+c')
    game.frames(game.hz, 'c')
    gx.check(game.ticks() == 2160 and len(effect_ticks) == first, 'dispatch during history')
    game.frames(5, 'b+c')
    game.frames(game.hz, 'c')
    gx.check(2161 <= game.ticks() <= 2164, 'guard alarm failed to latch 1x')
    game.frames(8)
    game.frames(160, 'c')
    gx.check(game.ticks() == 2175 and effect_ticks[first:] == [('ALARM', 2161)],
             f'Tower guard: {game.ticks()}, {effect_ticks[first:]}')
    game.tap('a', wait=6 * game.hz)
    gx.check(gx.campaign(game)[864] == 4, 'missing Starford handoff')
    score = changes[start:]
    gx.check([name for name, _ in score] == ['BRUCH1', 'BRUCH2'] and abs(score[1][1] - 451) <= 1,
             f'wrong Tower music: {score}')
    print(f'{game.hz} Hz: Tower {score}, warnings 620/2060, guard 2160, history, siren 2161, flight 2175')


def trips(core, rom, symbols, hz, listener, effects):
    first = len(effects)
    with patch.object(gx, 'Console', listener):
        story_ui.run(hz, core, rom, symbols)
    birthday = [cue for cue in effects[first:] if cue.startswith('BIRTHD')]
    gx.check(birthday == ['BIRTHD2', 'BIRTHD1'], f'birthday: {effects[first:]}')
    print(f'{hz} Hz: birthday {birthday}')

    # The Sabien route deliberately avoids the police station.
    with patch.object(gx, 'Console', listener), longplay.console(core, rom, symbols, hz) as (game, title):
        first = len(effects)
        dart(game, title)
        gx.check(effects[first:] == ['BRILLE', 'STREICH', 'DARTH', 'DARTH'],
                 f'office and Dart: {effects[first:]}')

    # Two identical visits with different music draws and taxi actions.
    # The sixth CALL_TAXI hits 1 in the cosmetic sequence. Each B cancels
    # the trip before returning to Holland, where a fresh taxi can be called.
    with patch.object(gx, 'Console', listener), longplay.console(core, rom, symbols, hz) as (game, title):
        states = []
        for action in ('A', 'S'):
            gx.enter(game, WALK)
            longplay.taps(game, 'DAA')
            first = len(effects)
            for i in range(6):
                longplay.taps(game, 'D' + action + 'BA')
                expected = ['TAXI'] if action == 'S' and i == 5 else []
                gx.check(effects[first:] == expected, f'taxi {action}{i+1}: {effects[first:]}')
            states.append(gx.campaign(game))
            longplay.taps(game, 'AABB')
            gx.check(game.screen() == title, 'taxi test failed to return to title')
        gx.check(states[0] == states[1], 'cosmetic draws changed campaign state or RNG')
    print(f'{hz} Hz: Gludo, Dart, both taxi actions and gameplay RNG OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--focused', action='store_true', help='kiosk, pursuit, deadlock, birthday, Gludo, Dart and taxis')
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    run(args.core.resolve(), args.rom.resolve(), args.symbols, args.hz, args.focused)
