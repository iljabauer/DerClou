"""D1–D7 and E1: two real commitments with and without a V7 cold restore in GX."""
from hashlib import sha256
import struct
import sys

import cartridge as gx
from crown import addresses
from grave import Screen
from longplay import console, taps
from phone_ui import rehire
from observation_ui import observe_target, home_from_emma
from settlement_ui import start, balance, history


def report(game):
    offset, = [a & 65535 for a in addresses(gx.SYMBOLS,'report') if a & 0xff0000 == 0xff0000]
    game.symbols['report'] = offset
    return gx.ram_bytes(game, 'report', 342)


def state(game, label):
    data = gx.campaign(game)
    print(label, struct.unpack_from('>IH',data,720), data[886:890].hex(),
          'wallet', struct.unpack_from('>III',data,512), 'progress', list(data[861:866]),
          'Matt/Justin/Fiat', [data[i] for i in (1195,1234,1267)],
          'locks/driver',data[1082],data[1162],
          'introductions',list(data[1280:1337].rstrip(b'\0')),flush=True)
    return data


def details(game, title):
    before = gx.campaign(game)
    frozen = report(game)
    panel = Screen(title)
    initial = game.screen()
    panel.capture(game, 'summary')
    panel.heading('FAHNDUNG')
    # Compare visible values with the frozen inquiry, including the last
    # two trail rows (the panel displays photos before files).
    panel.text(196, 188, str(frozen[226]), panel.gold, 6)
    for key, name in zip('CRRRR', ['FLUCHT', 'Matt Stuvysunt', 'Justin White', 'VERH', 'WAGENSUCHE']):
        taps(game, key)
        panel.capture(game, name)
        panel.heading(name)
        if name in ('Matt Stuvysunt', 'Justin White'):
            base = 198 if name == 'Matt Stuvysunt' else 234
            change = f'{frozen[base+34]:<4}-> {frozen[base+28]}'
            x = 288 - 8*((len(change)*6+7)//8)
            panel.text(x, 145, change, panel.paper, 6)
            trails = struct.unpack_from('>7I', frozen, base)
            for row, index in enumerate((0,1,2,3,4,6,5)):
                panel.text(196, 156+8*row, str(trails[index]), panel.gold, 6)
        elif name == 'WAGENSUCHE':
            for row, index in ((1,30), (2,29), (3,27), (5,25)):
                panel.text(196, 157+9*row, str(frozen[index]), panel.gold, 6)
    taps(game, 'RLB')
    assert game.screen() == initial and frozen == report(game)
    gx.same_campaign(before, gx.campaign(game), 'reading police details')


def plan_shop(game):
    order = gx.campaign(game)[1280:1337]
    rehire(game)
    gx.arrival(game,1152,0x3d901344,day=712897,money=129)
    taps(game,'DAADAD4A')
    strike = observe_target(game,509001)
    home_from_emma(game,'UA')
    taps(game,'U')
    data = state(game,'Observed, strike '+str(strike))
    assert data[1280:1337] == order  # Justin is already known, even on legacy imports.
    assert strike == 225 and data[732:736] == bytes([255,strike,1,0])
    gx.arrival(game,1378,0x5dc0dda6,day=712898,money=129)
    taps(game, 'A6S')
    taps(game, 'CACDR3ACAR19U4AU2R10U9A2DL10D14L19', wait=12)
    taps(game, 'SSA', wait=12)
    committed = state(game,'Committed')
    assert committed[1280:1337] == order
    gx.arrival(game,1171,0x5f52e134,day=712917,money=129)


def second(game, title, display):
    plan_shop(game)
    gx.replay_emma(game)
    gx.wait_for_report(game, 60)
    data = state(game, 'Tante Emma report')
    result = report(game)
    gx.arrival(game,45,0xf08d3559,day=712918,money=129)
    assert game.ticks() == 173 and data[861:866] == bytes([66,2,1,0,0])
    assert (result[232],result[268],result[30]) == (26,0,255)
    assert (result[226],result[262],result[25]) == (data[1195],data[1234],data[1267])
    assert result[24] == 1 and not any(data[274:278])
    assert (result[27],result[29],result[25]) == (4,255,255)
    assert result[32] == 7 and tuple(result[33:54:3]) == (6,4,7,60,60,60,60)
    assert struct.unpack_from('>7IB',result,198) == (27,0,38,0,0,5,0,23)
    assert struct.unpack_from('>7IB',result,234) == (0,19,0,0,0,0,0,6)
    print('173 ticks, paper 5/0, four-hour search, Fiat seized',flush=True)
    gx.learned(data, (70,40,50,70), 133)
    gx.police_memory(data, 23, 6, seized=True)
    gx.contact_order(data, gx.MALOYA_ORDER)
    if display:
        details(game, title)
    taps(game, 'A7')
    after = state(game, 'Tante Emma milestone')
    assert after[862:866] == bytes([2,2,0,0])
    gx.arrival(game,64,0x0aa462a3,day=712918,money=129)
    balance(after,129,190,117,128,0)
    gx.same_campaign(data[1082:], after[1082:], 'skills, police and contacts after report')
    return after, gx.checkpoint(game, gx.EMMA, 'Tante Emma'), result


def run(hz):
    def boot():
        return console(gx.CORE, gx.ROM, gx.SYMBOLS, hz)
    with boot() as (game,title):
        def inspect(g):
            gx.arrival(g, 900, 0x29146331, day=712897, money=12)
            r = report(g)
            assert (r[24],r[25],r[27],r[30]) == (0,255,3,50)
            details(g,title)
        pending, room = start(game,gx.ROM,gx.SYMBOLS,'register',inspect)
        print('Pending:',pending,flush=True)
        state(game, 'Kiosk pending sailor')
        gx.arrival(game, 1067, 0x4b29234a, day=712897, money=12)
        assert [room[i] for i in (1195,1234,1267)] == [26,0,255]
        assert pending == gx.PENDING and gx.ALPHABET.index(pending[0]) >> 1 == 7
        gx.contact_order(room, gx.KIOSK_ORDER)
        taps(game,'DAAS')
        question = gx.campaign(game)
        # Ignore the animated street above the dialogue.
        top = 144 * 320 * game.pixel_size
        prompt = game.screen()[top:]
        for keys in ('C', 'S', 'BS'):
            taps(game,keys)
            gx.same_campaign(question,gx.campaign(game),'skip or replay sailor question')
            assert game.screen()[top:] == prompt
        taps(game,'DAA')
        assert gx.campaign(game)[877] == 2
        taps(game,'D3ADADAA')
        balance(gx.campaign(game),12,0,0,190,0)
        taps(game,'ABUAAAB')
        sold = state(game, 'Maloya')
        history(sold,gx.ROM,gx.SYMBOLS,reply=True,sale=True)
        gx.arrival(game,1148,0x88a8ec34,day=712897,money=129)
        balance(sold,129,190,117,0,0)
        gx.contact_order(sold, gx.MALOYA_ORDER)
        code = gx.checkpoint(game, gx.REGISTER, 'Maloya')
        print('After Maloya:',code,flush=True)
        taps(game,'U')  # the London trip left the cursor on the second row
        expected, code2, first_report = second(game,title,True)
        print('After Emma:',code2,flush=True)
    with boot() as (game,title):
        gx.enter(game,code,typo=True)
        gx.same_campaign(sold,gx.campaign(game),'cold after Maloya')
        assert gx.campaign(game)[1082:1195] == room[1082:1195]
        assert gx.campaign(game)[1195:1280] == room[1195:1280]
        actual, repeated, second_report = second(game,title,False)
        gx.same_campaign(expected,actual,'cold replay of Tante Emma')
        assert first_report == second_report and code2 == repeated
    with boot() as (game,title):
        gx.enter(game,code2)
        gx.same_campaign(expected,gx.campaign(game),'cold after Tante Emma')
        taps(game,'B')
        assert game.screen() == title
    with boot() as (game,title):
        gx.enter(game,pending)
        gx.same_campaign(room,gx.campaign(game),'cold before sailor')
        taps(game,'DAASABC')  # confirm, try to back out, skip the ending prose
        after = gx.arrival(game,1104,0x6cb40574,day=719792,money=12)
        assert game.screen() == title and after[877] == 1 and after[865] == 2
        gx.contact_order(after, (21, *gx.KIOSK_ORDER))
        gx.same_campaign(room[1082:1280], after[1082:1280], 'training and police after prison')
    print(hz, 'Hz: direct/cold identical, both sailor choices; lengths', len(pending),len(code),len(code2),
          sha256((pending+code+code2).encode()).hexdigest())


if __name__ == '__main__':
    run(int(sys.argv[1]))
