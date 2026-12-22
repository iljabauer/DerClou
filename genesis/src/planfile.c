#include "planfile.h"
#include "storage.h"

// PL 1: tool mask, building (both BE32), ordered burglar/guard roster,
// editorPack payload. Only storage.c supplies CRC and accesses the mapper.
enum { VERSION = 1, TOOLS = 3, BUILDING = 7, ROSTER = 11,
       PREFIX = ROSTER + CREW_BURGLARS + CREW_GUARDS };
static uint8_t bytes[STORAGE_PLAN_CAPACITY];
_Static_assert(sizeof bytes <= 4096, "plan file staging budget");

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (24 - 8 * i));
}

// Zero pads unused slots. Include the fixed/live distinction even for a
// scripted lead, which the planner handles outside the editor's ROM slots.
static uint8_t member(const Editor *e, const JobPlan *plan, unsigned i)
{
    if (i < CREW_BURGLARS)
    {
        if (i >= e->burglars) return 0;
        unsigned fixed = plan->tracks && plan->tracks[i].size ? 128 : 0;
        return (uint8_t)(fixed + 1 + e->actors[i].id - MARKET_MATT);
    }
    i -= CREW_BURGLARS;
    return i < plan->guards ? (uint8_t)(1 + plan->tracks[e->burglars + i].id - 508500UL) : 0;
}

int planFilePresent(unsigned short slot)
{
    uint16_t n = storageRead(slot, STORAGE_PLAN, bytes, sizeof bytes);
    return n > PREFIX && bytes[0] == 'P' && bytes[1] == 'L' && bytes[2] == VERSION;
}

int planFile(Editor *e, const JobPlan *plan, unsigned short slot, int save, int overwrite)
{
    if (slot >= STORAGE_SLOTS || !e || !e->building || !plan || plan->building != e->building->id ||
        (plan->burglars ? plan->burglars : 1) != e->burglars || plan->guards > CREW_GUARDS ||
        (plan->guards && !plan->tracks)) return PLANFILE_ERROR;

    // Test both halves on every attempt, including confirmation. Even an
    // unreadable plan must not make a paired kiosk save look like a free slot.
    // Campaign records start with 'CA' and own only the GAME half.
    uint16_t n = storageRead(slot, STORAGE_GAME, bytes, sizeof bytes);
    if (n && (bytes[0] == 1 || bytes[0] == 2)) return PLANFILE_PROTECTED;
    int campaign = n >= 3 && bytes[0] == 'C' && bytes[1] == 'A' && bytes[2] == 1;
    n = storageRead(slot, STORAGE_PLAN, bytes, sizeof bytes);
    // Saving a campaign over a kiosk save leaves the kiosk half of that pair
    // orphaned. Reuse it only after confirming the replacement.
    if (campaign && n >= 6 && (bytes[0] == 1 || bytes[0] == 2))
    {
        if (!save) return PLANFILE_EMPTY;
        if (!overwrite) return PLANFILE_CONFIRM;
        n = 0;
    }
    if (n && (n <= PREFIX || bytes[0] != 'P' || bytes[1] != 'L' || bytes[2] != VERSION))
        return PLANFILE_PROTECTED;

    if (!save)
    {
        if (!n) return PLANFILE_EMPTY;
        if (get32(bytes + BUILDING) != plan->building) return PLANFILE_MISMATCH;
        for (unsigned i = 0; i < PREFIX - ROSTER; ++i)
            if (bytes[ROSTER + i] != member(e, plan, i)) return PLANFILE_MISMATCH;
        // plSaveTools/plLoadTools require the full saved kit; extras are fine.
        if (get32(bytes + TOOLS) & ~plan->tools) return PLANFILE_TOOLS;
        return editorUnpack(e, bytes + PREFIX, n - PREFIX) ? PLANFILE_OK : PLANFILE_ERROR;
    }

    if (n && !overwrite) return PLANFILE_CONFIRM;
    n = editorPack(e, bytes + PREFIX, sizeof bytes - PREFIX);
    if (!n) return PLANFILE_FULL;
    bytes[0] = 'P';
    bytes[1] = 'L';
    bytes[2] = VERSION;
    put32(bytes + TOOLS, plan->tools);
    put32(bytes + BUILDING, plan->building);
    for (unsigned i = 0; i < PREFIX - ROSTER; ++i) bytes[ROSTER + i] = member(e, plan, i);
    return storageWrite(slot, STORAGE_PLAN, bytes, PREFIX + n) ? PLANFILE_OK : PLANFILE_ERROR;
}
