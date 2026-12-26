#include "reports.h"
#include "planner_text.h"

// Store codes and slots, never strings or pointers into a changing action.
// The first codes are CrewAction.type, through CREW_CLOSE.
enum {
    RECEIVED = CREW_CLOSE + 1, CALL, BLOCKED, SKIPPED, PATROL, BAD_PLAN, REST, WATCH, INJURY,
    CONTACT, CLOCK, POWER, MICRO, GUARD
};
enum { CAPACITY = 32, VISIBLE = 6, SYSTEM = CREW_BURGLARS };
typedef struct
{
    uint32_t tick;
    uint8_t slot, kind;
} Report;

static Report history[CAPACITY], notice;
static uint32_t worked[CREW_BURGLARS];
static uint16_t flags, patrols, cursor[CREW_BURGLARS];
static uint8_t head, count, frames, locked, simultaneous, blocked, badPlan;

void reportsReset(void)
{
    head = count = frames = locked = simultaneous = blocked = badPlan = 0;
    flags = patrols = 0;
    for (unsigned i = 0; i < CREW_BURGLARS; ++i) cursor[i] = worked[i] = 0;
}

int reportsFast(unsigned keys)
{
    if (!(keys & PAD_C)) locked = 0;
    return (keys & PAD_C) && !locked;
}

int reportsAge(void)
{
    return frames && !--frames;
}

static unsigned priority(unsigned kind)
{
    return kind >= CONTACT ? CONTACT : kind;
}

static void add(const Job *j, unsigned slot, unsigned kind)
{
    history[head] = (Report){j->crew.ticks, slot, kind};
    if (kind >= REST)
    {
        // Audible alarm, injury, lookout, rest. First speaker wins ties.
        if (notice.tick != j->crew.ticks) simultaneous = 0;
        if (!simultaneous || priority(kind) > priority(notice.kind))
            notice = history[head];
        ++simultaneous;
    }
    head = (head + 1) % CAPACITY;
    if (count < CAPACITY) ++count;
}

void reportsCall(const Job *j, unsigned recipient)
{
    add(j, recipient, CALL);
}

int reportsCollect(const Job *j, unsigned hz, int fast)
{
    static const uint16_t audible[] = {
        CREW_TOUCH, CREW_TIMECLOCK, CREW_POWER, CREW_MICRO, CREW_GUARD
    };
    const Crew *c = &j->crew;
    uint16_t fresh = c->flags & ~flags;
    flags = c->flags;
    uint8_t stuck = 0;
    // Keep repeated retries and individual walking steps out of the log.
    if (patrols != c->patrols)
    {
        patrols = c->patrols;
        add(j, 0, PATROL); // PLAYER_PATROL: Matt reports a patrol whether or not it noticed us.
    }
    for (unsigned i = 0; i < j->plan.burglars; ++i)
    {
        const CrewActor *a = c->actors + i;
        if (a->ended) continue;
        unsigned type = a->action.type;
        // Don't announce work while a busy object is still being retried.
        // A skip can even consume a one-tick action without any work.
        if (cursor[i] != a->next && (type < CREW_USE || a->elapsed))
        {
            cursor[i] = a->next;
            // An ignored USE still costs one work tick in the live player.
            if (type >= CREW_USE && (a->workTicks == worked[i] || (j->fatigue.ignored & (1u << i))))
                add(j, i, SKIPPED);
            else if (type != CREW_GO) add(j, i, type);
        }
        worked[i] = a->workTicks;
        if (type == CREW_WAIT_SIGNAL && a->elapsed) add(j, i, RECEIVED);
        if ((type == CREW_GO || type == CREW_OPEN || type == CREW_CLOSE) &&
            (j->fatigue.unable & (1u << i)))
            stuck |= 1u << i;
    }
    unsigned extra = stuck & ~blocked;
    blocked = stuck;
    if (!fresh && !j->warnings && !j->injuries && !j->fatigue.exhausted && !extra) return 0;
    for (unsigned i = 0; i < j->plan.burglars; ++i)
    {
        // jobTick raises this once, 29 ticks after damage, even for an
        // incapacitated burglar whose action stream no longer advances.
        if (j->injuries & (1u << i)) add(j, i, INJURY);
        if (j->fatigue.exhausted & (1u << i)) add(j, i, REST);
        else if (extra & (1u << i)) add(j, i, BLOCKED);
        if (j->warnings & (1u << i)) add(j, i, WATCH);
        if (!badPlan && (extra & (1u << i)))
        {
            add(j, 0, BAD_PLAN); // PLAYER_BAD_PLANING, once from Matt
            badPlan = 1;
        }
    }
    for (unsigned i = 0; i < sizeof audible / sizeof *audible; ++i)
        if (fresh & audible[i]) add(j, SYSTEM, CONTACT + i);
    // D29 also slows down on a quiet alarm. Like plPlayerAction, do not
    // announce detection or change an existing notice, count or log entry.
    if (simultaneous && notice.tick == c->ticks) frames = 2 * hz;
    else if (!fast || !(fresh & (CREW_LOUD | CREW_RADIO | CREW_PATROL | CREW_TIMER))) return 0;
    if (fast) locked = 1;
    return 1;
}

