// Landscape hooks for the forward-only scheduler. All IDs, including targets
// on other floors, are original database numbers (never RAM addresses).
#include "job.h"
#include "random_game.h"

_Static_assert(sizeof(Job) <= 2560, "active job RAM budget");

enum { WINDOW = 9234, STAIRS = 9238, GUARD = 9272, CLOCK = 9266,
       Z3 = 9210, TOP = 9212, POWER = 9213, HAND = 9501, FOOT = 9525,
       SHOES = 9507, LADDER = 9526, CARD = 9528, BAG_OWNER = CREW_BURGLARS + 1 };

typedef struct
{
    const BuildingFloor *floor;
    const BuildingObject *object;
    uint16_t index, item;
} Target;

static const BuildingFloor *area(const Job *j, uint32_t id)
{
    for (unsigned i = 0; i < j->building->floorCount; ++i)
    {
        const BuildingFloor *f = buildingFloor(j->building, i);
        if (f->id == id) return f;
    }
    return 0;
}

const uint8_t *jobFloorStates(const Job *j, const BuildingFloor *f)
{
    if (!f || area(j, f->id) != f) return 0;
    return &j->states[f->firstObject - j->start->firstObject];
}

static int find(const Job *j, uint32_t id, Target *t)
{
    for (unsigned i = 0; i < j->building->floorCount; ++i)
    {
        const BuildingFloor *f = buildingFloor(j->building, i);
        int index = buildingObjectIndex(f, id);
        if (index < 0) continue;
        t->floor = f;
        t->object = buildingObject(f, (unsigned)index);
        t->index = (uint16_t)(f->firstObject - j->start->firstObject + index);
        t->item = buildingItem(t->object)->id;
        return 1;
    }
    return 0;
}

static int panel(unsigned item) { return item >= Z3 && item <= POWER; }
static int bag(uint32_t id) { return id >= JOB_FIRST_BAG && id < JOB_FIRST_BAG + JOB_BAGS; }

static int wired(const Job *j, const Target *t)
{
    if (!(t->object->chained & 1)) return 0; // relations are bidirectional
    for (unsigned i = 0; i < t->floor->linkCount; ++i)
    {
        const BuildingLink *l = buildingLink(t->floor, i);
        Target alarm;
        if (l->kind == BUILDING_ALARM && l->offset == t->object->offset &&
            find(j, l->target, &alarm) && !(j->states[alarm.index] & BUILDING_OFF)) return 1;
    }
    return 0;
}

static uint16_t state(const Job *j, uint32_t id, uint32_t alarmArea)
{
    Target t;
    if (!find(j, id, &t)) return 0;
    uint16_t s = j->states[t.index];
    if (panel(t.item)) s |= CREW_PANEL;
    if ((s & BUILDING_TAKE) && (t.object->state & BUILDING_ACCESS) && !(s & BUILDING_ACCESS))
        s |= CREW_MISSING;
    if ((!alarmArea || alarmArea == t.floor->id) && wired(j, &t)) s |= CREW_WIRED;
    return s;
}

uint16_t jobState(const Job *j, uint32_t id) { return state(j, id, 0); }

// plPlayerAction uses the displayed floor for collisions, microphones and
// alarm/power relations. A stair moves the living on tick one but changes
// the displayed floor on the last tick. Only stairs pass an area as param.
static uint32_t activeArea(const Job *j)
{
    unsigned count = j->plan.burglars + j->plan.guards;
    const CrewActor *a = &j->crew.actors[j->selected < count ? j->selected : 0];
    if (a->action.type == CREW_USE && a->elapsed < a->action.ticks && area(j, a->action.param))
        return a->action.param;
    return a->area;
}

// lsAddSpot starts every lamp on, even Starford's initially off 440221.
// Keep the last displayed point while switched off or on another floor.
enum { UNSEEN = 127, UNLIT = 128 };

const BuildingPoint *jobSpot(const Job *j, unsigned index)
{
    const BuildingSpot *s = buildingSpot(j->building, index);
    return s ? buildingPoint(s, j->spotPhase[index]) : 0;
}

static void showSpot(Job *j, unsigned i, const BuildingSpot *s, uint32_t second)
{
    if (s->count < 2 || second % s->seconds) return;
    unsigned period = 2 * (s->count - 1);
    unsigned step = (second / s->seconds) % period;
    j->spotPhase[i] = (uint8_t)(step < s->count ? step : period - step);
}

static void spotFloor(Job *j)
{
    const BuildingFloor *f = area(j, activeArea(j));
    if (!f) return;
    unsigned floor = f->index - j->building->firstFloor;
    if (j->spotFloor == floor) return;
    j->spotFloor = (uint8_t)floor;
    // lsBuildScrollWindow displays the first position on entering a floor.
    for (unsigned i = 0; i < j->building->spotCount; ++i)
        if (buildingSpot(j->building, i)->floor == floor && !(j->spotPhase[i] & UNLIT))
            j->spotPhase[i] = 0;
}

static void spotTick(Job *j, uint32_t second)
{
    for (unsigned i = 0; i < j->building->spotCount; ++i)
    {
        const BuildingSpot *s = buildingSpot(j->building, i);
        if (j->spotPhase[i] & UNLIT) continue;
        if (s->floor == j->spotFloor) showSpot(j, i, s, second);
        if (!s->contact || !j->start->darkness) continue;
        const BuildingPoint *p = buildingPoint(s, j->spotPhase[i]);
        if (!p) continue;
        uint32_t id = buildingFloor(j->building, s->floor)->id;
        // lsGuyInsideSpot samples living coordinates, including burglars
        // whose track has ended. The far edge is size-6, strictly excluded.
        for (unsigned k = 0; k < CREW_BURGLARS && k < j->plan.burglars; ++k)
        {
            const CrewActor *a = &j->crew.actors[k];
            if (a->area == id && a->x > p->x + 2 && a->x < p->x + s->size - 6 &&
                a->y > p->y + 2 && a->y < p->y + s->size - 6)
                ++j->spotTouches[k];
        }
    }
}

