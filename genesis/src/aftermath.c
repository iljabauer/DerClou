#include "police.h"
#include "narrative.h"
#include "aftermath.h"
#include "organize.h"
#include "panel.h"
#include "london.h"
#include "travel.h"
#include "streets.h"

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

typedef struct { int quick, response; } Inquiry;

// Fast advance is for the dialogue leading to a decision. Show every
// response and its consequences, including the prison branch.
static int sailor(void *context, const NarrativeEvent *e)
{
    Inquiry *scene = context;
    if (e->kind == NARRATIVE_VISIT) streetBackdrop(e->value);
#ifdef __m68k__
    if (e->kind == NARRATIVE_PICTURE) streetIllustration(e->value);
#endif
    if (e->kind == NARRATIVE_CHOICE)
    {
        scene->quick = 0;
        scene->response = narrativePanel(0, e);
        return scene->response;
    }
    return scene->quick ? 0 : narrativePanel(0, e);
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
    unsigned count = game->replay.count;
    for (unsigned i = 0; i < count; ++i)
    {
        label(4, 3 + i, marketPerson(game->people[i])->name, PAPER);
        value(31, 3 + i, report.people[i].knownToPolice);
    }
    label(2, 3 + count, "Auff" AE "lligkeit des Wagens", PAPER);
    value(31, 3 + count, report.carStrike);
    unsigned row = count == CREW_BURGLARS ? 8 : 7;
    if (report.caught)
    {
        label(2, row, "Matt wurde verhaftet!", GOLD);
        readKey("A Zum Titel");
        return 0;
    }
    label(2, row, "Matts Anteil nach der Tat:    %", PAPER);
    value(30, row, share);
    unsigned short key = readKey("A Weiter  START Zur Wahl  B Titel");
    if (key & PAD_B) return 0;

    // Measured search scene plus the evidence delay. The room event and
    // phone call take 17 and 150 minutes respectively (including AddVTime).
    unsigned short minutes = narrativeScene(NARRATIVE_SEARCH)->minutes + report.minutes;
    travelScene(LONDON_ROOM);
    if (!(key & PAD_START))
    {
        if (!narrativePlay(NARRATIVE_FIRST_JOB, 0, 0, 0) ||
            !narrativePlay(25427968UL, 0, 0, 0)) return 0;
    }
    minutes += narrativeScene(NARRATIVE_FIRST_JOB)->minutes + 130 + narrativeScene(25427968UL)->minutes;
    travelScene(LONDON_HOLLAND);
    Inquiry scene = {key & PAD_START, -1};
    unsigned long next = narrativePlay(25165824UL, 0, sailor, &scene);
    if (!next || next == NARRATIVE_NEW_GAME || scene.response < 0) return 0;
    if (game->opening) game->opening->sailor = scene.response + 1;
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
