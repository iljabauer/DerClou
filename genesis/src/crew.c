// Forward playback from planing/system.c and player.c, with immutable streams
// instead of linked actions. Building-specific effects stay with the caller.
#include "crew.h"

#define TOWER 509018UL
#define STARFORD 509019UL
#define PUNCH_CARD 9528UL
#define EXHAUST_MAX 240

static uint16_t actionSize(uint8_t type)
{
    switch (type)
    {
        case CREW_WAIT: return 3;
        case CREW_GO: return 4;
        case CREW_SIGNAL: case CREW_WAIT_SIGNAL:
        case CREW_OPEN: case CREW_CLOSE: case CREW_CONTROL: return 7;
        case CREW_USE: case CREW_TAKE: case CREW_DROP: return 11;
        default: return 0;
    }
}

static int valid(const CrewAction *a)
{
    if (!a->ticks) return 0;
    if (a->type == CREW_WAIT_SIGNAL) return a->ticks == 1;
    if (a->type != CREW_GO) return 1;
    return a->target == CREW_LEFT || a->target == CREW_RIGHT ||
           a->target == CREW_UP || a->target == CREW_DOWN;
}

static void putId(uint8_t *p, uint32_t id)
{
    p[0] = (uint8_t)(id >> 24);
    p[1] = (uint8_t)(id >> 16);
    p[2] = (uint8_t)(id >> 8);
    p[3] = (uint8_t)id;
}

