"""Controlled GX boundary cases from the V7 'After Maloya' checkpoint."""
import struct
import sys

import cartridge as gx
from d7_gx import details, plan_shop, report, state
from grave import Screen
from kiosk_ui import hud_font
from lookout import held_frame, hud
from longplay import console, taps, world_offset


def run(hz, code):
    for case in ('rest','wait','alarm','broke'):
        with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
            gx.enter(game,code)
            before = gx.campaign(game)
            gx.contact_order(before, gx.MALOYA_ORDER)
            gx.learned(before, (55,30,40,60), 121)
            gx.police_memory(before, 26, 0)
            base,world = game.symbols['campaign'],world_offset(gx.SYMBOLS)
            plan_shop(game)
            if case == 'rest':
                # Inject only Matt's exhaustion during the initial walk.
                for _ in range(2*hz):
                    if game.ticks() >= 4: break
                    game.frames(1)
                assert game.ticks() == 4
                struct.pack_into('=H',game.ram,world+4+40,241)
                tick = game.ticks()+1
                game.frames(9,'c')
                assert game.ticks() == tick
                font = hud_font(gx.ROM,gx.SYMBOLS)
                hud(held_frame(game),font,3,2,'Uff, ich muss eine Pause machen. Bin')
                game.frames(hz,'c')
                assert 2 <= game.ticks()-tick <= 3
                game.frames(5,'x+c')
                game.frames(6,'c')
                frame = held_frame(game)
                hud(frame,font,1,2,str(tick))
                hud(frame,font,12,2,'Matt Stuvysunt')
                hud(frame,font,30,2,'Pause')
                paused = game.ticks()
                frozen = gx.campaign(game)
                game.frames(hz,'c')
                assert game.ticks() == paused
                gx.same_campaign(frozen,gx.campaign(game),'reading rest history')
                game.frames(6,'x+c')
                game.frames(6)
            for _ in range(1000):
                if game.ticks() >= 99: break
                game.frames(1,'c')
            assert game.ticks() in (99,100)
            if case == 'alarm':
                struct.pack_into('=3H',game.ram,world+4+8*42+4,0,33,0x48)
                # D6 slows down even for a silent alarm. Release to rearm.
                game.frames(12,'c')
                assert game.ticks() <= 102
                game.frames(6)
            if case == 'wait':
                # Only change the recorded wait after Justin's last action.
                assert struct.unpack_from('=2H',game.ram,world+4+42+20) == (0,90)
                struct.pack_into('=2H',game.ram,world+4+42+20,0,5000)
            if case == 'broke':
                struct.pack_into('=2H',game.ram,base+512,0,0)
            # Even the failed pursuit starts with a successful building exit.
            gx.replay_emma(game, end=174 if case == 'rest' else 173)
            gx.wait_for_report(game, 60)
            data = state(game,case)
            gx.contact_order(data, gx.MALOYA_ORDER)
            panel = Screen(title)
            panel.capture(game,case)
            panel.heading('FAHNDUNG')
            result = report(game)
            assert data[863] == 1 and data[877] == 2 and data[884] == 1
            if case == 'rest':
                assert game.ticks() == 174 and data[862] == 2 and not data[865]
                assert (result[232],result[268],result[30]) == (26,0,255)
                assert (result[226],result[262],result[25]) == (data[1195],data[1234],data[1267])
                gx.learned(data, (70,40,50,70), 133)
                gx.police_memory(data, 22, 6, seized=True)
                print('Rest at',tick,'history frozen, settlement:',game.ticks(),result[:33].hex(),flush=True)
                details(game,title)
            elif case == 'alarm':
                assert data[862] == 1 and data[865] == 2 and data[1082:] == before[1082:]
                taps(game,'C')
                panel.capture(game,'lost pursuit')
                panel.heading('FLUCHT')
                panel.text(46,157,'Die Polizei hat uns eingeholt!',panel.gold,6)
                taps(game,'B')
            elif case == 'wait':
                status,confessed = result[263:265]
                assert data[1234] == 255 and not (data[851+39//8] & (1 << (39%8)))
                assert (status,confessed,data[865]) == (2,1,2)
                taps(game,'CRRR')
                panel.capture(game,'questioning')
                panel.heading('VERH')
                outcome = 'Geflohen' if status == 1 else 'Gestanden' if confessed else 'Geschwiegen'
                panel.text(178,172,outcome,panel.gold,6)
                print('Justin removed:', outcome, flush=True)
                taps(game,'B')
            else:
                assert data[862] == 2 and data[865] == 3
                assert not any(data[274:278]) and data[1267] == 255 and result[24] == 1
                details(game,title)
            gx.same_campaign(data,gx.campaign(game),'reading terminal report')
            if data[865]:
                taps(game,'A')  # close the police report
                if game.screen() != title:
                    taps(game,'C')  # skip the ending prose
                assert game.screen() == title
            else:
                taps(game,'A7')
                assert gx.campaign(game)[863] == 2
                saved = gx.campaign(game)
                again = gx.password(game)
                assert gx.ALPHABET.index(again[0]) >> 1 == 7
        if case == 'rest':
            with console(gx.CORE,gx.ROM,gx.SYMBOLS,hz) as (game,title):
                gx.enter(game,again)
                gx.same_campaign(saved,gx.campaign(game),'surviving inquiry')
    print(hz,'Hz: injected evidence, pursuit loss, seizure and deadlock passed')


if __name__ == '__main__':
    run(int(sys.argv[1]),sys.argv[2] if len(sys.argv) > 2 else gx.REGISTER)