static uint16_t inspect(void *ctx, uint32_t id)
{
    return state(ctx, id, activeArea(ctx));
}

static int blocked(void *ctx, const CrewActor *a, uint16_t x, uint16_t y)
{
    const Job *j = ctx;
    if (x >= 640 || y >= 256) return 1;
    // livCanWalk samples the displayed bitmap, even for an actor elsewhere.
    // Only a failed step on that same floor invokes UnableToWork.
    uint32_t visible = activeArea(j);
    const BuildingFloor *f = area(j, visible);
    if (!buildingBlocked(f, jobFloorStates(j, f), a->x, a->y, a->action.target)) return CREW_CLEAR;
    return a->area == visible ? CREW_BLOCKED : CREW_OFF_FLOOR;
}

static uint8_t microphone(void *ctx, const CrewActor *a)
{
    if (a->area != activeArea(ctx)) return 255;
    return buildingMicroLimit(area(ctx, a->area), a->x, a->y);
}

int jobCanMove(const Job *j, unsigned slot, unsigned direction)
{
    if (slot >= j->plan.burglars) return 0;
    const CrewActor *a = &j->crew.actors[slot];
    const BuildingFloor *f = area(j, a->area);
    return !buildingBlocked(f, jobFloorStates(j, f), a->x, a->y, direction);
}

static int guardSlot(const Job *j, uint32_t id)
{
    for (int i = j->plan.burglars; i < j->plan.burglars + j->plan.guards; ++i)
        if (j->tracks[i].id == id) return i;
    return -1;
}

static int inside(const CrewRoom *r, int x, int y)
{
    return x + 8 >= r->left && x + 8 <= r->left + r->width &&
           y >= r->top && y <= r->top + r->height;
}

static int inReach(const Job *j, unsigned slot, uint32_t id, Target *t)
{
    if (slot >= j->plan.burglars) return 0;
    const CrewActor *a = &j->crew.actors[slot];
    int x = a->x, y = a->y;
    int guard = guardSlot(j, id);
    if (guard >= 0 || bag(id))
    {
        if (a->facing == CREW_LEFT) x -= 9;
        if (a->facing == CREW_RIGHT) x += 9;
        if (a->facing == CREW_UP) y -= 9;
        if (a->facing == CREW_DOWN) y += 9;
        if (bag(id))
        {
            const JobBag *b = &j->bags[id - JOB_FIRST_BAG];
            // lsCalcExactSize gives Item_Beutesack a single point. plGetObjectsList
            // insets the near edge by two pixels perpendicular to the facing axis.
            int horizontal = a->facing == CREW_LEFT || a->facing == CREW_RIGHT;
            return b->loot && b->area == a->area &&
                   b->x >= x + (horizontal ? 0 : 2) && b->x <= x + 14 &&
                   b->y >= y + (horizontal ? 2 : 0) && b->y <= y + 14;
        }
        // tcInsertGuard tests the shifted reach rectangle, not Matt's origin.
        t->item = GUARD;
        const CrewActor *g = &j->crew.actors[guard];
        if (g->area != a->area || g->guardState || x > g->x + 16 || x + 14 < g->x ||
            y > g->y + 23 || y + 14 < g->y) return 0;
        for (unsigned i = 0; i < j->scheduler.roomCount; ++i)
        {
            const CrewRoom *r = &j->rooms[i];
            if (r->area == g->area && inside(r, g->x, g->y) && inside(r, x, y)) return 1;
        }
        return 0;
    }
    return find(j, id, t) && t->floor->id == a->area && (j->states[t->index] & BUILDING_ACCESS) &&
           buildingInReach(t->object, x, y, a->facing);
}

int jobInReach(const Job *j, unsigned slot, uint32_t id)
{
    Target t;
    return inReach(j, slot, id, &t);
}

// TCMAIN.REL 11/13/12 (break seconds, sound, hurt) joined by (item, tool).
// Keep the 56 valid combinations rather than a matrix of mostly empty cells.
typedef struct { uint16_t item, tool, seconds; uint8_t noise, hurt; } ToolUse;
static const ToolUse uses[] = {
    {9201,9510,15,50,30}, {9201,9502,18,10,10}, {9201,9504,30,150,40}, {9201,9501,45,70,150}, {9201,9525,30,70,120},
    {9202,9512,30,150,40}, {9202,9513,75,10,20}, {9202,9522,20,253,10}, {9202,9523,22,230,130},
    {9203,9510,8,72,40}, {9204,9510,8,72,40}, {9204,9514,6,42,20},
    {9205,9505,380,160,55}, {9205,9515,1050,110,65}, {9205,9516,660,120,60}, {9205,9517,480,10,10}, {9205,9522,55,253,30},
    {9207,9505,500,160,50}, {9207,9515,1350,120,70}, {9207,9516,960,130,60}, {9207,9517,540,10,10}, {9207,9522,75,253,30},
    {9210,9520,74,20,30}, {9211,9520,37,20,30}, {9212,9520,114,10,30}, {9213,9520,25,20,30},
    {9228,9505,240,140,50}, {9228,9511,750,170,110}, {9228,9515,600,100,60}, {9228,9516,270,110,55}, {9228,9522,50,253,30},
    {9234,9524,50,10,20}, {9234,9503,13,200,90}, {9234,9504,14,190,90}, {9234,9501,15,200,210},
    {9240,9510,6,55,30}, {9243,9510,7,70,40}, {9243,9503,7,175,76}, {9243,9504,8,175,70}, {9243,9524,30,10,20}, {9243,9501,9,170,180},
    {9250,9502,20,10,10}, {9250,9510,15,50,30}, {9254,9510,60,70,85}, {9262,9510,10,70,36}, {9262,9503,15,80,40},
    {9266,9528,2,10,1}, {9272,9509,25,30,100}, {9272,9501,15,100,210}, {9272,9525,10,160,190},
    {9276,9510,28,60,35}, {9277,9503,18,85,30}, {9277,9510,8,65,32}, {9288,9510,9,55,30}, {9301,9510,5,25,25}, {9304,9510,11,65,40}
};

