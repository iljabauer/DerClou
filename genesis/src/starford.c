#include "crew.h" // stdint before SGDK's integer aliases

#ifdef __m68k__
#include <genesis.h>
#elif !defined(IS_PAL_SYSTEM)
#define IS_PAL_SYSTEM 0
#endif

#include "starford.h"
#include "panel.h"
#include "starford_data.h"

// Timing exercise only: no room geometry, alarm rolls, loot or escape.
static const CrewJob job = {
    .tracks = starfordTracks, .building = 509019UL, .burglars = 4, .guards = 3,
    .maxVolume = 255
};
enum { MATT, KEN, HERBERT, MARC };
static const char *const names[] = {"Matt", "Ken", "Herbert", "Marc"};

typedef struct
{
    Crew crew;
    uint16_t phase;
    uint8_t selected, received, acknowledged, stuck;
} Practice;

_Static_assert(sizeof(Practice) < 512, "Starford scheduler budget");

static unsigned peer(uint32_t id)
{
    for (unsigned i = MATT; i <= MARC; ++i)
        if (starfordTracks[i].id == id) return i;
    return MATT; // crewInit rejects unknown radio peers
}

static int waiting(const CrewActor *a)
{
    return a->action.type == CREW_WAIT_SIGNAL && !a->elapsed;
}

static void call(Practice *p)
{
    CrewActor *m = &p->crew.actors[MATT];
    if (m->elapsed < m->action.ticks) return;
    // The disk leaves Matt's handler empty. Supply just the next live action
    // in the decoded slot. advance() goes back to idle after the call; crewTick
    // handles start, delivery in slot order and expiry like a recorded call.
    m->action = (CrewAction){CREW_SIGNAL, CREW_RADIO_TICKS, starfordTracks[p->selected].id, 0};
    m->elapsed = 0;
    m->ended = 0;
    p->acknowledged = 0;
}

static void tick(Practice *p)
{
    crewTick(&p->crew);
    const CrewActor *actors = p->crew.actors;
    for (unsigned i = KEN; i <= MARC; ++i)
    {
        const CrewActor *a = &actors[i];
        if (a->ended || a->action.type != CREW_WAIT_SIGNAL) continue;
        unsigned sender = peer(a->action.target);
        if (sender == MATT && a->elapsed == 1)
        {
            ++p->received;
            p->acknowledged = 1;
        }
        // A missed transmission from a finished handler cannot be repeated.
        if (sender != MATT && waiting(a) && actors[sender].ended) p->stuck = 1;
    }
}

static void timeLabel(unsigned short x, unsigned short y, uint32_t seconds)
{
    unsigned minutes = (unsigned)(seconds / 60 % 1000);
    unsigned s = (unsigned)(seconds % 60);
    char text[] = " 00:00";
    if (minutes >= 100) text[0] = (char)('0' + minutes / 100);
    text[1] = (char)('0' + minutes / 10 % 10);
    text[2] = (char)('0' + minutes % 10);
    text[4] = (char)('0' + s / 10);
    text[5] = (char)('0' + s % 10);
    label(x, y, text, PAPER);
}

static void actorRow(const CrewActor *a, unsigned short row)
{
    static const char *const action[] = {
        "Bereit", "Geht", "Wartet", "Funkt an", "Wartet auf", "Arbeitet",
        "Nimmt Beute", "Legt ab", "Oeffnet", "Schliesst"
    };
    if (a->ended) { label(12, row, "Plan beendet", PAPER); return; }
    unsigned type = a->action.type;
    label(12, row, action[type], PAPER);
    if (type == CREW_WAIT_SIGNAL || type == CREW_SIGNAL)
    {
        unsigned who = peer(a->action.target);
        label(23, row, names[who], who == MATT ? GOLD : PAPER);
    }
    if (waiting(a)) label(34, row, "Funk", GOLD);
    else if (type) timeLabel(32, row, (a->action.ticks - a->elapsed + 2u) / 3u);
}

