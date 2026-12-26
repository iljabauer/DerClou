#include "police_ui.h"
#include "panel.h"

static void number(unsigned x, unsigned y, uint32_t value)
{
    char text[11], *p = text + sizeof text;
    *--p = 0;
    do { *--p = '0' + value % 10; value /= 10; } while (value);
    label(x, y, p, GOLD);
}

static void field(unsigned y, const char *name, uint32_t value)
{
    label(2, y, name, PAPER);
    number(27, y, value);
}

static const char *flight(const PoliceReport *r)
{
    if (!r->timeLeft) return "Die Polizei hat uns umstellt!";
    if (r->escape != POLICE_ESCAPED) return "Die Polizei hat uns eingeholt!";
    if (r->pursuit) return "Verfolger abgesch" UE "ttelt.";
    return r->flags & POLICE_EMERGENCY ? "Notflucht ohne Verfolgung." : "Unbemerkt entkommen.";
}

static const char *vehicle(const PoliceReport *r)
{
    if (r->protectedCar) return "Keine Suche nach dem Jaguar.";
    if (r->carFound) return "Wagen beschlagnahmt!";
    return r->carHours ? "Wagen erkannt, nicht gefunden." : "Wagen nicht erkannt.";
}

static void summary(const PoliceReport *r, uint32_t haul, unsigned share, int deadlock)
{
    label(1, 0, "FAHNDUNG / ERGEBNIS", GOLD);
    label(2, 2, flight(r), GOLD);
    field(3, "Einbruch (Sek.)", r->seconds);
    if (r->escape == POLICE_ESCAPED)
    {
        field(4, "Beute ($), unverkauft", haul);
        field(5, "Matts Anteil (%)", share);
        field(6, "Verdacht gegen Matt", r->people[0].knownToPolice);
        label(2, 7, vehicle(r), PAPER);
    }
    if (r->caught) label(2, 8, "Matt wurde verhaftet!", GOLD);
    else if (deadlock) label(2, 8, "Kein Geld f" UE "r einen neuen Wagen.", GOLD);
    else field(8, "Ermittlungen (Min.)", r->minutes);
}

static void pursuit(const PoliceReport *r)
{
    label(1, 0, "FLUCHT", GOLD);
    label(2, 2, flight(r), GOLD);
    label(2, 3, r->flags & POLICE_EMERGENCY ? "Flucht in Panik" : "Flucht zum Wagen", PAPER);
    if (r->timeLeft == INT32_MAX) label(2, 4, "Kein Alarm", PAPER);
    else field(4, "Zeitvorsprung (Sek.)", r->timeLeft);
    if (r->pursuit)
    {
        field(5, "Vorsprung (m)", r->headStart);
        field(6, "Wagen (m je Schritt)", r->speed);
        field(7, "Polizei (m je Schritt)", r->policeSpeed);
    }
}

static void trails(const PoliceEvidence *e, uint16_t id)
{
    static const char *const names[] = {"Gehen", "Warten", "Arbeiten", "Kampf", "Stimme", "Fotos", "Akten"};
    static const uint8_t order[] = {POLICE_WALK, POLICE_WAIT, POLICE_WORK, POLICE_KILL,
                                    POLICE_CALL, POLICE_PHOTO, POLICE_PAPER};
    label(1, 0, marketPerson(id)->name, GOLD);
    number(27, 0, e->previous);
    label(31, 0, "->", PAPER);
    number(34, 0, e->knownToPolice);
    for (unsigned i = 0; i < POLICE_TRAILS; ++i) field(i+2, names[i], e->trail[order[i]]);
}

static void questioning(const PoliceReport *r, const uint16_t *ids, unsigned count)
{
    label(1, 0, "VERH" OE "R / SUCHE IN STUNDEN", GOLD);
    for (unsigned i = 0; i < count; ++i)
    {
        const PoliceEvidence *e = &r->people[i];
        label(2, 2+i, marketPerson(ids[i])->name, PAPER);
        if (e->hours) number(21, 2+i, e->hours);
        label(24, 2+i, !e->status ? "Kein Verh" OE "r" : e->status == POLICE_FLED ? "Geflohen" :
              e->confessed ? "Gestanden" : "Geschwiegen", GOLD);
    }
    if (r->traitor)
    {
        label(2, 6, "Verrat durch", PAPER);
        label(16, 6, marketPerson(r->traitor)->name, GOLD);
    }
    label(2, 7, "Wer verh" OE "rt wurde, bleibt in Haft.", PAPER);
    label(2, 8, r->caught ? "Matt wurde verhaftet!" : "Matt ist frei.", GOLD);
}

static void search(const PoliceReport *r, unsigned car)
{
    label(1, 0, "WAGENSUCHE", GOLD);
    label(2, 2, marketCar(car)->name, PAPER);
    field(3, "Verdacht vorher", r->oldStrike);
    if (!r->protectedCar) field(4, "Auff" AE "lligkeit bei Tat", r->effectiveStrike);
    field(5, "Suche (Std.)", r->carHours);
    label(2, 6, vehicle(r), GOLD);
    field(7, "Verdacht danach", r->carStrike);
}

void policePanel(const PoliceReport *r, const uint16_t *ids, unsigned count,
                 unsigned car, uint32_t haul, unsigned share, int deadlock)
{
    unsigned page = 0, last = r->escape == POLICE_ESCAPED ? count+3 : 1;
    unsigned held = padRead();
    for (;;)
    {
        panelClear();
        if (!page) summary(r, haul, share, deadlock);
        else if (page == 1) pursuit(r);
        else if (page <= count+1) trails(&r->people[page-2], ids[page-2]);
        else if (page == count+2) questioning(r, ids, count);
        else search(r, car);
        const char *keys = page ? "<> Seite  B Ergebnis" : "A Weiter  C Details";
        unsigned key = panelMenu(MENU_NORMAL, keys);
        while (!key)
        {
            unsigned down = nextFrame();
            key = down & ~held & (PAD_A | PAD_B | PAD_C | PAD_START | PAD_LEFT | PAD_RIGHT);
            held = down;
        }
        if (!page)
        {
            if (key & (PAD_A | PAD_B | PAD_START)) return;
            page = key & PAD_LEFT ? last : 1;
        }
        else if (key & (PAD_B | PAD_START)) page = 0;
        else if (key & PAD_LEFT) page = page == 1 ? last : page-1;
        else page = page == last ? 1 : page+1;
    }
}
