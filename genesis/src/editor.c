#include "editor.h"
#include "market.h" // database ID ranges, no market state

_Static_assert(sizeof(Editor) + 4096 <= 12 * 1024, "plan and SRAM staging budget");

// Crew streams can start at odd addresses. Keep all accesses byte-wise.
static uint16_t get16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0] << 8 | p[1]); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)get16(p) << 16 | get16(p + 2); }

static void put16(uint8_t *p, uint16_t n)
{
    p[0] = (uint8_t)(n >> 8);
    p[1] = (uint8_t)n;
}

static uint16_t readAction(const uint8_t *p, uint16_t left, CrewAction *a)
{
    static const uint8_t lengths[] = {0, 4, 3, 7, 7, 11, 11, 11, 7, 7};
    if (!left || !p[0] || p[0] >= sizeof lengths) return 0;
    uint16_t n = lengths[p[0]];
    if (left < n) return 0;
    a->type = p[0];
    a->ticks = get16(p + 1);
    a->target = n >= 7 ? get32(p + 3) : n == 4 ? p[3] : 0;
    a->param = n == 11 ? get32(p + 7) : 0;
    return n;
}

static unsigned peer(const Editor *e, uint32_t id)
{
    for (unsigned i = 0; i < e->burglars; ++i)
        if (e->actors[i].id == id) return i;
    return e->burglars;
}

// Check static references, not whether an actor can do the work at this tick.
// A partner may have moved loot, opened a window, or unlocked a door by then.
static int workTarget(const BuildingDef *b, const CrewAction *a)
{
    enum { WINDOW = 9234, STAIRS = 9238, FIRST_BAG = 9701, BAGS = 8, FIRST_GUARD = 508500 };
    uint32_t id = a->target, param = a->param;
    int bag = id - FIRST_BAG < BAGS;
    int tool = param - MARKET_TOOL < MARKET_TOOLS;
    if (a->type == CREW_TAKE || a->type == CREW_DROP)
    {
        if (a->ticks != 9 || param - MARKET_LOOT >= MARKET_LOOTS) return 0;
        if (a->type == CREW_DROP || bag) return bag;
    }
    for (unsigned i = 0; i < b->floorCount; ++i)
    {
        const BuildingFloor *f = buildingFloor(b, i);
        if (id - FIRST_GUARD < CREW_GUARDS && (f->guardMask & (1u << (id - FIRST_GUARD))))
            return a->type == CREW_USE && tool;
        int index = buildingObjectIndex(f, id);
        if (index < 0) continue;
        const BuildingObject *o = buildingObject(f, (unsigned)index);
        if (!(o->state & BUILDING_ACCESS)) return 0;
        if (a->type == CREW_OPEN || a->type == CREW_CLOSE) return !param;
        if (a->type == CREW_USE)
        {
            uint16_t item = buildingItem(o)->id;
            if (!param) return item == WINDOW && a->ticks == 18;
            if (item != STAIRS) return tool;
            if (param != f->id || a->ticks != 24) return 0;
        }
        for (unsigned j = 0; j < f->linkCount; ++j)
        {
            const BuildingLink *link = buildingLink(f, j);
            if (link->offset != o->offset) continue;
            if (a->type == CREW_USE && link->kind == BUILDING_STAIR) return 1;
            if (a->type == CREW_TAKE && link->kind == BUILDING_LOOT && param == link->target) return 1;
        }
        return 0;
    }
    return 0;
}

static int legal(const Editor *e, unsigned slot, const CrewAction *a)
{
    if (!a->ticks) return 0;
    switch (a->type)
    {
        case CREW_WAIT: return !a->target && !a->param;
        case CREW_GO:
            return !a->param && (a->target == CREW_LEFT || a->target == CREW_RIGHT ||
                                 a->target == CREW_UP || a->target == CREW_DOWN);
        case CREW_WAIT_SIGNAL: case CREW_SIGNAL:
            return !a->param && a->ticks == (a->type == CREW_SIGNAL ? CREW_RADIO_TICKS : 1) &&
                   a->target != e->actors[slot].id && peer(e, a->target) < e->burglars;
        case CREW_USE: case CREW_TAKE: case CREW_DROP: case CREW_OPEN: case CREW_CLOSE:
            return workTarget(e->building, a);
        default: return 0; // CONTROL is guard-only
    }
}