static uint16_t openTicks(uint16_t item)
{
    // TCMAIN.REL 14: opens(item, Tool_Hand)
    static const uint16_t seconds[][2] = {
        {9254,300},{9250,3},{9201,3},{9202,7},{9262,3},{9203,3},{9240,3},{9243,4},{9204,3},
        {9228,3},{9205,5},{9207,11},{9234,2},{9211,5},{9210,8},{9212,11},{9213,8},{9260,3},
        {9214,6},{9224,4},{9273,4},{9306,6},{9277,5},{9276,6},{9288,2},{9301,2},{9304,4}
    };
    for (unsigned i = 0; i < sizeof seconds / sizeof *seconds; ++i)
        if (seconds[i][0] == item) return (uint16_t)(3 * seconds[i][1]);
    return 0;
}

static int has(const Job *j, uint16_t tool)
{
    if (tool == HAND || tool == FOOT) return 1;
    if (tool == CARD)
        for (unsigned i = j->plan.burglars; i < j->plan.burglars + j->plan.guards; ++i)
            if (j->crew.actors[i].guardState == CREW_KO) return 1;
    return (j->plan.tools >> (tool - MARKET_TOOL)) & 1;
}

// Relation 15: alternative power sources, minimum ability, and protective gear.
static int qualified(const Job *j, unsigned slot, const ToolUse *u)
{
    if (!has(j, u->tool)) return 0;
    const uint8_t *skills = j->plan.people[slot]->ability;
    if (u->item == GUARD) return j->tracks[slot].combat != 0;
    switch (u->tool)
    {
        case HAND: case FOOT: return j->tracks[slot].combat >= 10;
        case 9502: return skills[1] >= 100;
        case 9505: return skills[3] >= 40 && has(j, 9519);
        case 9511: return skills[3] >= 60 && has(j, 9519);
        case 9512: return skills[1] >= 60 && has(j, 9519);
        case 9513: return skills[1] >= 50;
        case 9515: return skills[3] >= 90 && has(j, 9521);
        case 9516: return skills[3] >= 110 && has(j, 9521);
        case 9517: return skills[3] >= 180;
        case 9520: return skills[4] >= 20 && (has(j, 9518) || has(j, 9519));
        case 9522: return skills[2] >= 30;
        case 9523: return skills[3] >= 30;
        default: return 1;
    }
}

static int32_t adjust(int32_t value, int factor, int percent)
{
    return value + value * (percent * (factor - 128) / 127) / 100;
}

// dataappl.c:tcGetGuyState. Each CalcValue clamps independently, including
// the stamina adjustment before strength can lower the result again.
static uint8_t condition(const MarketPerson *p, uint8_t health)
{
    int32_t state = adjust(health, p->stamina, 50);
    state = adjust(state > 255 ? 255 : state, p->strength, 15);
    return state > 255 ? 255 : (uint8_t)state;
}

static int32_t penalty(int32_t value, int stat, int percent)
{
    return adjust(value, 127 + (255 - stat) / 2, percent);
}

// tcGuyUsesTool, deterministic planner time. Preserve integer truncation
// between adjustments (notably 15s and 10s for Matt with the crowbar).
static uint16_t useTicks(const Job *j, unsigned slot, const ToolUse *u, uint8_t *timing)
{
    const MarketPerson *p = j->plan.people[slot];
    int32_t v = u->seconds;
    int ability = 255;
    switch (u->tool)
    {
        case HAND: case FOOT: case 9509:
            ability = j->tracks[slot].combat;
            v = penalty(penalty(v, p->skill, 5), p->strength, 10);
            break;
        case 9503: case 9504: case 9523:
            if (u->tool == 9523) ability = p->ability[3];
            v = penalty(penalty(v, p->strength, 5), p->stamina, 10);
            break;
        case 9513:
            ability = p->ability[1];
            v = penalty(penalty(v, p->stamina, 5), p->skill, 10);
            break;
        case 9514: case 9524: case 9512: case 9510:
            if (u->tool == 9512) ability = p->ability[1];
            v = penalty(penalty(v, p->strength, 10), p->skill, 10);
            break;
        case 9511: case 9515: case 9516: case 9505: case 9502:
            ability = p->ability[u->tool == 9502 ? 1 : 3];
            v = penalty(v, p->skill, 10);
            break;
        case 9517: case 9520: case 9522:
            ability = p->ability[u->tool == 9517 ? 3 : u->tool == 9520 ? 4 : 2];
            v = penalty(penalty(v, p->intelligence, 10), p->skill, 10);
            break;
    }
    if (timing) *timing = ability;
    v = penalty(v, ability, 50);
    if (u->item == 9211 || u->item == TOP) v = adjust(v, 255, u->item == TOP ? 50 : 30);
    v = adjust(v, 120 + j->plan.uncertainty / 2, 20);
    v = adjust(v, 127 + p->panic / 2, 10);
    if (v < u->seconds) v = u->seconds;
    return (uint16_t)(3 * v);
}

