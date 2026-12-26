#ifndef CLOU_STARFORD_RUN_H
#define CLOU_STARFORD_RUN_H

#include "mission.h"

// Extras only. Reuses all three scratch objects; the caller restores the title.
void starfordRun(Campaign *c, Mission *m, Job *job);

// Shared by the cartridge and the headless world test. Supply the empty 9801
// ACLI of KASEETA1.PLN directly in crew.h's big-endian stream format. All
// other streams come from missionPrepare -> patrolPlan.
static inline int starfordReference(Campaign *c, Mission *m, Job *job)
{
#define SF16(n) (((n) >> 8) & 255), ((n) & 255)
#define SF32(n) SF16((n) >> 16), SF16(n)
#define GO(dir,n) CREW_GO, SF16(n), CREW_##dir
#define WAIT(n) CREW_WAIT, SF16(n)
#define CALL(id) CREW_SIGNAL, SF16(CREW_RADIO_TICKS), SF32(id)
#define OPEN(id,n) CREW_OPEN, SF16(n), SF32(id)
#define USE(id,tool,n) CREW_USE, SF16(n), SF32(id), SF32(tool)
    static const uint8_t matt[] = {
        // Follow Briggs through his window, reverse both power panels and
        // disable the alarm on the exit doors.
        WAIT(775), GO(DOWN,1), GO(RIGHT,1), GO(DOWN,13), GO(RIGHT,2), GO(DOWN,83),
        GO(RIGHT,177), GO(UP,1), GO(RIGHT,9), USE(440170,0,18),
        GO(RIGHT,36), GO(UP,9), GO(RIGHT,1), GO(DOWN,3), GO(RIGHT,1), GO(UP,6),
        GO(RIGHT,9), GO(UP,28), OPEN(440228,24), USE(440228,9520,78),
        GO(DOWN,31), GO(LEFT,46), GO(UP,21), GO(LEFT,23), GO(UP,15), GO(LEFT,58),
        GO(UP,14), GO(LEFT,24), GO(UP,1), GO(DOWN,1), OPEN(440221,24), USE(440221,9520,78),
        GO(RIGHT,10), GO(UP,1), GO(DOWN,1), OPEN(440220,15), USE(440220,9520,150),
        // Calls begin at 2054, 2699 and 5790.
        WAIT(265), CALL(9803), WAIT(630), CALL(9805), WAIT(3076), CALL(9805)
    };
#undef USE
#undef OPEN
#undef CALL
#undef WAIT
#undef GO
#undef SF32
#undef SF16

    campaignInit(c);
    c->phase = CAMPAIGN_SOUTH;
    campaignEnterSouth(c, 0, 0);
    for (unsigned i = 0; i < 11; ++i) campaignSouth(c, 210);
    if (!campaignFinal(c, CAMPAIGN_TOWER, POLICE_ESCAPED, 0)) return 0;
    // Extras is a fixed demonstration. Start its live draw stream here,
    // independently of the synthetic London history used to set it up.
    c->rng = 1;
    if (!missionPrepare(m, c, campaignForced(c)) || m->slots[0].size) return 0;
    m->slots[0].data = matt;
    m->slots[0].size = sizeof matt;
    return jobInit(job, &m->plan);
}

#endif
