"""D3 V5 to D7 V6 without introductions; D7 V6 to E1 V7 with two new contacts."""
import sys

import cartridge as gx
from d7_gx import details, plan_shop, report, state
from longplay import console, taps
from settlement_ui import balance


OLD = ('LJAGELT5BWFAKAANSD2AAYAWSJSPE2W3MGZSACE5KG7HBJFJKLPQEAK29BAK8AGSJFEZABM2SMQSY'
       'GMMQJ7PZFT7KVLJW4TPW32K49RLWLBMJJ4LBWUQD2CADQHTJHUQ8JKR')
V6_PENDING = ('NJAFFUUJ4LFABAAESDEBKATA4KUUPRAADKYUP4QCSUW46JAVSXSGJAAAD6APASLKQAJJ'
              'Z2VNGHTKW8CXSBM2SYCHSY8HXGPKCVLFYVHBHJFRP48XJWCJL4CGGLVUPFAXXKE6HSEAG6RCSRE76SJAPAZR8EK')


def run(hz):
    with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
        gx.enter(game,OLD)
        data = state(game,'V5 Maloya')
        gx.arrival(game,1148,0x88a8ec34,day=712897,money=129)
        assert (data[1082],data[1162],data[1195],data[1234],data[1267]) == (55,121,0,0,50)
        gx.contact_order(data, ())
        plan_shop(game)
        gx.replay_emma(game)
        gx.wait_for_report(game, 60)
        r = report(game)
        data = state(game,'Legacy inquiry')
        gx.arrival(game,1241,0x0105030f,day=712917,money=129)
        assert (r[232],r[268],r[30]) == (0,0,50)
        gx.learned(data, (70,40,50,70), 133)
        assert (data[1195],data[1234],data[1267]) == (r[226],r[262],r[25])
        assert not r[24] and any(data[274:278])
        assert (r[226],r[262],r[25]) == (21,6,90)
        assert not any(r[218:222]+r[254:258])
        details(game,title)
        taps(game,'A7')
        after = state(game,'Legacy milestone')
        gx.arrival(game,1260,0xca45eb22,day=712917,money=129)
        balance(after,129,190,117,128,0)
        gx.contact_order(after, ())
        code = gx.password(game)
        assert gx.ALPHABET.index(code[0]) >> 1 == 6
        print('V5 to V6:',code,flush=True)
    with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
        gx.enter(game,code)
        gx.same_campaign(after,gx.campaign(game),'restoring first police history')
    print(hz,'Hz: D3 V5 import, first V6 inquiry and cold restore passed')
    with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
        gx.enter(game,V6_PENDING)
        before = gx.campaign(game)
        gx.contact_order(before, ())
        gx.learned(before, (55,30,40,60), 121)
        gx.police_memory(before, 26, 0)
        taps(game,'DAASDAA')
        gx.contact_order(gx.campaign(game), (21,))
        taps(game,'D3ADADAAABUAAAB')
        sold = state(game,'Maloya after V6')
        gx.contact_order(sold, (13,21))
        gx.same_campaign(before[1082:1280], sold[1082:1280], 'legacy police and skills')
        partial = gx.password(game)
        assert gx.ALPHABET.index(partial[0]) >> 1 == 7 and partial != gx.REGISTER
        taps(game,'B')
        gx.enter(game,gx.REGISTER)
        gx.same_campaign(sold[:1280], gx.campaign(game)[:1280], 'legacy sale before contact order')
    with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
        gx.enter(game,partial)
        gx.same_campaign(sold,gx.campaign(game),'restoring partial introduction order')
    print(hz,'Hz: V6 to V7 with only two introductions:',partial)


if __name__ == '__main__':
    run(int(sys.argv[1]))
