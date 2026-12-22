#include "plan.h"
#include "kiosk_masks.h"

static const Burglar start = {START_X, START_Y, 0, 0, GO_DOWN, LOCKED};
static const signed char dx[] = {0, 0, 2, -2}, dy[] = {-2, 2, 0, 0};
// Matt with Tool_Brecheisen: tcGuyUsesTool * 3, then PLANING_TIME_TAKE * 3.
const unsigned char planDuration[NO_ACTION] = {1, 1, 1, 1, 45, 30, 9};

static int blocked(unsigned short landscape, int x, int y)
{
    if (x < 32 || x >= 160 || y < 32 || y >= 192) return 1;
    return (solid[(landscape * 160 + y - 32) * 8 + (x - 32) / 16] >> (x & 15)) & 1;
}

// lsIsCollision samples two strips along the leading edge. Ignore both jambs
// when they flank a clear center, just as on the desktop.
static int collision(const Burglar *actor, unsigned short dir)
{
    static const signed char offsets[][7] = {{3, 3, 4, 6, 9, 11, 11}, {-2, 0, 2, 4, 6, 8, 10}};
    static const signed char edge[] = {-4, 13, 16, -2};
    int x = actor->x + dx[dir], y = actor->y + dy[dir];
    int horizontal = dir >= GO_RIGHT;
    int hit = 0;
    for (int i = 0; i < 2; ++i)
    {
        int mask = 0;
        for (int j = 0; j < 7; ++j)
        {
            int along = offsets[horizontal][j], across = edge[dir] + i;
            if (blocked(actor->landscape, x + (horizontal ? across : along),
                        y + (horizontal ? along : across))) mask |= 1 << j;
        }
        if ((mask & 3) && (mask & 96) && !(mask & 8)) return 0;
        hit |= mask;
    }
    return hit;
}

int atCar(const Burglar *actor)
{
    // plLivingsPosAtCar only rejects Matt if he is outside BOTH bands.
    return (actor->x >= CAR_X - 8 && actor->x <= CAR_X + 24) ||
           (actor->y >= CAR_Y - 8 && actor->y <= CAR_Y + 24);
}

unsigned short planContext(const Burglar *actor)
{
    // plGetObjectsList: intersect a facing-dependent rectangle with the item.
    static const signed char reach[][4] = {
        {2, -9, 14, 5}, {2, 9, 14, 23}, {9, 2, 23, 14}, {-9, 2, 5, 14}
    };
    const signed char *box = reach[actor->facing];
    const unsigned short *object = actor->landscape == LOCKED ? door : till;
    if (actor->loot || actor->x + box[2] < object[0] || actor->y + box[3] < object[1] ||
        actor->x + box[0] > object[2] || actor->y + box[1] > object[3]) return NO_ACTION;
    if (actor->landscape == LOCKED) return OPEN_DOOR;
    return actor->landscape == INSIDE ? OPEN_TILL : TAKE_CASH;
}

static void apply(Burglar *actor, unsigned short action)
{
    if (action < OPEN_DOOR)
    {
        actor->x += dx[action];
        actor->y += dy[action];
        actor->facing = action;
    }
    else if (action == TAKE_CASH) actor->loot = CASH;
    else actor->landscape++;
}

void planReset(Plan *plan)
{
    plan->end = start;
    plan->count = 0;
}

static int advance(Burglar *actor, unsigned short action)
{
    if (action >= NO_ACTION) return 0;
    if (action < OPEN_DOOR ? collision(actor, action) : planContext(actor) != action) return 0;
    apply(actor, action);
    actor->ticks += planDuration[action];
    return 1;
}

int planRecord(Plan *plan, unsigned short action)
{
    if (plan->count == sizeof(plan->actions) || !advance(&plan->end, action)) return 0;
    plan->actions[plan->count++] = action;
    return 1;
}

void planUndo(Plan *plan)
{
    if (!plan->count) return;
    unsigned short action = plan->actions[--plan->count];
    Burglar *actor = &plan->end;
    actor->ticks -= planDuration[action];
    if (action < OPEN_DOOR)
    {
        actor->x -= dx[action];
        actor->y -= dy[action];
        unsigned short i = plan->count;
        while (i && plan->actions[i - 1] >= OPEN_DOOR) --i;
        actor->facing = i ? plan->actions[i - 1] : start.facing;
    }
    else if (action == TAKE_CASH) actor->loot = 0;
    else actor->landscape--;
}

// One byte per run: five bits for repeat count minus one, three for action.
// The first byte identifies the kiosk map and command format, even if empty.
enum { KIOSK_FORMAT = 1 };

unsigned short planPack(const Plan *plan, unsigned char *data, unsigned short capacity)
{
    if (!capacity || plan->count > sizeof(plan->actions)) return 0;
    unsigned short size = 1;
    data[0] = KIOSK_FORMAT;
    for (unsigned short i = 0; i < plan->count; )
    {
        unsigned short action = plan->actions[i++], repeats = 0;
        if (action >= NO_ACTION || size == capacity) return 0;
        while (repeats < 31 && i < plan->count && plan->actions[i] == action)
        {
            ++repeats;
            ++i;
        }
        data[size++] = repeats << 3 | action;
    }
    return size;
}

int planUnpack(Plan *plan, const unsigned char *data, unsigned short size)
{
    if (!size || data[0] != KIOSK_FORMAT) return 0;
    // Validate without touching the live plan or putting a second plan on the stack.
    Burglar actor = start;
    unsigned short count = 0;
    for (unsigned short i = 1; i < size; ++i)
    {
        unsigned short action = data[i] & 7, run = (data[i] >> 3) + 1;
        if (count + run > sizeof(plan->actions)) return 0;
        count += run;
        while (run--) if (!advance(&actor, action)) return 0;
    }
    plan->end = actor;
    plan->count = count;
    for (unsigned short i = 1, n = 0; i < size; ++i)
        for (unsigned short j = 0; j <= data[i] >> 3; ++j)
            plan->actions[n++] = data[i] & 7;
    return 1;
}

void replayStart(Replay *replay)
{
    replay->actor = start;
    replay->cursor = replay->elapsed = replay->phase = 0;
}

int replayFrame(Replay *replay, const Plan *plan, unsigned short hz)
{
    replay->phase += 3;
    if (replay->phase < hz) return 0;
    replay->phase -= hz;
    replay->actor.ticks++;
    // plPlayerAction detects the end on the tick following the last action.
    if (replay->cursor == plan->count) return 1;
    unsigned short action = plan->actions[replay->cursor];
    if (++replay->elapsed == planDuration[action])
    {
        apply(&replay->actor, action);
        replay->cursor++;
        replay->elapsed = 0;
    }
    return 0;
}
