#ifndef CLOU_MISSION_H
#define CLOU_MISSION_H

#include "campaign.h"
#include "patrols.h"

// Caller-owned, fixed address from preparation through settlement. The editor
// can restart the Job repeatedly without changing this roster or the campaign.
typedef struct Mission
{
    JobPlan plan;
    CrewTrack slots[PATROL_SLOTS];
    MarketPerson people[CREW_BURGLARS];
    MarketCar car;
    CampaignCrew crew;
    uint32_t retained, discarded; // this job only, pounds before selling
    uint16_t seed;
    uint8_t ready;
} Mission;

// Pass sorted, zero-padded people or all zeros for the current MARKET_CREW.
// Use campaignForced(campaign) for Tower/Starford. Returns 1 if ready to call
// playPlan(&m->plan, hz, &job). Cancel by simply dropping the Mission.
int missionPrepare(Mission *m, Campaign *campaign, const CampaignCrew *crew);
// Includes the Downing Street document (present with a value of zero).
int missionHasLoot(const Job *job);
// Call once for either nonzero playPlan result. LONDON_NONE means ending or
// invalid/stale input. Tower returns Southampton (63) for the next forced job.
uint8_t missionFinish(Mission *m, Campaign *campaign, const Job *job, PoliceReport *report);

#endif
