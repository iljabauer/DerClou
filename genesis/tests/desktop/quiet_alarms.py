#!/usr/bin/env python3
"""Verify which German Profi SDL messages accompany four quiet detections."""
import json

import compare as pc


# Control two radio draws, one passing patrol, the volume at the first
# noise check, and a one-minute countdown. Leave plPlayerAction, the alarm
# predicates, dispatch and all plSay decisions intact.
CONTROL = r'''
#define CalcRandomNr originalDraw
#include "random/random.c"
#undef CalcRandomNr
uint32_t CalcRandomNr(uint32_t lo, uint32_t hi)
{
    if (!lo && PD.timer == 1 && hi == 2500) return 0;
    if (!lo && PD.timer == 9 && hi == 30 * (271 - tcRGetGRate(PD.bldObj) / 2)) return 0;
    return originalDraw(lo, hi);
}
'''


def run():
    pc.BUILD /= 'quiet'
    pc.BUILD.mkdir(exist_ok=True, parents=True)
    harness = pc.BUILD / 'play.c'
    source = (pc.HERE / 'play.c').read_text()
    harness.write_text(source.replace('plPlayerAction();', '''
        if (!PD.timer) PD.alarmTimer = 1;
        if (PD.timer == 8) PD.changeCount = PD.totalCount;
        if (PD.timer == 14) PD.currLoudness[0] = 255;
        plPlayerAction();''') + CONTROL)
    pc.build(harness)
    job = next(j for j in json.loads(pc.REFERENCE.read_text())['jobs'] if j['building'] == pc.TOWER)
    job['actors'][0]['actions'] = [[3, 15, 9805], [2, 180]]
    rows = pc.run(job, 1)
    print('Profi SDL:', rows['flags'], rows['message'], rows['result'])
    assert rows['flags'] == [[1, 0x44], [9, 0x4c], [15, 0x4e], [180, 0x84e]]
    assert rows['message'] == ['9 PLAYER_PATROL 0']


if __name__ == '__main__':
    run()