int editorInit(Editor *e, uint32_t building, const CrewTrack *roster, unsigned count)
{
    const BuildingDef *b = buildingFind(building);
    if (!e || !b || !roster || !count || count > CREW_BURGLARS ||
        roster[0].id != MARKET_MATT || roster[0].size) return 0;
    if (building == 509019 && (count != 4 || roster[1].id != 9803 || roster[2].id != 9805 ||
        roster[3].id != MARKET_MARC || !roster[1].size || !roster[2].size || !roster[3].size)) return 0;
    e->building = b;
    e->burglars = 0;
    e->used = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        const CrewTrack *t = roster + i;
        if (t->id - MARKET_MATT >= MARKET_PEOPLE || peer(e, t->id) != i ||
            (t->size && !t->data)) return 0;
        e->actors[i] = (EditorActor){.id = t->id, .combat = t->combat, .size = t->size,
                                    .script = t->size ? t->data : 0};
        ++e->burglars;
    }
    // Validate scripts only after the complete radio roster is available.
    for (unsigned i = 0; i < count; ++i)
    {
        EditorActor *actor = &e->actors[i];
        for (uint16_t pos = 0; pos < actor->size; )
        {
            CrewAction a;
            uint16_t n = readAction(actor->script + pos, actor->size - pos, &a);
            if (!n || !legal(e, i, &a)) return 0;
            actor->last = pos;
            actor->ticks += a.ticks;
            pos += n;
        }
    }
    return 1;
}

int editorEditable(const Editor *e, unsigned slot)
{
    return e && slot < e->burglars && !e->actors[slot].script;
}

uint16_t editorFree(const Editor *e) { return e ? EDITOR_BYTES - e->used : 0; }

static uint16_t start(const Editor *e, unsigned slot)
{
    uint16_t offset = 0;
    for (unsigned i = 0; i < slot; ++i)
        if (!e->actors[i].script) offset += e->actors[i].size;
    return offset;
}

int editorAppend(Editor *e, unsigned slot, CrewAction a)
{
    if (!editorEditable(e, slot) || !legal(e, slot, &a)) return 0;
    EditorActor *actor = &e->actors[slot];
    uint16_t offset = start(e, slot);
    // The usual held-pad path neither shifts bytes nor needs any free space.
    if (a.type == CREW_GO && actor->size)
    {
        uint8_t *last = e->data + offset + actor->last;
        if (*last == CREW_GO && last[3] == a.target && get16(last + 1) <= UINT16_MAX - a.ticks)
        {
            put16(last + 1, (uint16_t)(get16(last + 1) + a.ticks));
            actor->ticks += a.ticks;
            return 1;
        }
    }
    uint8_t record[11];
    uint16_t n = crewWrite(record, sizeof record, a);
    if (!n || n > editorFree(e)) return 0;
    uint16_t end = offset + actor->size;
    for (uint16_t i = e->used; i > end; --i) e->data[i + n - 1] = e->data[i - 1];
    for (uint16_t i = 0; i < n; ++i) e->data[end + i] = record[i];
    actor->last = actor->size;
    actor->size += n;
    actor->ticks += a.ticks;
    e->used += n;
    return 1;
}

int editorBacktrack(Editor *e, unsigned slot, uint32_t ticks)
{
    if (!editorEditable(e, slot)) return 0;
    EditorActor *actor = &e->actors[slot];
    if (ticks > actor->ticks) return 0;
    uint16_t offset = start(e, slot), pos = 0, last = 0;
    uint32_t keep = ticks;
    while (keep)
    {
        CrewAction a;
        uint16_t n = readAction(e->data + offset + pos, actor->size - pos, &a);
        if (!n) return 0;
        if (keep < a.ticks)
        {
            if (a.type != CREW_GO && a.type != CREW_WAIT) return 0;
            a.ticks = (uint16_t)keep;
            put16(e->data + offset + pos + 1, a.ticks);
        }
        keep -= a.ticks;
        last = pos;
        pos += n;
    }
    uint16_t removed = actor->size - pos;
    if (removed)
        for (uint16_t i = offset + actor->size; i < e->used; ++i) e->data[i - removed] = e->data[i];
    e->used -= removed;
    actor->last = last;
    actor->size = pos;
    actor->ticks = ticks;
    return 1;
}

int editorUndo(Editor *e, unsigned slot)
{
    if (!editorEditable(e, slot) || !e->actors[slot].size) return 0;
    EditorActor *actor = &e->actors[slot];
    uint8_t *last = e->data + start(e, slot) + actor->last;
    uint16_t ticks = get16(last + 1);
    if (*last == CREW_GO && ticks > 1)
    {
        put16(last + 1, ticks - 1);
        --actor->ticks;
        return 1;
    }
    return editorBacktrack(e, slot, actor->ticks - ticks);
}

unsigned editorTracks(const Editor *e, CrewTrack *out)
{
    if (!e || !out || !e->building) return 0;
    const BuildingFloor *f = buildingFloor(e->building, 0);
    for (unsigned i = 0; i < e->burglars; ++i)
    {
        const EditorActor *a = &e->actors[i];
        out[i] = (CrewTrack){a->id, f->id, f->startX[i], f->startY[i],
                             a->script ? a->script : e->data + start(e, i), a->size, a->combat};
    }
    return e->burglars;
}

// SRAM v1: version, building:BE32, count; then per actor id:BE16 and
// expanded size:BE16 (FFFF = script) followed by commands. Plain crew records
// except 1ddttttt GO, 01tttttt WAIT (ticks minus one), 00010wpp radio (peer
// slot pp, w = wait). SRAM never stores addresses, starts or partner bytes.
enum { VERSION = 1, HEADER = 6, RADIO = 0x10, WAIT = 0x40, GO = 0x80 };

