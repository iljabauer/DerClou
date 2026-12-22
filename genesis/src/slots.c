#include "progress.h"
#include "planfile.h"
#include <genesis.h>
#include "career.h"
#include "audio.h"
#include "panel.h"
#include "save.h"
#include "storage.h"

enum { EMPTY, BROKEN, KIOSK, CAREER };
typedef struct {
    GameU32 cash;
    u16 minute, count;
    unsigned char kind, events, phase, crew;
} SlotInfo;

static SlotInfo inspect(u16 slot)
{
    // Validate the route just as on load, without borrowing the live editor
    // or putting its 1024 commands on the stack. Only scan on slot changes.
    static Plan route;
    GameState game;
    if (saveRestore(slot, &game, &route))
        return (SlotInfo){.kind = KIOSK, .cash = game.money, .minute = game.minute,
                          .count = route.count, .events = game.events};

    int crew = planFilePresent(slot);
    const Campaign *c = progressPreview(slot);
    if (c) return (SlotInfo){.kind = CAREER, .cash = c->wallet.money, .minute = c->minute,
                             .count = c->burglaries, .phase = c->phase, .crew = crew};
    int empty = storageEmpty(slot, STORAGE_GAME) && (crew || storageEmpty(slot, STORAGE_PLAN));
    return (SlotInfo){.kind = empty ? EMPTY : BROKEN, .crew = crew};
}

static void details(const SlotInfo *info)
{
    static const char *const phases[] = {"London", "Auf der Flucht", "Southampton", "Tower", "Starford"};
    if (info->kind == EMPTY || info->kind == BROKEN)
    {
        label(2, 2, info->kind == BROKEN ? "Spielstand unlesbar" :
                    info->crew ? "Nur Bandenplan" : "Freier Speicherplatz", PAPER);
        return;
    }
    char text[12];
    if (info->kind == CAREER)
    {
        label(2, 2, "Karriere /", PAPER);
        label(13, 2, phases[info->phase], GOLD);
        label(2, 3, "Einbr" UE "che:", PAPER);
        uintToStr(info->count, text, 1);
        label(13, 3, text, GOLD);
    }
    else
    {
        unsigned events = info->events;
        label(2, 2, events & GAME_ADVENTURE ? "Kiosk / Mit Fahrer" : "Kiosk / Solo", PAPER);
        if ((events & GAME_ADVENTURE) && (events & GAME_ESCAPED))
            label(2, 3, events & GAME_SETTLED ? "Beute verkauft" :
                        events & GAME_CLEARED ? "Beim Hehler" : "Fahndung", GOLD);
        else
        {
            label(2, 3, "Plan:", PAPER);
            u16 length = uintToStr(info->count, text, 1);
            label(8, 3, text, GOLD);
            label(9 + length, 3, info->count == 1 ? "Schritt" : "Schritte", PAPER);
        }
    }
    uintToStr(info->minute / 60, text, 2);
    text[2] = ':';
    uintToStr(info->minute % 60, text + 3, 2);
    label(33, 2, text, PAPER);
    // The stored balance is a full 32-bit value; SGDK's uintToStr has a
    // smaller documented range. Right-align the pound sign and all digits.
    GameU32 cash = info->cash;
    char *p = text + sizeof(text) - 1;
    *p = 0;
    do { *--p = '0' + cash % 10; cash /= 10; } while (cash);
    *--p = '$';
    label(38 - (text + sizeof(text) - 1 - p), 3, p, GOLD);
}

static const char *replace(const SlotInfo *info, int kiosk)
{
    if (info->crew)
    {
        if (!kiosk) return "Nur Spiel ersetzen? Plan bleibt.";
        return info->kind == EMPTY ? "Bandenplan ersetzen?" : "Spiel und Bandenplan ersetzen?";
    }
    if (info->kind == KIOSK) return "Kiosk samt Plan ersetzen?";
    if (info->kind == CAREER) return "Karriere ersetzen?";
    return "Unlesbare Daten ersetzen?";
}

int slotMenu(GameState *game, Plan *plan, int writing)
{
    u16 held = padRead(), slot = 0;
    bool confirm = FALSE, failed = FALSE, redraw = TRUE;
    SlotInfo info = inspect(slot);
    while (TRUE)
    {
        if (redraw)
        {
            char number[] = "Platz 1/3";
            number[6] += slot;
            panelClear();
            label(1, 0, !writing ? "SPIEL LADEN" : game ? "KIOSK SPEICHERN" : "KARRIERE SPEICHERN", GOLD);
            label(29, 0, number, PAPER);
            details(&info);
            if (confirm)
            {
                label(1, 4, ">", GOLD);
                label(3, 4, replace(&info, game != 0), GOLD);
            }
            else if (failed) label(2, 4, writing ? "Schreibfehler" : "Kein Spielstand zum Laden", GOLD);
            else if (info.crew)
                label(2, 4, !writing ? "Bandenplan im Planer laden" :
                            game ? "Bandenplan wird ersetzt" : "Bandenplan bleibt erhalten", PAPER);
            const char *keys = "B Zur" UE "ck";
            if (writing || info.kind == KIOSK || info.kind == CAREER)
                keys = confirm ? "A Ersetzen  B Zur" UE "ck" : writing ? "A Sichern  B Zur" UE "ck" : "A Laden  B Zur" UE "ck";
            panelMenu(MENU_SLOT, keys);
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
            info = inspect(slot);
        }
        else if (pressed & (PAD_A | PAD_START))
        {
            if (writing && !confirm && (info.kind != EMPTY || (game && info.crew))) confirm = TRUE;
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
                if (writing) info = inspect(slot); // A partial write may have invalidated either half.
            }
        }
        else continue;
        redraw = TRUE;
    }
}