static const char *description(unsigned kind)
{
    static const char *const text[] = {
        "", "Geht", "Wartet", "Sendet", "H" OE "rt zu", "Arbeitet", "Nimmt", "Legt ab",
        OE "ffnet", "Schliesst", "Empfang", "Funkspruch", "Blockiert", "Entf" AE "llt",
        "Streife", "Planfehler", "Pause", "Warnruf", "Verletzt",
        "Kontakt", "Stechuhr", "Strom", "Mikrofon", "Wache"
    };
    return text[kind];
}

static const char *speaker(const Job *j, const Report *r)
{
    if (r->slot != SYSTEM) return j->plan.people[r->slot]->name;
    return r->kind == CALL ? "Alle" : "Alarm!";
}

void reportsSpeed(unsigned row, int fast)
{
    hudHint(1, row, "C", locked ? " loslassen: x1" : fast ? "Tempo x32" : "halten: Tempo x32");
}

int reportsNotice(const Job *j)
{
    if (!frames) return 0;
    hudIcon(1, 2, HUD_ALARM);
    if (notice.kind == INJURY)
    {
        // PLAND.TXT PLAYER_VERLETZUNG, shortened to two HUD rows.
        label(3, 2, "Aaaahhhh! Hab' mich verletzt.", GOLD);
        label(3, 3, "Vergesst mich. Ich kann nicht mehr.", PAPER);
    }
    else if (notice.kind == REST)
    {
        // PLAND.TXT PLAYER_UTW_EXHAUST, with MENU.FNT's ss spelling.
        label(3, 2, "Uff, ich muss eine Pause machen. Bin", GOLD);
        label(3, 3, "total fertig. Einen Moment, bitte...", PAPER);
    }
    else if (notice.kind == WATCH)
    {
        // PLAYER_WATCHDOG. Do not distinguish real and false warnings.
        label(3, 2, "Achtung, Leute! Ich glaube,", GOLD);
        label(3, 3, "hier stimmt etwas nicht!", PAPER);
    }
    else
    {
        label(3, 2, speaker(j, &notice), GOLD);
        label(3, 3, description(notice.kind), PAPER);
    }
    if (notice.slot != SYSTEM) shortName(1, 4, speaker(j, &notice));
    if (simultaneous > 1)
    {
        label(20, 4, "Weitere Warnungen:", GOLD);
        number(38, 4, simultaneous - 1);
    }
    return 1;
}

unsigned reportsBrowse(const Job *j, unsigned held)
{
    unsigned offset = 0;
    for (;;)
    {
        panelClear();
        hudTitle(1, "Meldungen");
        label(12, 0, "Einbruch", PAPER);
        label(27, 0, "Takt: 1/3 s", GOLD);
        if (!count) label(1, 2, "Noch keine Meldungen.", PAPER);
        for (unsigned row = 1; row <= VISIBLE && offset + row <= count; ++row)
        {
            const Report *r = &history[(head + CAPACITY - offset - row) % CAPACITY];
            number(1, row, r->tick);
            shortName(12, row, speaker(j, r));
            label(30, row, description(r->kind), r->kind >= REST ? GOLD : PAPER);
        }
        hudHint(1, 7, "^v", " Bl" AE "ttern");
        hudHint(20, 7, "X/B", " Zur" UE "ck");
        panelShow();
        for (;;)
        {
            unsigned keys = nextFrame(), pressed = keys & ~held;
            held = keys;
            reportsFast(keys);
            if (pressed & (PAD_X | PAD_B)) return keys;
            if ((pressed & PAD_DOWN) && offset + VISIBLE < count) { ++offset; break; }
            if ((pressed & PAD_UP) && offset) { --offset; break; }
        }
    }
}