static uint8_t shortCode(const Editor *e, const CrewAction *a)
{
    if (a->type == CREW_GO && a->ticks <= 32)
    {
        unsigned d = a->target == CREW_LEFT ? 0 : a->target == CREW_RIGHT ? 1 : a->target == CREW_UP ? 2 : 3;
        return (uint8_t)(GO + d * 32 + a->ticks - 1);
    }
    if (a->type == CREW_WAIT && a->ticks <= 64) return (uint8_t)(WAIT + a->ticks - 1);
    if (a->type == CREW_SIGNAL || a->type == CREW_WAIT_SIGNAL)
        return (uint8_t)(RADIO + (a->type == CREW_WAIT_SIGNAL ? 4 : 0) + peer(e, a->target));
    return 0;
}

uint16_t editorPack(const Editor *e, uint8_t *data, uint16_t capacity)
{
    if (capacity > EDITOR_SAVE_BYTES) capacity = EDITOR_SAVE_BYTES;
    if (!e || !e->building || !data || capacity < HEADER) return 0;
    data[0] = VERSION;
    put16(data + 1, (uint16_t)(e->building->id >> 16));
    put16(data + 3, (uint16_t)e->building->id);
    data[5] = e->burglars;
    uint16_t used = HEADER;
    for (unsigned i = 0; i < e->burglars; ++i)
    {
        const EditorActor *actor = &e->actors[i];
        if (capacity - used < 4) return 0;
        put16(data + used, (uint16_t)actor->id);
        put16(data + used + 2, actor->script ? UINT16_MAX : actor->size);
        used += 4;
        if (actor->script) continue;
        const uint8_t *p = e->data + start(e, i);
        for (uint16_t pos = 0; pos < actor->size; )
        {
            CrewAction a;
            uint16_t n = readAction(p + pos, actor->size - pos, &a);
            if (!n || used == capacity) return 0;
            uint8_t code = shortCode(e, &a);
            if (code) data[used++] = code;
            else
            {
                if (capacity - used < n) return 0;
                for (uint16_t j = 0; j < n; ++j) data[used++] = p[pos + j];
            }
            pos += n;
        }
    }
    return used;
}

static uint16_t unpackAction(const Editor *e, const uint8_t *p, uint16_t left, CrewAction *a)
{
    if (!left) return 0;
    uint8_t code = *p;
    if (code >= GO) *a = (CrewAction){CREW_GO, 1 + (code & 31), 1u << ((code >> 5) & 3), 0};
    else if (code >= WAIT) *a = (CrewAction){CREW_WAIT, 1 + (code & 63), 0, 0};
    else if (code >= RADIO && code < RADIO + 8)
    {
        if ((code & 3) >= e->burglars) return 0;
        *a = (CrewAction){code & 4 ? CREW_WAIT_SIGNAL : CREW_SIGNAL,
                          code & 4 ? 1 : CREW_RADIO_TICKS, e->actors[code & 3].id, 0};
    }
    else return readAction(p, left, a);
    return 1;
}

static int unpack(Editor *e, const uint8_t *data, uint16_t size, int commit)
{
    uint8_t scratch[11];
    uint16_t pos = HEADER, used = 0;
    for (unsigned i = 0; i < e->burglars; ++i)
    {
        EditorActor *actor = &e->actors[i];
        if (size - pos < 4 || get16(data + pos) != actor->id) return 0;
        uint16_t bytes = get16(data + pos + 2);
        pos += 4;
        if (actor->script)
        {
            if (bytes != UINT16_MAX) return 0;
            continue;
        }
        if (bytes > EDITOR_BYTES - used) return 0;
        uint16_t last = 0, offset = 0;
        uint32_t ticks = 0;
        while (offset < bytes)
        {
            CrewAction a;
            uint16_t n = unpackAction(e, data + pos, size - pos, &a);
            if (!n || (!commit && !legal(e, i, &a))) return 0;
            uint16_t len = commit ? crewWrite(e->data + used, bytes - offset, a)
                                  : crewWrite(scratch, sizeof scratch, a);
            if (!len || len > bytes - offset) return 0;
            last = offset;
            offset += len;
            used += len;
            ticks += a.ticks;
            pos += n;
        }
        if (commit)
        {
            actor->size = bytes;
            actor->last = last;
            actor->ticks = ticks;
        }
    }
    if (commit) e->used = used;
    return pos == size;
}

int editorUnpack(Editor *e, const uint8_t *data, uint16_t size)
{
    if (!e || !e->building || !data || size < HEADER || size > EDITOR_SAVE_BYTES ||
        data[0] != VERSION || get32(data + 1) != e->building->id || data[5] != e->burglars) return 0;
    // Dry run into one action, then repeat against the same immutable input.
    return unpack(e, data, size, 0) && unpack(e, data, size, 1);
}