static const ToolUse *toolUse(const Job *j, unsigned slot, uint16_t item, uint32_t tool)
{
    for (unsigned i = 0; i < sizeof uses / sizeof *uses; ++i)
        if (uses[i].item == item && uses[i].tool == tool && qualified(j, slot, uses + i)) return uses + i;
    return 0;
}

static uint8_t useNoise(const MarketPerson *p, const ToolUse *u)
{
    int32_t noise = u ? adjust(adjust(u->noise, 255 - p->skill, 10), p->panic, 5) : 5;
    return noise > 255 ? 255 : (uint8_t)noise;
}

// Owner 0 = still on its original link. Owners 1..4 = carried, 5..12 = bags.
// A DROP transfers *all* links of one loot ID, as in take_RelId. This keeps
// separate sources of cash additive without ever duplicating their ROM value.
static unsigned linkIndex(const Job *j, const BuildingFloor *f, unsigned i)
{
    return f->firstLink - j->start->firstLink + i;
}

uint32_t jobLoot(const Job *j, uint16_t loot)
{
    uint32_t value = 0;
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        for (unsigned i = 0; i < f->linkCount; ++i)
        {
            unsigned owner = j->owner[linkIndex(j, f, i)];
            if (!owner || owner >= BAG_OWNER) continue;
            const BuildingLink *l = buildingLink(f, i);
            if (!loot || l->target == loot) value += l->value;
        }
    }
    return value;
}

// For a stationary object take a single link, for a bag its full contents.
static int canCarry(const Job *j, unsigned slot, unsigned source, int link, uint32_t loot)
{
    const MarketPerson *p = j->plan.people[slot];
    uint32_t capacity = (p->strength + p->stamina) * 200UL;
    uint32_t weight = 0, volume = 0;
    int found = 0;
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        for (unsigned i = 0; i < f->linkCount; ++i)
        {
            unsigned index = linkIndex(j, f, i), owner = j->owner[index];
            const BuildingLink *l = buildingLink(f, i);
            if (l->kind != BUILDING_LOOT) continue;
            int match = l->target == loot && owner == source && (link < 0 || index == (unsigned)link);
            if (match) found = 1;
            if (!match && owner != slot + 1) continue;
            const MarketLoot *piece = marketLoot((uint16_t)l->target);
            weight += piece->weight;
            volume += piece->volume;
        }
    }
    return found && weight <= capacity && volume <= capacity;
}

static int lootIndex(const Job *j, const Target *t, uint32_t loot)
{
    for (unsigned i = 0; i < t->floor->linkCount; ++i)
    {
        const BuildingLink *l = buildingLink(t->floor, i);
        unsigned index = linkIndex(j, t->floor, i);
        if (l->kind == BUILDING_LOOT && l->offset == t->object->offset &&
            l->target == loot && !j->owner[index]) return (int)index;
    }
    return -1;
}

static uint32_t destination(const Target *t)
{
    for (unsigned i = 0; i < t->floor->linkCount; ++i)
    {
        const BuildingLink *l = buildingLink(t->floor, i);
        if (l->kind == BUILDING_STAIR && l->offset == t->object->offset) return l->target;
    }
    return 0;
}

// A Z menu checks several actions on the same target. Resolve reach and
// the floor index once per query, not once per candidate tool.
static uint16_t workTicks(const Job *j, unsigned slot, const Target *t, uint8_t type, uint32_t param)
{
    uint16_t item = t->item;
    if (item != GUARD)
    {
        uint8_t s = j->states[t->index];
        if (s & BUILDING_BUSY) return 0;
        if (type == CREW_OPEN || type == CREW_CLOSE)
        {
            if ((!panel(item) && !(s & BUILDING_UNLOCKED)) ||
                (!!(s & BUILDING_OPEN) == (type == CREW_OPEN))) return 0;
            return openTicks(item);
        }
        if (type == CREW_TAKE)
        {
            if (!(s & (BUILDING_TAKE | BUILDING_OPEN))) return 0;
            int index = lootIndex(j, t, param);
            return index >= 0 && canCarry(j, slot, 0, index, param) ? 9 : 0;
        }
        if (type != CREW_USE) return 0;
        if (item == STAIRS) return param == t->floor->id && area(j, destination(t)) ? 24 : 0;
        if (panel(item) && !(s & BUILDING_OPEN)) return 0;
        if ((s & BUILDING_UNLOCKED) && item != CLOCK)
            return item == WINDOW && !param && (s & BUILDING_OPEN) && has(j, LADDER) &&
                   j->building->id != 509105UL ? 18 : 0;
    }
    if (type != CREW_USE) return 0;
    const ToolUse *u = toolUse(j, slot, item, param);
    return u ? useTicks(j, slot, u, 0) : 0;
}

uint16_t jobWorkTicks(const Job *j, unsigned slot, uint8_t type, uint32_t id, uint32_t param)
{
    if (slot >= j->plan.burglars) return 0;
    if (bag(id))
    {
        unsigned index = (unsigned)(id - JOB_FIRST_BAG);
        const JobBag *b = &j->bags[index];
        if (b->busy) return 0;
        if (type == CREW_DROP && !b->loot && canCarry(j, slot, slot + 1, -1, param)) return 9;
        if (type == CREW_TAKE && b->loot == param && jobInReach(j, slot, id) &&
            canCarry(j, slot, BAG_OWNER + index, -1, param)) return 9;
        return 0;
    }
    Target t;
    return inReach(j, slot, id, &t) ? workTicks(j, slot, &t, type, param) : 0;
}

