#!/usr/bin/env python3
"""C6: play from Victoria, then resume a real room password on fresh GX cores."""
import argparse
from concurrent.futures import ProcessPoolExecutor
import multiprocessing
from pathlib import Path
import struct
import cartridge as gx
from cartridge import check
from crown import addresses
from kiosk_ui import (both_containers, hud_font, job_password, justin_tools, open_door,
                      police_memory, police_pages)
from longplay import console, taps, world_offset
from password_ui import Panel


def history(data, rom, symbols, *, reply=False, sale=False):
    base, = addresses(symbols, 'narrativeScenes')
    table = rom.read_bytes()[base:base+131*22]
    ids = [struct.unpack_from('>I', table, i*22)[0] >> 18 for i in range(131)]
    counts = dict(zip(ids, struct.unpack_from('>131H', data)))
    # C6 SDL pending, both, decline and sell-* end snapshots.
    expected = {8:3, 9:2, 12:1, 14:2, 71:2, 77:6, 80:2, 81:1, 82:1,
                85:1, 86:1, 91:1, 92:1, 95:1, 97:1, 120:1, 177:1}
    if reply:
        expected.update({8:4, 71:3, 77:7, 96:1})
    if sale:
        expected.update({68:1, 77:8})
    actual = {k:v for k,v in counts.items() if v}
    check(actual == expected, f'departures: {actual.items() ^ expected.items()}')


def balance(data, wallet, gross, net, cash, cigars):
    actual = struct.unpack_from('>3I', data, 512)
    check(actual == (wallet, gross, net), f'wallet, stolen and Matt: {actual}')
    loot = list(struct.unpack_from('>49I', data, 524))
    check((loot[2], loot[10], sum(loot)) == (cash,cigars,cash+cigars), f'loot: {loot}')


