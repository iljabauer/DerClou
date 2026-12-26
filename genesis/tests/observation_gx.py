#!/usr/bin/env python3
"""Standalone six-button checks from historical passwords, independent of a campaign run."""

import argparse

import cartridge as gx
from cartridge import check
from crown import SOUTHAMPTON, tower_plan
from grave import Screen
from longplay import console, taps, world_offset
from observation_ui import (CampaignClock, full_day, home_from_emma, interior, london,
                            observe_target, state, tower, watch)
from password_ui import V2_LATE


# Fixed B6 street and V1 London fixtures. The second Palace fixture was made
# by decoding WALK, campaignRetain(CAMPAIGN_DOCUMENT, 0), campaignHotel,
# then passwordEncode. Only the pad is used to enter them on the cartridge.
B6 = ('GJAHCH5HBRFAKAANSDNBECE2E2W43HBJFJKLPQEAKZBJ5WV6NK8AEBKF2ALUAFRC'
      'BPY5VUSX3GKSE4EKBPNQL6TV4XGHRPVLTM2GSDKQGUK2RAYJ')
WALK = 'DSMCABVBVZ5S5JF6ZXHNNV8CBCUMSCABUSUAP2T4A9JUAFEYAWJB9634V3Y2SA6Z'
PLANS = ('HSMCABVB36P53ZEAAAAAWAAAAAAAAAACABJEAAXFFJFFAAEAAAAF6ZXHNN3RS7M8CBCU'
         'MSCABUSUAP2T4A9JUAFEYAWSH9AZX96CWA99C7E5DT8LPHNXEJMCFDW368V6HW5NJARX')


def palace(game, title, plans):
    gx.enter(game, PLANS if plans else WALK)
    taps(game, 'DAADAD4A')
    expected = (255, 5, 1, 0) if plans else (0, 0, 0, 0)
    check(state(game, 832)[2:] == expected, 'wrong Palace fixture')
    panel = Screen(title)
    panel.capture(game, 'Palace exterior')
    panel.heading('Buckingham Palace')
    before = gx.campaign(game)
    taps(game, 'UA')
    panel.capture(game, 'guard refusal')
    panel.text(80, 160, 'Oops, ein ernst aussehender Wächter', panel.paper, 6)
    gx.same_campaign(before, gx.campaign(game), 'Palace refusal')
    taps(game, 'A')
    panel.capture(game, 'back outside')
    panel.heading('Buckingham Palace')
    gx.same_campaign(before, gx.campaign(game), 'leaving the refusal')
    print(f'{game.hz} Hz: Palace plans={plans}, guard refusal, unchanged {state(game, 832)}', flush=True)


def fresh(game, title, reports):
    panel = Screen(title)
    if reports in (15, 16):
        # Juwelier gives eight points per report, so the exact boundary is reachable.
        gx.enter(game, WALK)
        taps(game, 'DAADAR2D3A')
        offset, first, gain = 736, 1340, 8
        minutes = 361 if reports == 15 else 402
        check(state(game, offset) == (712901, 1251, 0, 0, 0, 0), 'expected a fresh Juwelier')
        panel.capture(game, 'Juwelier exterior')
        panel.heading('Juwelier')
    else:
        gx.enter(game, B6)
        taps(game, 'DAADA4D4A')
        offset, first, gain = 732, 950, 10
        minutes = 491 if reports == 12 else 552
        check(state(game, offset) == (712897, 949, 0, 0, 0, 0), 'expected a fresh Tante Emma')
    if not reports:
        taps(game, 'C8')
        expected = CampaignClock(game)
        taps(game, 'UA')
        panel.capture(game, 'first of six patrols before 05:30')
        panel.text(40, 169, '23:59', panel.gold, 6)
        taps(game, 'BA')
        watch(expected, 732, 330, minutes=0, knowledge=60)
        expected.verify(game, 'B stopped the initial search after all patrols')
        print(f'{game.hz} Hz: B at 23:59 through six patrols: {state(game)}', flush=True)
        return
    expected = CampaignClock(game)
    taps(game, f'UAA{reports-1}BA')
    watch(expected, offset, first, minutes=minutes, knowledge=reports*gain)
    expected.verify(game, f'B on report {reports}')
    result = state(game, offset)
    if offset == 732:
        home_from_emma(game, 'UA')
    else:
        taps(game, 'UAR2UAAAB')
    before = gx.campaign(game)
    taps(game, 'UAA')
    heading = 'HINWEIS' if result[2] < 128 else 'ORGANISATION'
    panel.capture(game, heading)
    panel.heading(heading)
    gx.same_campaign(before, gx.campaign(game), 'ordinary planning gate')
    print(f'{game.hz} Hz: {reports} reports {result} → {heading}', flush=True)