static int offer(CrewAction *out, unsigned *index, uint8_t type, uint32_t id, uint32_t param, uint16_t ticks)
{
    if (!ticks) return 0;
    if (*index) { --*index; return 0; }
    *out = (CrewAction){type, ticks, id, param};
    return 1;
}

int jobActionAt(const Job *j, unsigned slot, uint32_t id, unsigned index,
                CrewAction *out, uint8_t *noise)
{
    if (!out) return 0;
    if (noise) *noise = 0;
    if (bag(id))
    {
        uint16_t loot = j->bags[id - JOB_FIRST_BAG].loot;
        return offer(out, &index, CREW_TAKE, id, loot, jobWorkTicks(j, slot, CREW_TAKE, id, loot));
    }
    Target t;
    if (!inReach(j, slot, id, &t)) return 0;
    uint16_t item = t.item;
    if (item != GUARD)
    {
        uint8_t state = j->states[t.index];
        if (state & BUILDING_BUSY) return 0;
        const BuildingFloor *f = t.floor;
        if (state & (BUILDING_OPEN | BUILDING_TAKE))
            for (unsigned i = 0; i < f->linkCount; ++i)
            {
                const BuildingLink *l = buildingLink(f, i);
                if (l->kind == BUILDING_LOOT && l->offset == t.object->offset &&
                    !j->owner[linkIndex(j, f, i)] &&
                    offer(out, &index, CREW_TAKE, id, l->target,
                          workTicks(j, slot, &t, CREW_TAKE, l->target))) return 1;
            }
        if (offer(out, &index, CREW_OPEN, id, 0, workTicks(j, slot, &t, CREW_OPEN, 0))) return 1;
        uint32_t param = item == STAIRS ? f->id : 0;
        if ((item == WINDOW || item == STAIRS) &&
            offer(out, &index, CREW_USE, id, param, workTicks(j, slot, &t, CREW_USE, param))) return 1;
    }
    for (unsigned k = 0; k < sizeof uses / sizeof *uses; ++k)
        if (uses[k].item == item && offer(out, &index, CREW_USE, id, uses[k].tool,
                                          workTicks(j, slot, &t, CREW_USE, uses[k].tool)))
        {
            if (noise) *noise = useNoise(j->plan.people[slot], uses + k);
            return 1;
        }
    return item != GUARD && offer(out, &index, CREW_CLOSE, id, 0, workTicks(j, slot, &t, CREW_CLOSE, 0));
}

// Walk the bags, guards and reverse draw order without allocating a list of
// floor objects. Multiple tools or contents do not add extra X/Y stops.
static int target(const Job *j, unsigned slot, CrewAction *out, int step)
{
    if (!out || slot >= j->plan.burglars) return 0;
    const CrewActor *a = &j->crew.actors[slot];
    const BuildingFloor *f = area(j, a->area);
    if (!f) return 0;
    unsigned dynamic = JOB_BAGS + j->plan.guards, count = dynamic + f->objectCount;
    unsigned pos = count - 1;
    if (step)
    {
        int guard = guardSlot(j, out->target);
        if (bag(out->target)) pos = out->target - JOB_FIRST_BAG;
        else if (guard >= 0) pos = JOB_BAGS + guard - j->plan.burglars;
        else
        {
            int i = buildingObjectIndex(f, out->target);
            if (i < 0) return 0;
            pos -= i;
        }
    }
    unsigned best = JOB_LINKS + 2;
    for (unsigned n = 0; n < count; ++n)
    {
        if (step < 0) pos = pos ? pos - 1 : count - 1;
        else pos = pos + 1 == count ? 0 : pos + 1;
        uint32_t id;
        if (pos < JOB_BAGS)
        {
            if (!j->bags[pos].loot) continue;
            id = JOB_FIRST_BAG + pos;
        }
        else if (pos < dynamic) id = j->tracks[j->plan.burglars + pos - JOB_BAGS].id;
        else
        {
            const BuildingObject *o = buildingObject(f, count - 1 - pos);
            if (!buildingInReach(o, a->x, a->y, a->facing)) continue;
            id = f->base + o->offset;
        }
        CrewAction action;
        if (!jobActionAt(j, slot, id, 0, &action, 0)) continue;
        if (step || pos < dynamic)
        {
            *out = action;
            return 1;
        }
        // Keep the original A priority: loot in relation order before
        // open/use in draw order. Only suggest closing as a last resort.
        unsigned rank = JOB_LINKS + (action.type == CREW_CLOSE);
        if (action.type == CREW_TAKE)
        {
            Target t;
            if (!find(j, id, &t)) continue;
            rank = lootIndex(j, &t, action.param);
        }
        if (rank < best) { best = rank; *out = action; }
    }
    return best < JOB_LINKS + 2;
}

int jobSuggest(const Job *j, unsigned slot, CrewAction *out) { return target(j, slot, out, 0); }

int jobCycleTarget(const Job *j, unsigned slot, CrewAction *out, int step)
{
    return (step == -1 || step == 1) && target(j, slot, out, step);
}

static void transferBag(Job *j, unsigned slot, unsigned index, int dropping)
{
    const CrewActor *a = &j->crew.actors[slot];
    JobBag *b = &j->bags[index];
    unsigned from = dropping ? slot + 1 : BAG_OWNER + index;
    unsigned to = dropping ? BAG_OWNER + index : slot + 1;
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        for (unsigned i = 0; i < f->linkCount; ++i)
        {
            uint8_t *owner = &j->owner[linkIndex(j, f, i)];
            if (*owner == from && buildingLink(f, i)->target == a->action.param) *owner = (uint8_t)to;
        }
    }
    *b = (JobBag){a->area, a->x, a->y, dropping ? (uint16_t)a->action.param : 0, 0};
}

