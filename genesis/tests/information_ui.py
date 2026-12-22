"""Verify campaign information on the three-button controller in GX and BlastEm."""

import struct

import cartridge as gx
from longplay import taps
from password_ui import Panel


def london(game, saved, title):
    gx.enter(game, saved)
    panel = Panel(title)
    before = bytearray(gx.campaign(game))
    taps(game, 'U2AA', wait=25)  # hotel → Information → Allgemeines
    panel.capture(game, 'Matt')
    panel.text(52, 157, 'Matt Stuvysunt', panel.gold, 6)
    for row, value in enumerate(('$129', '$190', '$117', '62%', '1'), 1):
        panel.text(268-6*len(value), 157+9*row, value, panel.gold, 6)
    taps(game, 'BD2AA', wait=25)
    panel.capture(game, 'Briggs without a file')
    panel.text(52, 169, 'Herbert Briggs', panel.gold, 6)
    panel.text(52, 185, 'Mehr weiss ich noch nicht.', panel.paper, 6)
    taps(game, 'BU2AR', wait=25)
    panel.capture(game, 'Justin with a file')
    panel.text(52, 169, 'Justin White', panel.gold, 6)
    panel.text(52, 185, 'Autos', panel.paper, 6)
    panel.text(250, 185, '110', panel.gold, 6)
    taps(game, 'B3', wait=25)
    struct.pack_into('>H', before, 724, 893)
    gx.check(gx.campaign(game) == before, 'information must charge exactly one minute')
    taps(game, 'UASADAD4AUABLU2AA', wait=25)  # street survey, Left → Gebäude
    panel.capture(game, 'Tante Emma')
    panel.text(52, 157, 'Tante Emma Laden', panel.gold, 6)
    panel.text(250, 166, '128', panel.gold, 6)
    panel.text(262, 175, '5', panel.gold, 6)
    panel.text(250, 184, '700', panel.gold, 6)
    taps(game, 'B5', wait=25)
    gx.check(struct.unpack_from('>H', gx.campaign(game), 724)[0] == 992, 'street information charge')
    gx.check(game.screen() == title, 'information route did not return to title')
    print(f'{game.hz} Hz: hotel balance, contact privacy, abilities and street information OK', flush=True)
