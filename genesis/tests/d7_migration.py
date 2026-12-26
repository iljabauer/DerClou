"""Re-enter a D3 V5 register password after Maloya. Finish a new D1 watch and job."""
import sys

import cartridge as gx
from d7_gx import details, plan_shop, report, state
from longplay import console, taps
from settlement_ui import balance


OLD = ('LJAGELT5BWFAKAANSD2AAYAWSJSPE2W3MGZSACE5KG7HBJFJKLPQEAK29BAK8AGSJFEZABM2SMQSY'
       'GMMQJ7PZFT7KVLJW4TPW32K49RLWLBMJJ4LBWUQD2CADQHTJHUQ8JKR')


def run(hz):
    with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
        assert gx.enter(game,OLD) == OLD
        data = state(game,'V5 Maloya')
        gx.arrival(game,1148,0x88a8ec34,day=712897,money=129)
        assert (data[1082],data[1162],data[1195],data[1234],data[1267]) == (55,121,0,0,50)
        plan_shop(game)
        game.frames(260,'c')
        game.frames(60)
        r = report(game)
        data = state(game,'Legacy inquiry')
        gx.arrival(game,1241,0x0105030f,day=712917,money=129)
        assert (r[232],r[268],r[30]) == (0,0,50)
        assert (data[1082],data[1162]) == (70,133)
        assert (data[1195],data[1234],data[1267]) == (r[226],r[262],r[25])
        assert not r[24] and any(data[274:278])
        assert (r[226],r[262],r[25]) == (21,6,90)
        assert not any(r[218:222]+r[254:258])
        details(game,title)
        taps(game,'A7')
        after = state(game,'Legacy milestone')
        gx.arrival(game,1260,0xca45eb22,day=712917,money=129)
        balance(after,129,190,117,128,0)
        code = gx.password(game)
        assert gx.ALPHABET.index(code[0]) >> 1 == 6
        print('V5 to V6:',code,flush=True)
    with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
        gx.enter(game,code)
        gx.same_campaign(after,gx.campaign(game),'restoring first police history')
    print(hz,'Hz: D3 V5 import, first V6 inquiry and cold restore passed')


if __name__ == '__main__':
    run(int(sys.argv[1]))
