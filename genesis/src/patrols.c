#include "patrols.h"
#include "patrols_data.h"

#define PATROL_BYTES (sizeof patrolData + sizeof patrolTracks + sizeof patrolJobs)
_Static_assert(PATROL_BYTES <= 34UL * 1024, "patrol ROM budget exceeded");

uint32_t patrolRomBytes(void) { return PATROL_BYTES; }

const PatrolDef *patrolFind(uint32_t building)
{
    for (unsigned i = 0; i < sizeof patrolJobs / sizeof *patrolJobs; ++i)
        if (patrolJobs[i].building == building) return &patrolJobs[i];
    return 0;
}

int patrolPlan(JobPlan *plan, uint32_t building, CrewTrack *slots, unsigned capacity, int scripted)
{
    const PatrolDef *p = patrolFind(building);
    if (!p || !plan || !slots) return 0;
    unsigned count = plan->burglars ? plan->burglars : 1;
    unsigned extra = scripted ? p->scriptCount : 0;
    if ((extra && count != 1) || count + extra > CREW_BURGLARS || p->guardCount > CREW_GUARDS ||
        count + extra + p->guardCount > capacity || (!plan->tracks && count != 1)) return 0;
    if (plan->tracks)
    {
        if (plan->tracks[0].id != MARKET_MATT) return 0;
        for (unsigned i = 0; i < count; ++i)
        {
            const CrewTrack *t = &plan->tracks[i];
            if (t->id - MARKET_MATT >= MARKET_PEOPLE || (t->size && !t->data)) return 0;
            for (unsigned k = 0; k < i; ++k)
                if (plan->tracks[k].id == t->id) return 0;
        }
        for (unsigned i = 0; i < count; ++i) slots[i] = plan->tracks[i];
    }
    else slots[0] = (CrewTrack){.id = MARKET_MATT};
    for (unsigned i = 0; i < extra; ++i) slots[count++] = p->script[i];
    for (unsigned i = 0; i < p->guardCount; ++i) slots[count + i] = p->guards[i];
    plan->tracks = slots;
    plan->burglars = (uint8_t)count;
    plan->guards = p->guardCount;
    plan->building = building;
    return 1;
}