static uint32_t getId(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

uint16_t crewWrite(uint8_t *dst, uint16_t capacity, CrewAction a)
{
    uint16_t size = actionSize(a.type);
    if (!dst || !size || size > capacity || !valid(&a)) return 0;
    dst[0] = a.type;
    dst[1] = (uint8_t)(a.ticks >> 8);
    dst[2] = (uint8_t)a.ticks;
    if (size == 4) dst[3] = (uint8_t)a.target;
    if (size >= 7) putId(dst + 3, a.target);
    if (size == 11) putId(dst + 7, a.param);
    return size;
}

static uint16_t decode(const uint8_t *p, CrewAction *a)
{
    uint16_t size = actionSize(p[0]);
    a->type = p[0];
    a->ticks = (uint16_t)((uint16_t)p[1] << 8 | p[2]);
    a->target = size >= 7 ? getId(p + 3) : size == 4 ? p[3] : 0;
    a->param = size == 11 ? getId(p + 7) : 0;
    return size;
}

uint16_t crewRead(const CrewTrack *t, uint16_t pos, CrewAction *a)
{
    if (!t || !t->data || !a || pos >= t->size) return 0;
    uint16_t size = actionSize(t->data[pos]);
    if (!size || size > t->size - pos) return 0;
    decode(t->data + pos, a);
    return valid(a) ? size : 0;
}

static int findActor(const CrewJob *j, uint32_t id)
{
    for (int i = 0; i < j->burglars + j->guards; ++i)
        if (j->tracks[i].id == id) return i;
    return -1;
}

static int validTrack(const CrewJob *j, int slot)
{
    const CrewTrack *t = &j->tracks[slot];
    if (findActor(j, t->id) != slot || (t->size && !t->data)) return 0;
    for (uint16_t pos = 0; pos < t->size; )
    {
        CrewAction a;
        uint16_t size = crewRead(t, pos, &a);
        if (!size) return 0;
        pos += size;
        if (slot >= j->burglars)
        {
            if (a.type > CREW_WAIT && a.type < CREW_OPEN) return 0;
        }
        else if (a.type == CREW_CONTROL) return 0;
        else if (a.type == CREW_SIGNAL || a.type == CREW_WAIT_SIGNAL)
        {
            int peer = findActor(j, a.target);
            if (peer < 0 || peer >= j->burglars || peer == slot) return 0;
        }
    }
    return 1;
}

int crewInit(Crew *c, const CrewJob *j)
{
    if (!c || !j || !j->tracks || !j->burglars || j->burglars > CREW_BURGLARS ||
        j->guards > CREW_GUARDS || (j->roomCount && !j->rooms) ||
        (j->clockCount && !j->clocks) || (j->fatigue && !j->randomBelow)) return 0;
    for (int i = 0; i < j->clockCount; ++i)
        if (!j->clocks[i].period) return 0;
    for (int i = 0; i < j->burglars + j->guards; ++i)
        if (!validTrack(j, i)) return 0;

    *c = (Crew){.job = j};
    if (j->fatigue) j->fatigue->unable = j->fatigue->exhausted = j->fatigue->ignored = 0;
    for (int i = 0; i < j->burglars + j->guards; ++i)
    {
        CrewActor *a = &c->actors[i];
        a->x = j->tracks[i].x;
        a->y = j->tracks[i].y;
        a->area = j->tracks[i].area;
        a->facing = CREW_DOWN;
    }
    for (int i = 0; i < j->clockCount; ++i) j->clocks[i].remaining = j->clocks[i].period;
    return 1;
}

// plPlayerAction runs these checks BEFORE advancing handlers. Thus an alarm
// raised by work or sight first reaches the police check on the next tick.
static void security(Crew *c)
{
    const CrewJob *j = c->job;
    uint32_t tick = c->ticks;
    if (tick % 3 == 0 && !(c->flags & CREW_TIMECLOCK))
    {
        for (int i = 0; i < j->clockCount; ++i)
        {
            CrewClock *clock = &j->clocks[i];
            if (clock->remaining == 1) c->flags |= CREW_ALARM | CREW_TIMECLOCK;
            else --clock->remaining;
        }
    }
    if (tick % 15 == 0)
    {
        unsigned peak = 0;
        for (int i = 0; i < j->burglars; ++i)
            if (c->actors[i].noise > peak) peak = c->actors[i].noise;
        peak += peak / 5; // tcGetTotalLoudness: CalcValue(max, 0, 255, 255, 20)
        if (peak > 255) peak = 255;
        if (peak > j->maxVolume) c->flags |= CREW_QUIET | CREW_LOUD;
    }
    unsigned interval = j->building == STARFORD ? 30 : j->building == TOWER ? 9 : 3;
    if (j->randomBelow && tick % interval == 0 &&
        !j->randomBelow(j->context, (uint16_t)(30 * (271 - j->guardRate / 2))))
    {
        if (c->patrols < UINT16_MAX) ++c->patrols;
        if (j->objectCount * 5UL / (125UL * c->patrols) < c->changes)
            c->flags |= CREW_QUIET | CREW_PATROL;
    }
    if (c->alarmMinutes && tick % 180 == 0 && !--c->alarmMinutes)
        c->flags |= CREW_QUIET | CREW_TIMER;

    if (c->flags & (CREW_QUIET | CREW_ALARM))
    {
        // As in Search.TimeOfAlarm, zero doubles as 'not dispatched yet'.
        uint32_t now = tick / 3;
        if (!c->alarmSecond) c->alarmSecond = now;
        if (now - c->alarmSecond >= j->policeSeconds)
        {
            c->flags |= CREW_SURROUNDED;
            c->result = CREW_CAUGHT;
            for (int i = 0; i < j->burglars; ++i) c->actors[i].ended = 1;
        }
    }
}

static int inside(const CrewRoom *room, const CrewActor *a)
{
    int32_t x = (int32_t)a->x + 8 - room->left, y = (int32_t)a->y - room->top;
    return x >= 0 && x <= room->width && y >= 0 && y <= room->height;
}

// tcGuardDetectsGuy: inclusive facing half-plane, same area and room.
static int seen(const Crew *c, const CrewActor *g)
{
    const CrewJob *j = c->job;
    int count = j->building == STARFORD ? 1 : j->burglars;
    for (int i = 0; i < count; ++i)
    {
        const CrewActor *b = &c->actors[i];
        if (b->area != g->area || (g->facing == CREW_LEFT && b->x > g->x) ||
            (g->facing == CREW_RIGHT && b->x < g->x) ||
            (g->facing == CREW_UP && b->y > g->y) ||
            (g->facing == CREW_DOWN && b->y < g->y)) continue;
        for (uint16_t r = 0; r < j->roomCount; ++r)
        {
            const CrewRoom *room = &j->rooms[r];
            if (room->area == g->area && inside(room, g) && inside(room, b)) return 1;
        }
    }
    return 0;
}

static void alert(Crew *c, CrewActor *guard)
{
    guard->guardState = CREW_ALERT;
    c->flags |= CREW_ALARM | CREW_GUARD;
}

// dataappl.c:tcGuyInAction. Only successful steps and USE cost energy.
static void exert(Crew *c, uint8_t slot)
{
    CrewFatigue *f = c->job->fatigue;
    if (!f) return;
    f->unable &= (uint8_t)~(1u << slot);
    if (c->job->randomBelow(c->job->context, 15) != 1) return;
    CrewActor *a = c->actors + slot;
    unsigned value = a->exhaustion + (255 - f->condition[slot]) / 90;
    a->exhaustion = value > 255 ? 255 : (uint8_t)value;
}

// Hold progress except on a planned WAIT. A blocked GO (including exhaustion)
// also triggers the lookout and deviation in lookoutTick.
static void waitTick(Crew *c, uint8_t slot)
{
    CrewActor *a = c->actors + slot;
    if (a->action.type != CREW_WAIT) --a->elapsed;
    ++a->waitTicks;
    a->noise = 5;
    CrewFatigue *f = c->job->fatigue;
    if (!f || slot >= c->job->burglars) return;
    // Busy USE/TAKE/DROP retries don't pass through player.c:UnableToWork.
    if (a->action.type >= CREW_USE && a->action.type <= CREW_DROP) return;
    uint8_t bit = (uint8_t)(1u << slot);
    if (a->action.type == CREW_GO && a->exhaustion > EXHAUST_MAX && !(f->unable & bit))
        f->exhausted |= bit;
    f->unable |= bit;
    // tcGuyIsWaiting applies max(10, state) even when the roll misses.
    unsigned recovery = c->job->randomBelow(c->job->context, 4) == 1 ? f->condition[slot] / 10 : 0;
    if (recovery < 10) recovery = 10;
    a->exhaustion = a->exhaustion > recovery ? (uint8_t)(a->exhaustion - recovery) : 0;
}

static void radio(Crew *c, uint8_t slot)
{
    const CrewJob *j = c->job;
    CrewActor *a = &c->actors[slot];
    if (a->action.type == CREW_WAIT_SIGNAL)
    {
        CrewActor *sender = &c->actors[findActor(j, a->action.target)];
        if (sender->sending && sender->action.target == j->tracks[slot].id) sender->sending = 0;
        else waitTick(c, slot);
        return;
    }
    a->noise = 25;
    if (a->elapsed == 1)
    {
        ++c->calls;
        a->sending = 1;
        if (j->randomBelow)
        {
            int roll = j->randomBelow(j->context, 2500);
            roll += j->randomBelow(j->context, 2500);
            if (roll < j->radioGuarding) c->flags |= CREW_QUIET | CREW_RADIO;
        }
    }
    // Not a queue: remove any unconsumed signal during the sender's last tick.
    if (a->elapsed == a->action.ticks) a->sending = 0;
}

static void work(Crew *c, uint8_t slot)
{
    const CrewJob *j = c->job;
    CrewActor *a = &c->actors[slot];
    uint32_t id = a->action.target;
    uint8_t type = a->action.type;
    int guard = slot >= j->burglars;
    int victim = type == CREW_USE ? findActor(j, id) : -1;
    int fight = victim >= j->burglars;
    int state = j->inspect && !fight ? j->inspect(j->context, id) : 0;
    int door = type == CREW_OPEN || type == CREW_CLOSE;
    if (!guard && j->fatigue && type != CREW_USE && (!door || a->elapsed == 1))
        j->fatigue->unable &= (uint8_t)~(1u << slot);
    if (door && j->inspect)
    {
        int unexpected = !!(state & CREW_OPENED) == (type == CREW_OPEN);
        if (guard && a->elapsed == 1 && unexpected)
        {
            alert(c, a);
            return;
        }
        if (!guard && !(state & CREW_PANEL))
        {
            if (!(state & CREW_UNLOCKED)) { waitTick(c, slot); return; }
            if (unexpected) { a->elapsed = a->action.ticks; return; }
        }
    }
    // tcGuardChecksObject deliberately ignores OPENED: guards open doors too.
    if (type == CREW_CONTROL && (state & (CREW_BUSY | CREW_UNLOCKED | CREW_OFF | CREW_MISSING)))
        alert(c, a);

    if (!guard && type != CREW_USE) a->noise = door ? 14 : 5;
    // Busy retries do not enter SDL's ACTION_USE. Otherwise exert before
    // the hazard draw: an injury must not affect its own first tick.
    if (!guard && type == CREW_USE && (a->elapsed != 1 || !(state & CREW_BUSY))) exert(c, slot);
    int effect = j->work ? j->work(j->context, c, slot) : CREW_OK;
    if (effect == CREW_RETRY) { waitTick(c, slot); return; }
    if (effect == CREW_SKIP)
    {
        if (!guard && type == CREW_USE && j->fatigue)
        {
            ++a->workTicks;
            j->fatigue->ignored |= (uint8_t)(1u << slot);
        }
        a->elapsed = a->action.ticks;
        return;
    }
    if (!guard)
    {
        ++a->workTicks;
        if (type != CREW_DROP && (state & CREW_WIRED)) c->flags |= CREW_ALARM | CREW_TOUCH;
        if (a->elapsed == 1)
        {
            if (type == CREW_TAKE || type == CREW_DROP) ++c->changes;
            if (fight)
            {
                c->actors[victim].guardState = CREW_HELD;
                c->changes += 5;
            }
        }
    }
    int last = a->elapsed == a->action.ticks;
    if (type == CREW_CONTROL || (last && type == CREW_USE && a->action.param == PUNCH_CARD))
    {
        for (int i = 0; i < j->clockCount; ++i)
            if (j->clocks[i].id == id) j->clocks[i].remaining = j->clocks[i].period;
    }
    if (!last || guard) return;
    if (fight)
    {
        if (j->tracks[slot].combat >= j->guardStrength) c->actors[victim].guardState = CREW_KO;
        else
        {
            alert(c, &c->actors[victim]);
            a->ended = 32;
        }
    }
    else if (type == CREW_OPEN) ++c->changes;
    else if (type == CREW_CLOSE) --c->changes;
    else if (type == CREW_USE)
    {
        if (effect == CREW_CHANGED || effect == CREW_TOP_OFF || effect == CREW_POWER_CUT) ++c->changes;
        if (effect == CREW_RESTORED) --c->changes;
        if (effect == CREW_TOP_OFF && !c->alarmMinutes) c->alarmMinutes = 15;
        if (effect == CREW_POWER_CUT) c->flags |= CREW_ALARM | CREW_POWER;
    }
}

static int advance(CrewActor *a, const CrewTrack *t, int guard)
{
    if (a->elapsed == a->action.ticks)
    {
        if (a->next == t->size)
        {
            if (!guard || !t->size) { a->ended = 1; return 0; }
            a->next = 0; // SHF_AUTOREVERS wraps to the head, not backwards
        }
        a->next += decode(t->data + a->next, &a->action);
        a->elapsed = 0;
    }
    ++a->elapsed;
    return 1;
}

int crewStep(Crew *c, uint8_t *motion)
{
    const CrewJob *j = c->job;
    int count = j->burglars + j->guards;
    uint8_t moving = 0;
    uint16_t x[CREW_BURGLARS + CREW_GUARDS], y[CREW_BURGLARS + CREW_GUARDS];
    if (c->result != CREW_RUNNING) return c->result;
    ++c->ticks;
    if (j->fatigue) j->fatigue->exhausted = j->fatigue->ignored = 0;
    security(c);
    if (c->result == CREW_RUNNING && j->flee && j->flee(j->context, c))
    {
        c->flags |= CREW_EMERGENCY;
        c->result = CREW_FINISHED;
        for (int i = 0; i < j->burglars; ++i) c->actors[i].ended = 1;
    }
    for (uint8_t i = 0; i < count; ++i)
    {
        CrewActor *a = &c->actors[i];
        int guard = i >= j->burglars;
        if (a->ended)
        {
            a->noise = 5;
            if (a->ended >= 2 && a->ended < 32) ++a->ended;
            continue;
        }
        if (a->guardState || !advance(a, &j->tracks[i], guard)) continue;
        if (guard)
        {
            if (c->ticks % 12 == 0 && !(c->flags & CREW_GUARD) && seen(c, a)) alert(c, a);
            if (a->action.type != CREW_GO) a->facing = CREW_DOWN;
        }
        else if (j->microLimit && j->building != STARFORD && c->ticks % 3 == 0 &&
                 !(c->flags & CREW_MICRO) && a->noise > j->microLimit(j->context, a))
            c->flags |= CREW_ALARM | CREW_MICRO;

        switch (a->action.type)
        {
            case CREW_GO:
            {
                if (!guard && j->fatigue && a->exhaustion > EXHAUST_MAX)
                {
                    waitTick(c, i);
                    break;
                }
                x[i] = a->x;
                y[i] = a->y;
                switch (a->action.target)
                {
                    case CREW_LEFT: x[i] -= 2; break;
                    case CREW_RIGHT: x[i] += 2; break;
                    case CREW_UP: y[i] -= 2; break;
                    case CREW_DOWN: y[i] += 2; break;
                }
                int hit = !guard && j->blocked ? j->blocked(j->context, a, x[i], y[i]) : CREW_CLEAR;
                if (hit > 0) waitTick(c, i);
                else
                {
                    moving |= (uint8_t)(1u << i);
                    if (hit == CREW_OFF_FLOOR) break;
                    a->noise = j->softShoes ? 10 : 20;
                    if (!guard) exert(c, i);
                    ++a->walkTicks;
                }
                break;
            }
            case CREW_WAIT:
                waitTick(c, i);
                break;
            case CREW_SIGNAL: case CREW_WAIT_SIGNAL: radio(c, i); break;
            default: work(c, i); break;
        }
        if (!guard && j->afterAction) j->afterAction(j->context, c, i);
    }
    // livDoAnims commits movement together, after all guards checked sight.
    // PLANING_PLAYER_ESCAPE ends the handlers before this final tick, so
    // the last walking velocity persists without adding another walk trace.
    if (motion)
    {
        if (c->flags & CREW_EMERGENCY)
            for (int i = 0; i < j->burglars; ++i)
            {
                if (!(*motion & (1u << i))) continue;
                CrewActor *a = c->actors + i;
                if (a->facing == CREW_LEFT && a->x >= 2) a->x -= 2;
                if (a->facing == CREW_RIGHT && a->x < 638) a->x += 2;
                if (a->facing == CREW_UP && a->y >= 2) a->y -= 2;
                if (a->facing == CREW_DOWN && a->y < 254) a->y += 2;
            }
        *motion = moving;
    }
    int active = 0;
    for (int i = 0; i < count; ++i)
    {
        CrewActor *a = &c->actors[i];
        if (moving & (1u << i))
        {
            a->x = x[i];
            a->y = y[i];
            a->facing = (uint8_t)a->action.target;
        }
        if (i < j->burglars && !a->ended) ++active;
    }
    if (!active && c->result == CREW_RUNNING) c->result = CREW_FINISHED;
    return c->result;
}
