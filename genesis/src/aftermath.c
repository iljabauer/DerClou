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

static unsigned short readKey(const char *keys)
{
    unsigned short held = padRead();
    panelMenu(MENU_NORMAL, keys);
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
    static PoliceReport report;
    unsigned char share = game->share;
    if (policeKioskResult(&report, game, &share) != POLICE_ESCAPED) return 0;
    travelScene(LONDON_POLICE_OFFICE);
    panelClear();
    label(1, 0, "FAHNDUNG / POLIZEI", GOLD);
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
        readKey("A Zum Titel");
        return 0;
    }
    label(2, 7, "Matts Anteil nach der Tat:    %", PAPER);
    value(30, 7, share);
    unsigned short key = readKey("A Weiter  START Zum Hehler  B Titel");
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
    minutes += narrativeLocation(LONDON_HOLLAND)->minutes;
    return gameClear(game, share, minutes);
}

int aftermath(GameState *game)
{
    if (!game || !(game->events & GAME_ORGANIZED) || !(game->events & GAME_ESCAPED) || !gameValid(game)) return 0;
    if (!(game->events & (GAME_CLEARED | GAME_SETTLED)) && !inquiry(game)) return 0;
    if (game->loot) settle(game);
    travelScene(LONDON_ROOM);
    for (;;)
    {
        panelClear();
        label(1, 0, "HOTELZIMMER / NACH DEM KIOSK", GOLD);
        label(2, 2, "Bargeld:       $", PAPER);
        value(18, 2, game->money);
        label(2, 3, "Beute:         $", PAPER);
        value(18, 3, game->loot + game->cigars);
        if (game->cigars) label(2, 4, "Zigarren: beim Hehler in London", PAPER);
        label(2, 5, "Fahrer:", PAPER);
        label(11, 5, marketPerson(game->driver)->name, PAPER);
        if (!game->loot) label(2, 7, "Passwort im Londoner Hotelmen" UE ".", PAPER);
        unsigned short key = readKey(game->loot ? "A Hehler  B Titel" : "START London  A Titel");
        if (key & PAD_C) continue;
        if (game->loot && (key & PAD_A))
        {
            settle(game);
            travelScene(LONDON_ROOM);
        }
        else return !game->loot && (key & PAD_START);
    }
}
