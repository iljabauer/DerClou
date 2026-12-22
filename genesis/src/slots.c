#include "progress.h"
#include "planfile.h"
#include <genesis.h>
#include "career.h"
#include "audio.h"
#include "panel.h"
#include "save.h"
#include "storage.h"

int slotMenu(GameState *game, Plan *plan, int writing)
{
    u16 held = padRead(), slot = 0;
    bool confirm = FALSE, failed = FALSE, redraw = TRUE;
    while (TRUE)
    {
        if (redraw)
        {
            char number[2] = {'1' + slot, 0};
            panelClear();
            label(2, 1, writing ? "SPIEL SPEICHERN" : "SPIEL LADEN", GOLD);
            label(22, 1, "Platz", PAPER);
            label(28, 1, number, GOLD);
            label(30, 1, "von 3", PAPER);
            bool separate = game && planFilePresent(slot);
            const char *status = confirm ? (separate ? "Spiel und Bandenplan ersetzen?" : "Spielstand " UE "berschreiben?") :
                                 failed ? (writing ? "Schreibfehler" : "Leer oder ung" UE "ltig") :
                                 savePresent(slot) ? "Kiosk / Matt und der Fiat" :
                                 progressPresent(slot) ? "London / Karriere" :
                                 separate ? "Nur Bandenplan" : "Kein g" UE "ltiger Spielstand";
            label(2, 3, status, PAPER);
            label(2, 5, "Oben/Unten   A OK   B Zur" UE "ck", GOLD);
            panelShow();
            redraw = FALSE;
        }
        u16 buttons = nextFrame();
        VDP_setEnable(TRUE);
        u16 pressed = buttons & ~held;
        held = buttons;
        if (pressed & PAD_B) return 0;
        if (pressed & (PAD_UP | PAD_DOWN))
        {
            slot = (slot + ((pressed & PAD_UP) ? STORAGE_SLOTS - 1 : 1)) % STORAGE_SLOTS;
            confirm = failed = FALSE;
            audioClick(FALSE, TRUE);
        }
        else if (pressed & (PAD_A | PAD_START))
        {
            if (writing && !confirm && (savePresent(slot) || progressPresent(slot) ||
                                        (game && planFilePresent(slot)))) confirm = TRUE;
            else if (!writing && careerLoad(slot)) return 2;
            else if (writing ? (game ? saveStore(slot, game, plan) : careerSave(slot)) :
                               saveRestore(slot, game, plan))
            {
                audioClick(FALSE, FALSE);
                return 1;
            }
            else
            {
                failed = TRUE;
                confirm = FALSE;
                audioClick(TRUE, FALSE);
            }
        }
        else continue;
        redraw = TRUE;
    }
}
