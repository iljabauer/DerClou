#include "police.h"
#include "narrative.h"
#include "aftermath.h"
#include "organize.h"
#include "panel.h"
#include "london.h"
#include "travel.h"

static void value(unsigned short x, unsigned short y, unsigned long n)
{
    char digits[11];
    char *end = digits + 10;
    *end = 0;
    do { *--end = '0' + n % 10; n /= 10; } while (n);
    label(x, y, end, GOLD);
}

static unsigned short readKey(void)
{
    panelShow();
    unsigned short held = padRead();
    for (;;)
    {
        unsigned short keys = nextFrame();
        unsigned short pressed = keys & ~held & (PAD_A | PAD_B | PAD_C | PAD_START);
        if (pressed) return pressed;
        held = keys;
    }
}

static int inquiry(GameState *game)
{
    PoliceReport report;
    unsigned char share = game->share;
    if (!policeKioskTeam(&report, game->ticks, game->driver, &share)) return 0;
    travelScene(LONDON_POLICE_OFFICE);
    panelClear();
    label(2, 0, "FAHNDUNG / POLIZEI", GOLD);
    label(2, 2, "Bekanntheitsgrad bei der Polizei", PAPER);
    label(4, 3, marketPerson(MARKET_MATT)->name, PAPER);
    label(4, 4, marketPerson(game->driver)->name, PAPER);
    value(31, 3, report.people[0].knownToPolice);
    value(31, 4, report.people[1].knownToPolice);
    label(2, 5, "Auff" AE "lligkeit des Fiat", PAPER);
    value(31, 5, report.carStrike);
    if (report.caught)
    {
        label(2, 7, "Matt wurde verhaftet!", GOLD);
        label(2, 9, "A Zum Titel", PAPER);
        readKey();
        return 0;
    }
    label(2, 7, "Matts Anteil nach der Tat:    %", PAPER);
    value(30, 7, share);
    label(2, 9, "A Weiter   START Direkt zum Hehler", GOLD);
    unsigned short key = readKey();
    if (key & PAD_B) return 0;

    // Measured search scene plus the evidence delay. The room event and
    // phone call take 17 and 150 minutes respectively (including AddVTime).
    unsigned short minutes = narrativeScene(NARRATIVE_SEARCH)->minutes + report.minutes;
    travelScene(LONDON_ROOM);
    if (!(key & PAD_START))
    {
        narrativePlay(NARRATIVE_FIRST_JOB, 0, 0, 0);
        narrativePlay(25427968UL, 0, 0, 0);
    }
    minutes += narrativeScene(NARRATIVE_FIRST_JOB)->minutes + 130 + narrativeScene(25427968UL)->minutes;
    if (!(key & PAD_START))
    {
        travelScene(LONDON_HOLLAND);
        unsigned long next = narrativePlay(25165824UL, 0, 0, 0);
        if (!next || next == NARRATIVE_NEW_GAME) return 0;
    }
    minutes += narrativeLocation(LONDON_ROOM)->minutes + narrativeScene(25165824UL)->minutes;
    return gameClear(game, share, minutes);
}

int aftermath(GameState *game, Plan *plan)
{
    if (!(game->events & (GAME_CLEARED | GAME_SETTLED)) && !inquiry(game)) return 0;
    if (game->loot)
    {
        gameAdvance(game, narrativeLocation(LONDON_HOLLAND)->minutes);
        settle(game);
    }
    travelScene(LONDON_ROOM);
    int saved = 0;
    for (;;)
    {
        panelClear();
        label(2, 0, "HOTELZIMMER / NACH DEM KIOSK", GOLD);
        label(2, 2, "Bargeld:       $", PAPER);
        value(18, 2, game->money);
        label(2, 3, "Beute:         $", PAPER);
        value(18, 3, game->loot);
        label(2, 5, "Fahrer:", PAPER);
        label(11, 5, marketPerson(game->driver)->name, PAPER);
        if (saved) label(2, 7, "Spielstand gespeichert.", GOLD);
        label(2, 9, game->loot ? "A Hehler   C Sichern   B Titel" : "START London   C Sichern   A Titel", GOLD);
        unsigned short key = readKey();
        if (key & PAD_C) saved = slotMenu(game, plan, 1);
        else if (game->loot && (key & PAD_A))
        {
            settle(game);
            travelScene(LONDON_ROOM);
            saved = 0;
        }
        else return !game->loot && (key & PAD_START);
    }
}