static int togglePanel(Job *j, const Target *t)
{
    j->states[t->index] ^= BUILDING_OFF;
    if (t->item == POWER)
        for (unsigned i = 0; i < j->building->spotCount; ++i)
        {
            const BuildingSpot *s = buildingSpot(j->building, i);
            if (s->controller != t->floor->base + t->object->offset) continue;
            if (j->states[t->index] & BUILDING_OFF) j->spotPhase[i] |= UNLIT;
            else
            {
                j->spotPhase[i] &= ~UNLIT;
                if (s->floor == j->spotFloor) showSpot(j, i, s, j->crew.ticks / 3);
            }
        }
    if (!(j->states[t->index] & BUILDING_OFF)) return CREW_RESTORED;
    if (t->item == TOP) return CREW_TOP_OFF;
    if (t->item == POWER && t->floor->id == activeArea(j))
        for (unsigned i = 0; i < t->floor->linkCount; ++i)
        {
            const BuildingLink *l = buildingLink(t->floor, i);
            Target device;
            if (l->kind == BUILDING_POWER && l->offset == t->object->offset &&
                find(j, l->target, &device) && wired(j, &device)) return CREW_POWER_CUT;
        }
    return CREW_CHANGED;
}

static uint8_t byteValue(int32_t value)
{
    return value < 0 ? 0 : value > 255 ? 255 : (uint8_t)value;
}

static void damage(Job *j, unsigned slot, int factor)
{
    j->health[slot] = byteValue(adjust(j->health[slot], factor, 90));
    j->fatigue.condition[slot] = condition(j->plan.people[slot], j->health[slot]);
}

static int injury(Job *j, unsigned slot, const ToolUse *u)
{
    const MarketPerson *p = j->plan.people[slot];
    unsigned danger = byteValue(adjust(u->hurt, 255 - p->skill, 30));
    danger = byteValue(adjust(danger, 255 - p->stamina, 10));
    danger = byteValue(adjust(danger, p->panic, 5));
    if (danger <= 40u + j->plan.randomBelow(j->plan.context, 215) ||
        j->plan.randomBelow(j->plan.context, 10) != 1) return 0;
    damage(j, slot, 127 - (int)danger);
    return (int)danger;
}

// tcGuyUsesToolInPlayer only discounts the recomputed estimate, never
// the saved minimum. Even a matching plan consumes the same draws.
static uint16_t liveTicks(Job *j, unsigned slot, const ToolUse *u, uint16_t saved)
{
    uint8_t ability;
    uint16_t seconds = useTicks(j, slot, u, &ability) / 3;
    if (ability < j->plan.randomBelow(j->plan.context, 230) && ability >= 20 &&
        j->plan.randomBelow(j->plan.context, ability / 20) == 1)
        seconds = (uint16_t)adjust(seconds, ability / 2, 10);
    return saved > 3u * seconds ? saved : (uint16_t)(3u * seconds);
}

// Different from the timing skill: e.g. crowbars always train locks.
static void practice(MarketPractice *p, uint16_t tool)
{
    unsigned skill;
    switch (tool)
    {
        case HAND: case FOOT: case 9509: skill = 6; break;
        case 9502: case 9510: case 9512: case 9513: case 9514: case 9524: skill = 1; break;
        case 9522: skill = 2; break;
        case 9505: case 9511: case 9515: case 9516: case 9517: case 9523: skill = 3; break;
        case 9520: skill = 4; break;
        default: return;
    }
    if (p->uses[skill] < 62) ++p->uses[skill]; // 7 + 4*62 already reaches 255
}