static const char *hint(const Practice *p)
{
    const CrewActor *a = p->crew.actors;
    if (p->stuck) return "Signal verpasst! Start: Neustart";
    if (p->crew.result == CREW_FINISHED) return "Funkplan synchron! " UE "bung beendet.";
    if (waiting(&a[KEN]) && peer(a[KEN].action.target) == MATT) return "Jetzt Ken anfunken!";
    if (waiting(&a[HERBERT]) && peer(a[HERBERT].action.target) == MATT)
    {
        // On his final leg Herbert must not call Ken before Ken is listening.
        if (p->received == 2 && !waiting(&a[KEN])) return "Warte, bis Ken auf Herbert wartet!";
        return "Jetzt Herbert anfunken!";
    }
    return p->received == 3 ? "Alle drei Signale angekommen." : "Warte auf 'Wartet auf Matt'.";
}

static void draw(const Practice *p, int fast)
{
    const CrewActor *a = p->crew.actors;
    panelClear();
    hudTitle(1, "Starford / Funk" UE "bung");
    label(26, 0, fast ? "x32" : " x1", GOLD);
    timeLabel(33, 0, p->crew.ticks / 3);
    label(1, 1, "Pflichtplan: nur Synchronisation", PAPER);
    char count[] = "0/3";
    count[0] = (char)('0' + p->received);
    label(35, 1, count, GOLD);
    for (unsigned short i = KEN; i <= MARC; ++i)
    {
        if (i == p->selected) label(1, i + 1, ">", GOLD);
        label(3, i + 1, names[i], i == p->selected ? GOLD : PAPER);
        actorRow(a + i, i + 1);
        if (i == p->selected) hudSelect(i + 1);
    }
    label(1, 5, "Wachen:", PAPER);
    for (unsigned short i = 0; i < job.guards; ++i)
    {
        static const char *const guards[] = {"Streife", "Kampf", "K.O.", "Alarm"};
        label((unsigned short)(12 + 10 * i), 5, guards[a[4 + i].guardState], PAPER);
    }
    label(1, 6, "Matt", GOLD);
    const CrewActor *m = &a[MATT];
    if (!m->action.type) label(12, 6, "Funk bereit", PAPER);
    else
    {
        label(6, 6, ">", GOLD);
        label(8, 6, names[peer(m->action.target)], PAPER);
        int busy = m->elapsed < m->action.ticks;
        label(17, 6, p->acknowledged ? "Angekommen" : busy ? "Sendet" : "Keine Antwort", PAPER);
        if (busy) timeLabel(33, 6, (m->action.ticks - m->elapsed + 2u) / 3u);
    }
    label(1, 7, hint(p), GOLD);
    hudHint(1, 8, "^v", " Ziel");
    hudHint(12, 8, "A", "Funken");
    hudHint(25, 8, "C", "x32");
    hudHint(1, 9, "B", "Zur" UE "ck");
    hudHint(25, 9, "S", "Neustart");
    panelShow();
}

void starfordPractice(void)
{
    const unsigned short hz = IS_PAL_SYSTEM ? 50 : 60;
    unsigned short held = padRead();
    static Practice p;
    int restart = 1;
    for (;;)
    {
        if (restart)
        {
            if (!crewInit(&p.crew, &job)) return;
            p.selected = KEN;
            p.phase = p.received = p.acknowledged = p.stuck = 0;
            restart = 0;
            draw(&p, 0);
        }
        unsigned short buttons = nextFrame();
        unsigned short pressed = buttons & ~held;
        unsigned short changed = buttons ^ held;
        held = buttons;
        if (pressed & PAD_B) return;
        if (pressed & PAD_START) { restart = 1; continue; }
        if (p.stuck || p.crew.result != CREW_RUNNING) continue;
        if (pressed & PAD_UP) p.selected = p.selected == KEN ? MARC : (uint8_t)(p.selected - 1);
        if (pressed & PAD_DOWN) p.selected = p.selected == MARC ? KEN : (uint8_t)(p.selected + 1);
        if (pressed & PAD_A) call(&p);

        int fast = buttons & PAD_C;
        p.phase += fast ? 96 : 3;
        int redraw = p.phase >= hz || (changed & PAD_C) || (pressed & (PAD_A | PAD_UP | PAD_DOWN));
        while (p.phase >= hz && !p.stuck && p.crew.result == CREW_RUNNING)
        {
            p.phase -= hz;
            tick(&p);
        }
        if (redraw) draw(&p, fast);
    }
}
