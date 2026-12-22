#!/usr/bin/env python3
"""Compile portable regressions against the ROM tables from build-genesis.sh."""

import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build/genesis'
SOURCES = ROOT / 'genesis/src'


def run(test, *modules, flags=()):
    exe = BUILD / ('check-' + test)
    sources = [SOURCES / (module + '.c') for module in modules or (test,)]
    if 'narrative' in modules or test == 'narrative':
        sources.append(ROOT / 'genesis/tests/portrait.c')
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-I', SOURCES, '-I', BUILD / 'project/inc', *flags,
                    *sources, ROOT / f'genesis/tests/{test}.c', '-o', exe], cwd=ROOT, check=True)
    subprocess.run([exe], cwd=ROOT, check=True)


if __name__ == '__main__':
    run('kiosk', 'plan')
    run('storage')
    run('game', 'game', 'market')
    run('save', 'storage', 'game', 'market', 'plan', 'save')
    run('slots', 'slots', 'storage', 'save', 'game', 'market', 'plan', 'progress', 'campaign',
        'narrative', 'planfile', 'editor', 'buildings', 'crew', flags=('-I', ROOT / 'genesis/tests/slots'))
    run('london')
    run('narrative')
    run('campaign', 'campaign', 'market', 'narrative')
    run('agency', 'agency', 'campaign', 'market', 'narrative', 'london')
    run('progress', 'progress', 'campaign', 'storage', 'market', 'narrative')
    run('followup', 'campaign', 'market', 'narrative', 'followup')
    run('chapters', 'chapters', 'game', 'market', 'london', 'narrative', 'campaign', 'followup',
        'police', 'buildings', 'progress', 'storage')
    run('travel', 'game', 'market', 'london', 'travel')
    run('market')
    run('organize', 'organize', 'game', 'market')
    run('buildings')
    run('investigate', 'buildings')
    run('crew')
    run('editor', 'editor', 'buildings', 'crew', 'storage')
    run('planner', 'planner', 'editor', 'planfile', 'storage', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('tower', 'planner', 'editor', 'planfile', 'storage', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('toolchoice', 'planner', 'editor', 'planfile', 'storage', 'mission', 'job', 'patrols',
        'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('job', 'job', 'market', 'crew', 'buildings')
    run('patrols', 'patrols', 'job', 'market', 'crew', 'buildings')
    run('mission', 'mission', 'job', 'patrols', 'campaign', 'market', 'narrative', 'police', 'buildings', 'crew')
    run('police', 'police', 'market', 'crew', 'buildings')
    for pal in (0, 1):
        run('starford', 'starford', 'crew', flags=[f'-DIS_PAL_SYSTEM={pal}'])
        run('starford_world', 'starford_run', 'mission', 'job', 'patrols', 'campaign', 'market',
            'narrative', 'police', 'buildings', 'crew', flags=[f'-DIS_PAL_SYSTEM={pal}'])