static int work(void *ctx, Crew *c, uint8_t slot)
{
    Job *j = ctx;
    CrewActor *a = &c->actors[slot];
    CrewAction *action = &a->action;
    uint32_t id = action->target;
    int first = a->elapsed == 1;
    Target t = {0};
    int object = find(j, id, &t);
    if (slot >= j->plan.burglars)
    {
        // Guards use the recorded patrol even when doors are locked. CONTROL
        // (including clock resets and tamper alarms) is handled in crew.c.
        if (!object || t.floor->id != a->area) return CREW_SKIP;
        if (action->type == CREW_CONTROL) return CREW_OK;
        if (j->states[t.index] & BUILDING_BUSY) return CREW_RETRY;
    }
    else if (first)
    {
        if ((object && (j->states[t.index] & BUILDING_BUSY)) ||
            (bag(id) && j->bags[id - JOB_FIRST_BAG].busy)) return CREW_RETRY;
        uint16_t ticks = jobWorkTicks(j, slot, action->type, id, action->param);
        if (!ticks) { ++j->skipped; return CREW_SKIP; }
        if (action->type == CREW_USE)
        {
            if (object && t.item == STAIRS) a->area = destination(&t);
            const ToolUse *u = toolUse(j, slot, object ? t.item : GUARD, action->param);
            a->noise = useNoise(j->plan.people[slot], u);
            if (j->plan.randomBelow && object && t.item == WINDOW && !action->param)
            {
                // Climbing through an open window is a tool-less ACTION_USE.
                // No hurt/break relation, but both first rolls still run.
                j->plan.randomBelow(j->plan.context, 215);
                j->plan.randomBelow(j->plan.context, 230);
                if (action->ticks < ticks) action->ticks = ticks;
            }
            else if (j->plan.randomBelow && u)
            {
                if (object && injury(j, slot, u)) a->ended = 2;
                action->ticks = liveTicks(j, slot, u, action->ticks);
                practice(&j->practice[slot], u->tool);
                if (a->ended) return CREW_OK; // touch still checked, no busy reservation
            }
            else if (action->ticks < ticks) action->ticks = ticks;
            if (!object)
            {
                uint32_t total = (uint32_t)j->killSeconds[slot] + action->ticks / 3;
                j->killSeconds[slot] = total > UINT16_MAX ? UINT16_MAX : (uint16_t)total;
            }
        }
        if (object && t.item != STAIRS) j->states[t.index] |= BUILDING_BUSY;
        if (bag(id)) j->bags[id - JOB_FIRST_BAG].busy = 1;
    }
    if (a->elapsed != action->ticks) return CREW_OK;
    if (bag(id))
    {
        transferBag(j, slot, (unsigned)(id - JOB_FIRST_BAG), action->type == CREW_DROP);
        return CREW_OK;
    }
    if (!object)
    {
        if (j->plan.randomBelow && j->tracks[slot].combat < j->scheduler.guardStrength)
            damage(j, slot, 0);
        return CREW_OK; // crew.c resolves the held guard
    }
    uint8_t *s = &j->states[t.index];
    *s &= (uint8_t)~BUILDING_BUSY;
    switch (action->type)
    {
        case CREW_OPEN:
            if (t.item == 9214) ++j->openedWC; // Item_WC in plPlayerAction
            *s |= BUILDING_OPEN;
            break;
        case CREW_CLOSE: *s &= (uint8_t)~BUILDING_OPEN; break;
        case CREW_TAKE:
        {
            int index = lootIndex(j, &t, action->param);
            if (index < 0) return CREW_SKIP;
            j->owner[index] = (uint8_t)(slot + 1);
            if (*s & BUILDING_TAKE) *s &= (uint8_t)~BUILDING_ACCESS;
            break;
        }
        case CREW_USE:
            if (t.item == STAIRS || t.item == CLOCK) break;
            if (panel(t.item)) return togglePanel(j, &t);
            if (t.item == WINDOW && !action->param)
            {
                uint16_t *pos = (*s & BUILDING_VERTICAL) ? &a->x : &a->y;
                unsigned edge = (*s & BUILDING_VERTICAL) ? t.object->x : t.object->y;
                int next = *pos + (*pos < edge ? 25 : -25);
                if (next < 0 || next >= ((*s & BUILDING_VERTICAL) ? 640 : 256)) return CREW_SKIP;
                *pos = (uint16_t)next;
                break;
            }
            *s |= BUILDING_UNLOCKED;
            if (marketTool((uint16_t)action->param)->effect & 1) *s |= BUILDING_OPEN;
            return CREW_CHANGED;
    }
    return CREW_OK;
}

static uint16_t randomBelow(void *ctx, uint16_t exclusive)
{
    const Job *j = ctx;
    return j->plan.randomBelow(j->plan.context, exclusive);
}

static int loadFloors(Job *j)
{
    CrewJob *s = &j->scheduler;
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        if (s->objectCount + f->objectCount > JOB_OBJECTS || s->roomCount + f->roomCount > JOB_ROOMS ||
            linkIndex(j, f, f->linkCount) > JOB_LINKS) return 0;
        for (unsigned i = 0; i < f->objectCount; ++i)
            j->states[s->objectCount++] = buildingObject(f, i)->state;
        for (unsigned i = 0; i < f->roomCount; ++i)
        {
            const BuildingRoom *r = buildingRoom(f, i);
            j->rooms[s->roomCount++] = (CrewRoom){f->id, r->left, r->top, r->width, r->height};
        }
        for (unsigned i = 0; i < f->linkCount; ++i)
        {
            const BuildingLink *l = buildingLink(f, i);
            j->owner[linkIndex(j, f, i)] = 0;
            if (l->kind == BUILDING_CLOCK)
            {
                if (s->clockCount == JOB_CLOCKS || l->value > UINT16_MAX) return 0;
                j->clocks[s->clockCount++] = (CrewClock){l->target, (uint16_t)l->value, 0};
            }
            if (l->kind == BUILDING_LOOT && (l->target > UINT16_MAX || !marketLoot((uint16_t)l->target))) return 0;
        }
    }
    return 1;
}

static int placeGuard(const Job *j, CrewTrack *track)
{
    if (track->id - 508500UL >= CREW_GUARDS) return 0;
    unsigned mask = 1u << (track->id - 508500UL);
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        if (!(f->guardMask & mask)) continue;
        unsigned i = (f->guardMask & (mask - 1)) || !f->startX[4] ? 5 : 4;
        track->area = f->id;
        track->x = f->startX[i];
        track->y = f->startY[i];
        return track->x && track->y;
    }
    return 0;
}

int jobKarateOpa(const Job *j)
{
    return j->crew.ticks == 200 * 3 && j->building->id == 509005UL && !j->plan.preview;
}

static int flee(void *context, const Crew *crew)
{
    Job *j = context;
    // plPlayerAction checks morale, then tcKarateOpa, before NextAction.
    int morale = j->plan.randomBelow && lookoutClock(&j->lookout, crew);
    return morale || jobKarateOpa(j);
}

static void afterAction(void *context, const Crew *crew, uint8_t slot)
{
    Job *j = context;
    j->warnings |= lookoutActor(&j->lookout, crew, slot, crew->flags & CREW_QUIET);
}