def police(game, symbols, case, ticks, panel, share, loot):
    # 68000 PoliceReport: 55 three-byte clocks, then word-aligned evidence.
    # Compare every SDL trail. The cartridge's own delays use the live RNG.
    offset, = [a & 65535 for a in addresses(symbols,'report') if a & 0xff0000 == 0xff0000]
    game.symbols['report'] = offset
    data = gx.ram_bytes(game,'report',270)
    expected,delays = {
        'register': (((41,0,39,26),(0,0,0,0)), (3,4,60,60,60)),
        'axe': (((0,23,0,7),(19,0,46,21)), (5,9,4)),
        'both': (((36,0,46,27),(0,31,0,10)), (5,3))
    }[case]
    check(struct.unpack_from('>I',data)[0] == ticks//3, 'elapsed seconds')
    # Register: the police spend three hours searching and miss the Fiat.
    strike = 255 if case == 'register' else 90
    hours = 3 if case == 'register' else 0
    effective = 61 if case == 'register' else 63
    check(data[22:26] == bytes([2,0,0,strike]), 'escape, arrest, seizure or Fiat strike')
    check(data[26:31] == bytes([0,hours,0,effective,50]), 'pursuit, search or old Fiat strike')
    check(data[31:33] == bytes([1,len(delays)]) and
          tuple(data[33:33+3*len(delays):3]) == delays, 'investigation clock')
    roster = (9801,9840)
    recognition = tuple(row[3] for row in expected)
    trails = [(*row[:3],0,0,0,0) for row in expected]
    for i, trail in enumerate(trails):
        actual = struct.unpack_from('>7IB',data,198+36*i)
        check(actual == (*trail,recognition[i]), f'actor {i} evidence: {actual}')
        check(data[232+36*i] == 0, f'actor {i} prior recognition')
    police_memory(gx.campaign(game), roster, recognition, 15, strike)
    if panel:
        police_pages(game, panel, roster, recognition, 15, strike, share, loot, hours=hours,
                     trails=trails, effective=effective, minutes=sum(delays))
        check(gx.ram_bytes(game,'report',270) == data, 'details changed the investigation')
    print(f'{game.hz} Hz: {case} recognition {expected[0][3]}/{expected[1][3]}, '
          f'Fiat strike {strike}, delays {delays}', flush=True)


def start(game, rom, symbols, case, inspect_report=None, *, panel=None):
    world, glyphs = world_offset(symbols), hud_font(rom,symbols)
    if case == 'both':
        plan = both_containers(game,world,glyphs)
        plan.route('L5D37L23',270)
        plan.route('CA',0)
        plan.wait(180)
        ticks, share, money, cash, cigars = 271,63,12,280,100
        counters = (144,0,126), (0,180,0)
    elif case == 'register':
        plan = open_door(game,world,glyphs)
        plan.route('U32R5A2L5D37L23',214)
        ticks, share, money, cash, cigars = 215,62,12,190,0
        counters = (130,0,84), (0,0,0)
    else:
        plan = justin_tools(game,world,glyphs,reopen=True)
        plan.route('AL5D37L13',293)
        ticks, share, money, cash, cigars = 294,61,11,190,0
        counters = (0,180,0), (110,0,183)
    before = gx.campaign(game)
    taps(game,'SSB')  # preview, commit prompt, cancel prompt
    gx.same_campaign(before,gx.campaign(game),'review')
    taps(game,'SA')  # commit from preview
    charged = gx.arrival(game,656,0x10a75839,day=712897,money=money)
    for _ in range(500):
        game.frames(16,'c')
        if plan.ticks() >= ticks:
            break
    check(plan.ticks() == ticks, f'{case}: expected escape tick {ticks}, got {plan.ticks()}')
    gx.same_campaign(charged, gx.campaign(game), f'{case}: before the inquiry')
    gx.wait_for_report(game, 80)  # 211 precedes the inquiry and its evidence
    plan.expect(ticks)
    for i,expected in enumerate(((44,174),(64,174))):
        check(struct.unpack_from('=2H',game.ram,world+32+42*i)==expected,'car position')
    for i, times in enumerate(counters):
        plan.totals(i,*times)
    police(game,symbols,case,ticks,panel,share,cash+cigars)
    inquiry = gx.campaign(game)
    gx.contact_order(inquiry, gx.KIOSK_ORDER)
    locks = {'register': 55, 'axe': 50, 'both': 59}[case]
    check(inquiry[1082:1086] == bytes([locks,30,40,60]) and inquiry[1162] == 121,
          f'{case}: Matt or Justin did not learn from the live job')
    check(inquiry[861:866] == bytes([share,1,0,0,0]), f'{case}: inquiry {inquiry[861:866]}')
    balance(inquiry,money,0,0,cash,cigars)
    if inspect_report:
        inspect_report(game)
    taps(game,'ASS')  # close Fahndung; fast advance job-one and the phone call
    data = gx.campaign(game)
    gx.contact_order(data, gx.KIOSK_ORDER)
    check(data[1195:1280] == inquiry[1195:1280], 'lost police memory during the call')
    history(data,rom,symbols)
    balance(data,money,0,0,cash,cigars)
    check(data[873:885] == bytes([1,2,0,0,0,1,0,0,0,0,0,0]), 'invented sailor or sale')
    check(data[861:866] == bytes([share,1,1,0,0]), 'share or checkpoint')
    check(data[730:732] == bytes([0,1]) and data[437] == 7, 'kiosk, Justin availability')
    day, minute = struct.unpack_from('>IH',data,720)
    check(day == 712897 and minute == struct.unpack_from('>H',inquiry,724)[0]+167, 'phone clock')
    print(f'{game.hz} Hz: {case} {ticks} ticks, {share}%, £{cash}/£{cigars}, '
          f'room {minute}, RNG {data[886:890].hex()}', flush=True)
    minute, rng = {'register': (1067,0x4b29234a), 'axe': (898,0xfba81b2d),
                   'both': (888,0x16330e8e)}[case]
    gx.arrival(game,minute,rng,day=712897,money=money)
    return job_password(game), data


def resume(args, save, branch):
    core,rom,symbols,hz = args
    with console(*args) as (game,title):
        code, before = save
        gx.enter(game,code)
        gx.same_campaign(before,gx.campaign(game),'cold restore')
        if branch == 'verify':
            return
        taps(game,'DAAS')  # London -> Holland -> fast-forward Gludo
        # The street above the dialogue keeps animating while input is idle.
        def panel():
            return game.screen()[144*320*game.pixel_size:]
        question = panel()
        ask = gx.campaign(game)
        for key in 'CS':
            taps(game,key)
            gx.same_campaign(ask,gx.campaign(game),f'{key} at sailor choice')
            check(question == panel() and not ask[877], f'{key} answered the sailor')
        taps(game,'BC')  # B replays without another departure; C stops at the decision
        gx.same_campaign(ask,gx.campaign(game),'sailor replay')
        check(question == panel(),'B changed the question')
        if branch == 'show':
            taps(game,'AB')  # B can dismiss Gludo's reply but cannot retract the decision
            scene = Panel(title)
            scene.capture(game, 'prison')
            scene.text(80,159,'Im Laufe meines',scene.paper,6)
            taps(game,'A')
            scene.capture(game, 'monastery')
            scene.text(80,159,'Tja, dies war die beste',scene.paper,6)
            taps(game,'C')
            check(game.screen()==title, 'show goods: expected title after prison and monastery')
            data = gx.campaign(game)
            gx.contact_order(data, (21, *gx.KIOSK_ORDER))
            check(data[865]==2 and data[877]==1 and data[884]==0,'show goods ending')
            check(struct.unpack_from('>IH',data,720)==(719792,925),'show goods clock')
            print(f'{hz} Hz: sailor show -> prison, monastery, title',flush=True)
            return
        taps(game,'DAA')
        gx.contact_order(gx.campaign(game), (21, *gx.KIOSK_ORDER))
        check(gx.campaign(game)[877]==2,'denial missing')
        if branch != 'keep':
            taps(game,'D3ADADA')  # Maloya, request quotes
            for item in ('cash','cigars'):
                taps(game,'AA' if branch in ('sell',item) else 'ADA')
            taps(game,'BUA')
        taps(game,'AAB')
        after = gx.campaign(game)
        # Asking Maloya for a quote introduces him even if both bids are declined.
        gx.contact_order(after, gx.MALOYA_ORDER[1:] if branch == 'keep' else gx.MALOYA_ORDER)
        check(after[1195:1280] == before[1195:1280], 'police memory changed during trade')
        history(after,rom,symbols,reply=True,sale=branch!='keep')
        cash = 0 if branch in ('sell','cash') else 280
        cigars = 0 if branch in ('sell','cigars') else 100
        gross,net = struct.unpack_from('>II',after,516)
        amounts = {'cash':(261,164), 'cigars':(93,58), 'sell':(354,222)}
        check((gross,net) == amounts.get(branch,(0,0)), 'dealer prices')
        sold = branch not in ('keep','decline')
        check(bool(net)==sold and after[884]==int(sold),'sale state')
        balance(after,12+net,gross,net,cash,cigars)
        minute = struct.unpack_from('>H',after,724)[0]
        check(minute == (936 if branch=='keep' else 969),'trip time')
        check(after[886:890].hex() == ('cfcd5cb9' if branch=='keep' else 'ada3b21c'),'trip RNG')
        code = job_password(game)
        taps(game,'B')
        check(game.screen()==title,'hotel did not return to title')
        print(f'{hz} Hz: {branch}, minute {minute}, gross £{gross}, net £{net}, '
              f'unsold £{cash}/£{cigars}, RNG {after[886:890].hex()}',flush=True)
        return code,after


def cold(args,save,branch):
    with ProcessPoolExecutor(1,mp_context=multiprocessing.get_context('spawn')) as pool:
        return pool.submit(resume,args,save,branch).result()


def run(args):
    with console(*args) as (game,title):
        for case in ('register','axe','both'):
            save = start(game,args[1],args[2],case,panel=Panel(title))
            taps(game,'B')
            check(game.screen()==title,'failed to return from hotel')
    print(f'Pending password: {save[0]}',flush=True)
    sales = {}
    for branch in ('show','keep','decline','cash','cigars','sell'):
        result = cold(args,save,branch)
        if result:
            cold(args,result,'verify')
            sales[branch] = struct.unpack_from('>II', result[1],516)
    check(sales['keep']==sales['decline']==(0,0),'unaccepted payment')
    for item in ('cash','cigars'):
        gross,net = sales[item]
        check(net == gross*63//100, f'{item} rounding')
    gross,net = sales['sell']
    first = sales['cash'][0]
    check(net == sales['cash'][1] + (gross-first)*63//100, 'per-item payout')
    print('All cold restores matched, including choice, history, RNG and placements.',flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hz',type=int,choices=(50,60),default=60)
    parser.add_argument('--core',type=Path,default=gx.CORE)
    parser.add_argument('--rom',type=Path,default=gx.ROM)
    parser.add_argument('--symbols',type=Path,default=gx.SYMBOLS)
    opts = parser.parse_args()
    run((opts.core.resolve(),opts.rom.resolve(),opts.symbols.resolve(),opts.hz))
