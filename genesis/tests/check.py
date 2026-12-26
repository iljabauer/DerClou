#!/usr/bin/env python3
"""Compile portable regressions against the ROM tables from build-genesis.sh."""

import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis'
SOURCES = ROOT / 'genesis/src'


def run(test, *modules, flags=()):
    exe = BUILD / ('check-' + test)
    sources = [SOURCES / (module + '.c') for module in modules or (test,)]
    if 'job' in modules:
        sources.append(SOURCES / 'lookout.c')
    if 'planner' in modules or 'starford_run' in modules:
        sources.append(SOURCES / 'reports.c')
    if 'campaign' in modules:
        sources.append(SOURCES / 'residents.c')
    if 'information' in modules and 'talk_text' not in modules:
        sources.append(SOURCES / 'talk_text.c')
    if 'narrative' in modules or test == 'narrative':
        sources.append(ROOT / 'genesis/tests/portrait.c')
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-I', SOURCES, '-I', BUILD / 'project/inc', *flags,
                    *sources, ROOT / f'genesis/tests/{test}.c', '-o', exe], cwd=ROOT, check=True)
    subprocess.run([exe], cwd=ROOT, check=True)


if __name__ == '__main__':
    run('unlock')
    run('kiosk', 'job', 'market', 'crew', 'buildings')
    run('kiosk_result', 'game', 'kiosk_result', 'job', 'market', 'police', 'buildings', 'crew')
    run('game', 'game', 'market')
    run('london')
    run('talk_text')
    subprocess.run([sys.executable, '-B', ROOT / 'genesis/tests/talk_sources.py'], cwd=ROOT, check=True)
    resident_inc = BUILD / 'check-residents-inc'
    subprocess.run([sys.executable, '-B', ROOT / 'genesis/tests/desktop/residents.py',
                    '--header', resident_inc / 'b3_cases.h'], cwd=ROOT, check=True)
    run('residents', 'campaign', 'market', 'narrative', flags=('-I', resident_inc))
    run('observation_data')
    run('observation', 'observation', 'observation_data', 'campaign', 'market', 'narrative')
    run('narrative', 'narrative', 'market')
    run('campaign', 'campaign', 'market', 'narrative')
    run('opening_events', 'opening_events', 'information', 'campaign', 'market', 'narrative',
        'password', 'london', 'buildings', 'observation', 'observation_data')
    subprocess.run([sys.executable, '-B', ROOT / 'genesis/tests/desktop/b8.py',
                    '--portable', BUILD / 'check-opening_events'], cwd=ROOT, check=True)
    run('passwords', 'password', 'password_ui', 'unlock', 'campaign', 'market', 'narrative')
    run('information', 'information', 'password', 'campaign', 'market', 'narrative', 'london', 'buildings')
    run('agency', 'agency', 'information', 'campaign', 'market', 'narrative', 'london', 'buildings')
    run('followup', 'campaign', 'market', 'narrative', 'followup')
    run('story', 'campaign', 'market', 'narrative', 'followup', 'password', 'london')
    subprocess.run([sys.executable, '-B', ROOT / 'genesis/tests/desktop/e1.py',
                    '--portable', BUILD / 'check-story'], cwd=ROOT, check=True)
    observation = ('observation_ui', 'observation', 'observation_data')
    run('observation_ui', *observation, 'mission', 'job', 'patrols', 'campaign', 'market', 'narrative',
        'police', 'buildings', 'crew')
    run('settlement', 'walk', 'opening_events', 'garage_ui', 'garage', 'conversation',
        'agency', 'information', 'chapters', 'game', 'market', 'london', 'narrative',
        'campaign', 'followup', 'police', 'buildings', 'password', 'mission', 'job',
        'patrols', 'crew', *observation)
    cue_inc = BUILD / 'check-cues-inc'
    cue_inc.mkdir(exist_ok=True)
    (cue_inc / 'genesis.h').write_text('#include <stdbool.h>\n#include <stdint.h>\nextern uint32_t vtimer;\n')
    for pal in (0, 1):
        run('chapters', 'chapters', 'game', 'market', 'london', 'narrative', 'campaign', 'followup',
            'information', 'police', 'buildings', 'password', 'cues', *observation,
            flags=('-I', cue_inc, '-DCUES_TEST', f'-DIS_PAL_SYSTEM={pal}'))
        run('garage_ui', 'garage_ui', 'garage', 'conversation', 'talk_text', 'information',
            'campaign', 'market', 'narrative', 'password', 'london', 'buildings',
            flags=[f'-DIS_PAL_SYSTEM={pal}'])
        for test in ('walk', 'phone'):
            run(test, 'walk', 'opening_events', 'garage_ui', 'garage', 'conversation', 'talk_text', 'agency', 'information', 'chapters', 'game',
                'market', 'london', 'narrative', 'campaign', 'followup', 'police', 'buildings', 'password',
                *observation, flags=[f'-DIS_PAL_SYSTEM={pal}'])
    run('travel', 'game', 'market', 'london', 'travel')
    run('market')
    run('garage', 'garage', 'campaign', 'market', 'narrative')
    run('organize', 'organize', 'agency', 'information', 'game', 'market', 'narrative', 'campaign',
        'london', 'buildings', 'mission', 'patrols', 'job', 'crew', 'kiosk_result', 'police',
        'password', 'chapters', 'followup', 'opening_events', 'walk', 'garage_ui', 'garage',
        'conversation', *observation)
    run('buildings')
    run('investigate', 'buildings', 'market', 'patrols', 'crew', 'job')
    run('crew')
    run('lookout', 'crew', 'lookout')
    run('replay_effects', 'crew', 'job', 'buildings', 'market', 'campaign', 'narrative', 'followup')
    run('editor', 'editor', 'buildings', 'crew')
    run('draft', 'planner', 'editor', 'mission', 'job', 'patrols', 'password',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('planner', 'planner', 'editor', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('commit', 'planner', 'editor', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('kiosk_crew', 'planner', 'editor', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('tower', 'planner', 'editor', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('crown', 'planner', 'editor', 'mission', 'job', 'patrols', 'chapters', 'game', 'london', 'password', 'information', *observation,
        'campaign', 'market', 'narrative', 'followup', 'police', 'buildings', 'crew')
    run('toolchoice', 'planner', 'editor', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('job', 'job', 'market', 'crew', 'buildings')
    run('patrols', 'patrols', 'job', 'market', 'crew', 'buildings')
    run('mission', 'mission', 'job', 'patrols', 'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('spots', 'mission', 'job', 'patrols', 'campaign', 'market', 'narrative', 'police', 'buildings', 'crew', 'password')
    # d3 includes job.c for the isolated SDL pair probes.
    run('d3', 'mission', 'patrols', 'campaign', 'market', 'narrative', 'police', 'buildings',
        'crew', 'lookout', 'password')
    run('police', 'police', 'market', 'crew', 'buildings')
    run('d7', 'mission', 'job', 'patrols', 'campaign', 'market', 'narrative', 'police',
        'police_ui', 'password', 'buildings', 'crew')
    for pal in (0, 1):
        run('starford', 'starford', 'crew', flags=[f'-DIS_PAL_SYSTEM={pal}'])
        run('starford_world', 'starford_run', 'mission', 'job', 'patrols', 'campaign', 'market',
            'narrative', 'police', 'buildings', 'crew', flags=[f'-DIS_PAL_SYSTEM={pal}'])