int jobInit(Job *j, const JobPlan *plan)
{
    if (!j || !plan || plan->guards > CREW_GUARDS || plan->burglars > CREW_BURGLARS) return 0;
    const BuildingDef *b = buildingFind(plan->building);
    if (!b || b->spotCount > JOB_SPOTS) return 0;
    j->building = b;
    j->start = buildingFloor(b, 0);
    j->plan = *plan;
    if (!j->plan.burglars) j->plan.burglars = 1;
    if (!plan->tracks && (j->plan.burglars != 1 || plan->guards)) return 0;
    if (j->plan.rng)
    {
        j->plan.context = &j->plan.rng;
        j->plan.randomBelow = gameDrawBelow;
    }
    j->fatigue = (CrewFatigue){0};
    for (unsigned i = 0; i < j->plan.burglars + j->plan.guards; ++i)
    {
        CrewTrack *t = &j->tracks[i];
        *t = plan->tracks ? plan->tracks[i] : (CrewTrack){.id = MARKET_MATT};
        if (i < j->plan.burglars)
        {
            if (t->id > UINT16_MAX || !marketPerson((uint16_t)t->id)) return 0;
            if (!j->plan.people[i]) j->plan.people[i] = marketPerson((uint16_t)t->id);
            j->health[i] = j->plan.people[i]->health;
            j->fatigue.condition[i] = condition(j->plan.people[i], j->health[i]);
            j->practice[i] = (MarketPractice){0};
            if (!t->combat) t->combat = j->plan.people[i]->ability[6];
            t->area = j->start->id;
            t->x = j->start->startX[i];
            t->y = j->start->startY[i];
            j->killSeconds[i] = 0;
            j->spotTouches[i] = 0;
        }
        else if (!placeGuard(j, t)) return 0;
    }
    j->plan.tracks = j->tracks;
    j->scheduler = (CrewJob){
        .tracks = j->tracks, .rooms = j->rooms, .clocks = j->clocks, .building = b->id,
        .policeSeconds = b->policeSeconds, .burglars = j->plan.burglars, .guards = j->plan.guards,
        .guardRate = b->guardRate, .guardStrength = b->guardStrength,
        .maxVolume = b->maxVolume, .radioGuarding = b->radioGuarding, .softShoes = (uint8_t)has(j, SHOES),
        .context = j, .randomBelow = j->plan.randomBelow ? randomBelow : 0,
        .blocked = blocked, .microLimit = microphone, .inspect = inspect, .work = work,
        .flee = j->plan.preview ? 0 : flee,
        .afterAction = j->plan.randomBelow ? afterAction : 0,
        .fatigue = j->plan.randomBelow ? &j->fatigue : 0
    };
    for (unsigned i = 0; i < JOB_BAGS; ++i) j->bags[i] = (JobBag){0};
    j->skipped = 0;
    j->selected = 0;
    j->warnings = j->injuries = j->motion = 0;
    j->openedWC = 0;
    if (!lookoutInit(&j->lookout, &j->plan) || !loadFloors(j) || !crewInit(&j->crew, &j->scheduler)) return 0;
    j->spotFloor = UINT8_MAX;
    for (unsigned i = 0; i < b->spotCount; ++i) j->spotPhase[i] = UNSEEN;
    if (b->spotCount) spotFloor(j);
    return 1;
}

void jobFlee(Job *j)
{
    if (j->crew.result != CREW_RUNNING) return;
    j->crew.flags |= CREW_EMERGENCY;
    for (unsigned i = 0; i < j->plan.burglars; ++i) j->crew.actors[i].ended = 1;
}

int jobTick(Job *j)
{
    if (j->crew.result != CREW_RUNNING) return j->crew.result;
    j->openedWC = 0;
    j->warnings = j->lookout.quietMask = 0;
    // plDisplayTimer moves lights before the once-per-second sample,
    // which in turn precedes this tick's walking and switch operations.
    if (j->building->spotCount)
    {
        if (j->building->floorCount > 1) spotFloor(j);
        uint32_t tick = j->crew.ticks + 1;
        if (!(tick % 3)) spotTick(j, tick / 3);
    }
    int result = crewStep(&j->crew, &j->motion);
    if (j->building->spotCount && j->building->floorCount > 1) spotFloor(j);
    j->injuries = 0;
    for (unsigned i = 0; i < j->plan.burglars; ++i)
        if (j->crew.actors[i].ended == 31)
        {
            j->injuries |= (uint8_t)(1u << i);
            j->crew.actors[i].ended = 32;
        }
    if (j->plan.randomBelow) j->warnings |= lookoutTick(&j->lookout, &j->crew);
    return result;
}

int jobStart(Job *j, unsigned slot, CrewAction action)
{
    if (slot >= j->plan.burglars || j->tracks[slot].size || j->crew.result != CREW_RUNNING || !action.ticks) return 0;
    CrewActor *a = &j->crew.actors[slot];
    if (a->ended >= 2 || a->elapsed != a->action.ticks) return 0;
    switch (action.type)
    {
        case CREW_WAIT: break;
        case CREW_GO:
            if (!jobCanMove(j, slot, action.target)) return 0;
            break;
        case CREW_SIGNAL: case CREW_WAIT_SIGNAL:
        {
            unsigned i = 0;
            while (i < j->plan.burglars && j->tracks[i].id != action.target) ++i;
            if (i == j->plan.burglars || i == slot || (action.type == CREW_WAIT_SIGNAL && action.ticks != 1)) return 0;
            break;
        }
        default:
            if (action.ticks != jobWorkTicks(j, slot, action.type, action.target, action.param)) return 0;
            break;
    }
    a->action = action;
    a->elapsed = 0;
    a->ended = 0;
    return 1;
}

int jobAtCar(const Job *j)
{
    for (unsigned i = 0; i < j->plan.burglars; ++i)
    {
        const CrewActor *a = &j->crew.actors[i];
        int dx = (int)a->x - j->building->carX - 8;
        int dy = (int)a->y - j->building->carY - 8;
        if (a->area != j->start->id || ((dx < -16 || dx > 16) && (dy < -16 || dy > 16))) return 0;
    }
    return 1;
}