def tower_menu(game, title):
    gx.enter(game, V2_LATE)
    expected = CampaignClock(game)
    panel = Screen(title)
    taps(game, 'U2AA')  # Information → Allgemeines
    panel.capture(game, 'Tower information')
    panel.text(52, 157, 'Matt Stuvysunt', panel.gold, 6)
    expected.draw(120)
    taps(game, 'B2D2')
    expected.verify(game, 'Tower Information')
    taps(game, 'D2')
    team = game.screen()
    taps(game, 'A')
    check(game.screen() != team, 'Tower team did not open')
    taps(game, 'BDA')  # Zeit verbringen
    panel.capture(game, 'Tower time menu')
    panel.heading('SOUTHAMPTON', x=40)  # centred speech panel without a portrait
    taps(game, 'B')
    expected.verify(game, 'Tower Team and cancelled time menu')
    taps(game, 'AA')  # Spazieren gehen
    minutes = 180 + expected.draw(120)
    for _ in range(minutes):
        expected.advance(1)
    expected.verify(game, 'Tower walk')
    code = gx.password(game)
    taps(game, 'B')
    gx.enter(game, code)
    expected.verify(game, 'Tower walk restore')
    taps(game, 'B')
    check(game.screen() == title, 'Tower walk did not return to title')
    print(f'{game.hz} Hz: Tower Information, Team, cancel, {minutes}-minute walk and restore')


def direct(game):
    gx.enter(game, SOUTHAMPTON)
    before = gx.campaign(game)
    check(before[800:804] == bytes([0, 0, 1, 0]), 'expected Tower assignment without knowledge')
    plan = tower_plan(game, world_offset(gx.SYMBOLS))
    before = gx.campaign(game)
    plan.wait(180)
    taps(game, 'SS')
    plan.expect(0)
    gx.same_campaign(before, gx.campaign(game), 'direct Tower review')
    taps(game, 'A')
    game.frames(game.hz)
    tick = plan.ticks()
    check(0 < tick < 180, 'Tower did not start')
    game.tap('b', wait=game.hz)
    check(tick < plan.ticks() < 180, 'B interrupted committed Tower playback')
    gx.same_campaign(before, gx.campaign(game), 'direct Tower playback')
    print(f'{game.hz} Hz: Tower at zero, Start Start A, live B ignored: {tick} → {plan.ticks()}', flush=True)


def run(hz):
    def session():
        return console(gx.CORE, gx.ROM, gx.SYMBOLS, hz)

    for plans in (False, True):
        with session() as (game, title):
            palace(game, title, plans)
    for reports in (0, 12, 13, 15, 16):
        with session() as (game, title):
            fresh(game, title, reports)
    with session() as (game, title):
        london(game, B6, title)
        full_day(game, B6, title)
        interior(game, B6, title)
        gx.enter(game, B6)
        taps(game, 'DAADA4D4A')
        strike = observe_target(game, 509001)
        print(f'{hz} Hz: full knowledge from a fresh target, strike {strike}', flush=True)
    with session() as (game, title):
        tower_menu(game, title)
        tower(game, SOUTHAMPTON, title)
        direct(game)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz', type=int, choices=(50, 60))
    args = parser.parse_args()
    for rate in ([args.hz] if args.hz else (60, 50)):
        run(rate)
