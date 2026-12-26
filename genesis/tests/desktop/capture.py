#!/usr/bin/env python3
"""Export solo, Sabien or Crown plans and terminal crew states in Genesis Plus GX."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
import tempfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import longplay
import profile_rom
from longplay import gx

BUILD = gx.BUILD / 'desktop'
TOWER = 509018
BUILDINGS = [509001, *(job.building for job in longplay.JOBS), TOWER]


def decode(data):
    # crewWrite: type, ticks, direction/target, optional tool/loot.
    formats = {1: '>BHB', 2: '>BH', 5: '>BHII', 6: '>BHII', 8: '>BHI', 9: '>BHI'}
    while data:
        fmt = formats[data[0]]
        yield list(struct.unpack_from(fmt, data))
        data = data[struct.calcsize(fmt):]


def snapshot(ram, world, reports, crown=False):
    # SGDK two-byte alignment. GX exposes memory in native-endian words.
    data = bytearray(ram)
    if sys.byteorder == 'little':
        data[::2], data[1::2] = data[1::2], data[::2]
    clock = world + 4 + 8 * 42
    ticks, alarm, flags, calls, status = struct.unpack_from('>IIHH5xB', data, clock)
    scheduler = clock + 18
    tracks, building, burglars, guards = struct.unpack_from('>I8xI6xBB', data, scheduler)
    if status != 1 or building not in BUILDINGS or (crown and building != TOWER):
        return None
    # missionFinish runs after crewTick reports FINISHED. Several functions
    # have a local static 'report'; identify this one by its elapsed time.
    candidates = [struct.unpack_from('>I8xH8xB', data, addr) for addr in reports]
    matches = [(bits, result) for seconds, bits, result in candidates
               if seconds == ticks // 3 and result]
    if not matches:
        return None
    gx.check(len(matches) == 1, f'ambiguous PoliceReport: {candidates}')
    escape_bits, escape = matches[0]
    gx.check((burglars, guards) == (4, 2) if building == TOWER else burglars == 2 and guards <= 4,
             f'unexpected roster at {building}: {burglars}, {guards}')
    # CrewJob ends with a pointer to live CrewFatigue. A preview has none.
    fatigue, = struct.unpack_from('>I', data, scheduler + 62)
    if not fatigue:
        return None
    actors = []
    for i in range(burglars + guards):
        actor = world + 4 + i * 42
        ident, area, x, y, stream, size = struct.unpack_from('>IIHHIH', data, (tracks & 65535) + i * 20)
        floor, walk, wait, work, end_x, end_y = struct.unpack_from('>IIIIHH', data, actor + 12)
        entry = dict(id=ident, start=[area, x, y], end=[floor, end_x, end_y])
        if i < burglars:
            pos = stream & 65535
            entry.update(times=[walk, wait, work], actions=list(decode(data[pos:pos + size])))
            if not crown:
                entry.update(condition=data[(fatigue & 65535) + i], exhaustion=data[actor + 41])
        actors.append(entry)
    job = dict(building=building, ticks=ticks, alarm=alarm, flags=flags, calls=calls,
               escape_bits=escape_bits, escape=escape, actors=actors)
    if crown:
        from crown import JOB_HEALTH, JOB_KILL_SECONDS, JOB_PRACTICE

        # Fight time is in seconds. Practice is seven bytes per burglar,
        # independent of who ultimately carries an item or gets paid.
        kills = struct.unpack_from('>4H', data, world + JOB_KILL_SECONDS)
        job['practice'] = []
        for i in range(burglars):
            start = world + JOB_PRACTICE + 7 * i
            job['practice'].append([actors[i]['id'], kills[i], data[world + JOB_HEALTH + i],
                                    *data[start:start + 7]])
        clocks, = struct.unpack_from('>I', data, scheduler + 8)
        ident, _, remaining = struct.unpack_from('>IHH', data, clocks & 65535)
        gx.check(ident == 420155, f'unexpected Tower clock {ident}')
        states = [data[world + 4 + i * 42 + 40] for i in range(burglars, burglars + guards)]
        job['security'] = [*states, data[clock + 16], remaining]
    return job


def run(args):
    BUILD.mkdir(parents=True, exist_ok=True)
    tempfile.tempdir = str(BUILD)
    world = longplay.world_offset(args.symbols)
    reports = [int(f[0], 16) & 65535 for line in args.symbols.read_text().splitlines()
               if len(f := line.split()) == 3 and f[1].lower() == 'b' and f[2].split('.')[0] == 'report']
    jobs = {}
    police = []
    route = longplay
    expected = BUILDINGS
    if args.crown:
        import crown as route
        expected = [TOWER]
    elif args.sabien:
        import sabien as route

    # Aggregate the route's boots without keeping a per-frame trace. The
    # separate cold-restore checks below use the ordinary console.
    offsets = profile_rom.layout(args.rom, args.symbols)
    frames = heap_peak = stack_peak = dma_peak = entries_peak = 0

    class Capture(profile_rom.MemoryConsole):
        before = None
        presses = ()
        stack = None

        def record(self, heap, stack, dma, entries):
            nonlocal frames, heap_peak, stack_peak, dma_peak, entries_peak
            frames += 1
            heap_peak = max(heap_peak, heap)
            stack_peak = max(stack_peak, stack)
            dma_peak = max(dma_peak, dma)
            entries_peak = max(entries_peak, entries)

        def frames(self, count, button=None):
            if self.stack is None:
                self.symbols.update(offsets)
                self.start_sampling()
            # C also finishes a day of observation. Only sample a replay
            # immediately after the confirmation, before its first fast ticks.
            if button == 'c' and self.presses == ('start', 'start', 'a'):
                self.before = gx.campaign(self)
            if button:
                self.presses = (*self.presses[-2:], button)
            super().frames(count, button)
            if count >= 16 and self.before is not None and len(jobs) < len(expected):
                job = snapshot(self.ram, world, reports, args.crown)
                if job:
                    building = job['building']
                    index = building - (509081 if building >= 509101 else 509000)
                    job['clock'] = list(struct.unpack_from('>IH', self.before, 720))
                    offset = 728 + index * 4
                    knowledge, strike, assigned, done = self.before[offset:offset+4]
                    expected_knowledge = 0 if building == TOWER and not args.crown else 255
                    gx.check((knowledge, assigned, done) == (expected_knowledge, 1, 0),
                             f'{building}: unexpected pre-job state {self.before[offset:offset+4]}')
                    job['knowledge'] = knowledge
                    # The cartridge carries unsold goods forward. Compare
                    # each isolated desktop scene with this burglary's gain.
                    old = struct.unpack_from('>49I', self.before, 524)
                    after = gx.campaign(self)
                    new = struct.unpack_from('>49I', after, 524)
                    job['loot'] = {str(9600 + i): n - old[i] for i, n in enumerate(new) if n != old[i]}
                    # The final replay frame can expose the police report
                    # before the campaign has received the loot.
                    if job['loot'] or (building == TOWER and not args.crown):
                        if building != TOWER:
                            # missionFinish retains loot and increments the count
                            # before it applies the inquiry and releases the crew.
                            if after[862] != self.before[862] + 1 or after[437] & 16:
                                return
                            job['skills_before'] = longplay.skills(self.before)
                            job['skills_after'] = longplay.skills(after)
                            car = gx.ram_bytes(self, 'mission', 364)[362]
                            owned, = struct.unpack_from('>I', after, 274)
                            # Separate campaign evidence from isolated playback
                            # fixtures, also used with the V3 Seniorenheim start.
                            police.append(dict(building=building, car=car,
                                               recognition_before=longplay.recognition(self.before),
                                               recognition_after=longplay.recognition(after),
                                               strike_before=longplay.car_strike(self.before, car),
                                               strike_after=longplay.car_strike(after, car),
                                               seized=not (owned & (1 << (car - 1)))))
                        jobs[building] = job
                        self.before = None
                        print(f'{building}: knowledge {knowledge}, strike {strike}', flush=True)

    states = {}
    password = gx.password

    def remember(game):
        code = password(game)
        data = gx.campaign(game)
        gx.same_campaign(states.setdefault(code, data), data, 'password collision')
        return code

    cold = args.cold_restore
    core, rom = args.core.resolve(), args.rom.resolve()
    with patch.object(gx, 'Console', Capture), patch.object(gx, 'password', remember if cold else password):
        route.run(core, rom, args.symbols, args.hz)
    free = profile_rom.HEAP_END - offsets['_bend'] - heap_peak
    print(f'{args.hz} Hz {route.__name__}: {frames} frame-end samples, minimum free heap {free} B, '
          f'estimated stack {stack_peak}/{profile_rom.STACK} B, '
          f'queued DMA {dma_peak} units / {entries_peak} entries', flush=True)
    gx.check(heap_peak and stack_peak < profile_rom.STACK, 'heap/stack reservation')
    # Reopen the core from power-on for each distinct checkpoint. The only
    # input to the new campaign is the code typed with the six-button pad.
    if cold:
        gx.check(set(range(1, 10)) <= {data[862] for data in states.values()}, 'missing London checkpoint')
        gx.check(any(data[864] == 4 for data in states.values()), 'missing Starford checkpoint')
        for code, expected_state in states.items():
            with longplay.console(core, rom, args.symbols, args.hz) as (game, _):
                gx.check(gx.enter(game, code) == code, 'password changed on cold restore')
                gx.same_campaign(expected_state, gx.campaign(game), 'cold campaign checkpoint')
        lengths = list(map(len, states))
        print(f'{args.hz} Hz: {len(states)} cold restores, {min(lengths)}–{max(lengths)} symbols')

    gx.check(list(jobs) == expected, f'incomplete capture: {list(jobs)}')
    if args.crown:
        gx.check(jobs[TOWER]['loot'] == {'9633': 850000}, 'missing Crown in GX capture')
    prefix = 'crown-gx' if args.crown else 'sabien-gx' if args.sabien else 'gx'
    out = BUILD / f'{prefix}-{args.hz}.json'
    capture = dict(rom=sha256(args.rom.read_bytes()).hexdigest(), hz=args.hz, jobs=list(jobs.values()))
    if police:
        capture['police'] = police
    if cold:
        capture['checkpoints'] = [dict(jobs=data[862], phase=data[864], code=code,
                                      digest=sha256(data).hexdigest()) for code, data in states.items()]
    out.write_text(json.dumps(capture, indent=2) + '\n')
    print(out)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    routes = parser.add_mutually_exclusive_group()
    routes.add_argument('--crown', action='store_true', help='capture crown.py instead of longplay.py')
    routes.add_argument('--sabien', action='store_true', help='capture sabien.py instead of longplay.py')
    parser.add_argument('--cold-restore', action='store_true',
                        help='re-enter every distinct solo or Sabien checkpoint from power-on')
    parser.add_argument('--hz', type=int, choices=(50, 60), default=60)
    parser.add_argument('--core', type=Path, default=gx.CORE)
    parser.add_argument('--rom', type=Path, default=gx.ROM)
    parser.add_argument('--symbols', type=Path, default=gx.SYMBOLS)
    args = parser.parse_args()
    if args.cold_restore and args.crown:
        parser.error('--cold-restore needs a full campaign')
    run(args)
