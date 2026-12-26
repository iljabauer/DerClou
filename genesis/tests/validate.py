#!/usr/bin/env python3
"""Rebuild and check a cartridge on Linux with SDL2, SDL2_image, GX and BlastEm.

Run from the repository root with both local libretro cores installed as in
cartridge.py and blastem.py. Desktop random-draw fixtures require glibc.
Logs stay under build/genesis/. Only --local-release replaces the local review
ZIPs and executes their indexed build script. Use trusted, staged inputs.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys
from tempfile import mkdtemp

import blastem
import cartridge as gx
import distribution


ROOT = gx.TESTS.parents[1]


def release_inputs():
    # The build and tests read working files, but the developer ZIP uses the index.
    # Allow staged changes and ignore paths outside the package (e.g. build/).
    def git(*args):
        return subprocess.check_output(['git', '--no-optional-locks', *args, '-z', '--',
                                        *distribution.package.SOURCES], cwd=ROOT)

    changed = (git('diff', '--name-only', '--no-ext-diff') or
               git('ls-files', '--others', '--exclude-standard'))
    if changed:
        name = changed.split(b'\0', 1)[0].decode(errors='replace')
        raise RuntimeError(f'unstaged or untracked package input: {name}; stage intended inputs first')
    return git('ls-files', '--stage')


def check_unchanged(hashes):
    for path, digest in hashes.items():
        gx.check(distribution.file_digest(path) == digest, f'changed during validation: {path}')


def compare_regions(prefix, fixture, digest):
    # Sabien's dates and car search differ from the solo route. Its controller
    # checks those outcomes; compare its PAL record directly with NTSC.
    reference = json.loads((gx.TESTS / 'reference' / fixture).read_text()) if fixture else None
    cold = json.loads((gx.TESTS / 'reference/checkpoints.json').read_text())
    for hz in (60, 50):
        path = gx.BUILD / 'desktop' / f'{prefix}-{hz}.json'
        capture = json.loads(path.read_text())
        gx.check(capture['rom'] == digest and capture['hz'] == hz, f'wrong cartridge or region: {path}')
        if reference is None:
            reference = capture
            fixture = path
        gx.check(capture['jobs'] == reference['jobs'], f'{path} differs from {fixture}')
        gx.check(capture.get('police') == reference.get('police'), f'police: {path} differs from {fixture}')
        if prefix != 'crown-gx':
            checkpoints = capture.get('checkpoints')
            expected = cold[prefix]
            gx.check(checkpoints and len(checkpoints) == len(expected),
                     f'missing or extra cold restores: {path}')
            for index, (actual, saved) in enumerate(zip(checkpoints, expected), 1):
                gx.check(actual == saved, f'{path}: cold restore {index} differs from E1')


def validate(work, jobs, *, local_release=False):
    def run(name, *cmd):
        log = work / f'{name}.log'
        with log.open('wb') as out:
            result = subprocess.run(cmd, cwd=ROOT, stdout=out, stderr=subprocess.STDOUT)
        if result.returncode:
            print(log.read_text(errors='replace')[-1800:], file=sys.stderr, flush=True)
            raise RuntimeError(f'{name} failed: {log}')
        print(f'Passed: {name}', flush=True)

    def test(name, script, *args):
        run(name, sys.executable, '-B', gx.TESTS / script, *args)

    if local_release:
        inputs = release_inputs()
    run('build', 'sh', 'build-genesis.sh')
    files = (gx.ROM, gx.SYMBOLS, gx.CORE, blastem.CORE)
    hashes = {p: distribution.file_digest(p) for p in files}
    print(f'Cartridge SHA-256: {hashes[gx.ROM]}', flush=True)
    if local_release:
        test('runtime', 'runtime.py', '--rom', gx.ROM, '--symbols', gx.SYMBOLS)
        check_unchanged(hashes)

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        checks = [pool.submit(test, name, name + '.py') for name in
                  ('check', 'profile_rom', 'cartridge', 'blastem', 'music', 'grave',
                   'phone_ui', 'garage_ui', 'commit_ui', 'picture_banks')]
        checks.append(pool.submit(run, 'pictures', sys.executable, '-B', 'tools/genesis/picture_inventory.py'))
        checks.append(pool.submit(run, 'sdl', 'sh', 'genesis/sdl/run.sh', '--check'))
        checks.append(pool.submit(test, 'desktop-london', 'desktop/london.py'))
        checks.append(pool.submit(test, 'desktop-residents', 'desktop/residents.py'))
        checks.append(pool.submit(test, 'desktop-conversation', 'desktop/b4.py'))
        checks.append(pool.submit(test, 'desktop-phone', 'desktop/b5.py'))
        checks.append(pool.submit(test, 'desktop-business', 'desktop/b6.py'))
        checks.append(pool.submit(test, 'desktop-victoria', 'desktop/b8.py'))
        checks.append(pool.submit(test, 'desktop-organization', 'desktop/c1.py'))
        checks.append(pool.submit(test, 'desktop-settlement', 'desktop/c6.py'))
        checks.append(pool.submit(test, 'desktop-learning', 'desktop/d3.py'))
        checks.append(pool.submit(test, 'desktop-police', 'desktop/d7.py', '-j', '1'))
        checks.append(pool.submit(test, 'desktop-story', 'desktop/e1.py'))
        checks.append(pool.submit(test, 'desktop-cues', 'desktop/e4.py'))
        checks.append(pool.submit(test, 'desktop-intro', 'desktop/intro.py'))
        checks.append(pool.submit(test, 'desktop-animations', 'desktop/animations.py'))
        checks.append(pool.submit(test, 'desktop-kiosk', 'desktop/kiosk.py', '--compare-host'))
        checks.append(pool.submit(test, 'desktop-seniorenheim', 'desktop/seniorenheim.py'))
        checks.append(pool.submit(test, 'desktop-tools', 'desktop/tools.py'))
        checks.append(pool.submit(test, 'desktop-cars', 'desktop/cars.py'))
        checks.append(pool.submit(test, 'desktop-observation', 'desktop/observation.py'))
        checks.append(pool.submit(test, 'desktop-warnings', 'desktop/crew_reports.py'))
        checks.append(pool.submit(test, 'desktop-quiet', 'desktop/quiet_alarms.py'))
        for hz in ('60', '50'):
            checks.append(pool.submit(test, f'cues-focused-{hz}', 'cues.py', '--focused', '--hz', hz))
            checks.append(pool.submit(test, f'police-{hz}', 'd7_gx.py', hz))
            checks.append(pool.submit(test, f'police-migration-{hz}', 'd7_migration.py', hz))
            checks.append(pool.submit(test, f'police-boundary-{hz}', 'd7_boundary.py', hz, gx.REGISTER))
            for name in ('alternate', 'lookout', 'fatigue', 'rest_pad', 'password_ui', 'residents_ui',
                         'cues', 'music_gx', 'observation_gx', 'organization_ui', 'kiosk_ui', 'draft_ui',
                         'settlement_ui', 'story_ui', 'subtitles'):
                checks.append(pool.submit(test, f'{name}-{hz}', name + '.py', '--hz', hz))
            checks.append(pool.submit(test, f'maps-{hz}', 'maps_ui.py', '--hz', hz, '--tower'))
            for prefix, flags in (('gx', ('--cold-restore',)), ('sabien-gx', ('--sabien', '--cold-restore')),
                                  ('crown-gx', ('--crown',))):
                checks.append(pool.submit(test, f'{prefix}-{hz}', 'desktop/capture.py', '--hz', hz, *flags))
        for check in checks:
            check.result()
        # These fixtures come from check-passwords and check-story, built by check.py.
        fixtures = [pool.submit(test, f'{name}-{hz}', name + '.py', '--hz', hz)
                    for name in ('password_dense', 'stills_ui') for hz in ('60', '50')]
        for check in fixtures:
            check.result()
    test('desktop-maps', 'desktop/maps.py')

    test('desktop-information', 'desktop/b7.py', '--panels', gx.BUILD / 'check-information')
    test('desktop-spots', 'desktop/spots.py')
    test('spot-ui', 'spot_ui.py')
    # compare.py shares a single desktop executable between the two routes.
    # Each route has identical PAL and NTSC records, so replay it once.
    for prefix, fixture, flags in (('gx', 'longplay_gx.json', ()),
                                   ('sabien-gx', None, ()),
                                   ('crown-gx', 'crown_gx.json', ('--crown',))):
        compare_regions(prefix, fixture, hashes[gx.ROM])
        test(f'desktop-{prefix}', 'desktop/compare.py', '--gx', gx.BUILD / 'desktop' / f'{prefix}-60.json', *flags)
    test('desktop-lookout', 'desktop/lookout_trace.py', '--verify-port')
    check_unchanged(hashes)
    if local_release:
        gx.check(release_inputs() == inputs, 'package index changed during software checks')
        packager = (sys.executable, '-B', 'tools/genesis/package.py')
        run('package', *packager)
        for path in (distribution.BINARY, distribution.DEVELOPER, distribution.SUMS):
            hashes[path] = distribution.file_digest(path)
        run('package-repeat', *packager)
        check_unchanged(hashes)
        test('distribution', 'distribution.py')
        gx.check(release_inputs() == inputs, 'package index changed during rebuild')
        check_unchanged(hashes)
        print('Runtime, repeat packaging and developer rebuild passed. Local review only; do not publish.')
    (work / 'SHA256SUMS').write_text(''.join(f'{digest}  {path.relative_to(ROOT)}\n'
                                             for path, digest in hashes.items()))
    print(f'Software checks passed. Logs and hashes: {work}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('-j', type=int, default=4, help='maximum concurrent test processes (default 4)')
    parser.add_argument('--local-release', action='store_true',
                        help='also check the reviewed arm64 runtime, create both ZIPs twice '
                             'and rebuild the cartridge from the developer ZIP')
    args = parser.parse_args()
    if args.j < 1:
        parser.error('-j must be positive')
    for core in (gx.CORE, blastem.CORE):
        if not core.is_file():
            parser.error(f'missing local core: {core}')
    work = Path(mkdtemp(prefix='validation-', dir=gx.BUILD))
    print(f'Logs: {work}', flush=True)
    try:
        validate(work, args.j, local_release=args.local_release)
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
