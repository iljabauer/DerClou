#ifndef CLOU_MISSION_H
#define CLOU_MISSION_H

#include "campaign.h"
#include "patrols.h"

enum { MISSION_READY = 1, MISSION_LIVE };

// Caller-owned, fixed address from preparation through settlement.
typedef struct Mission
{
    JobPlan plan;
    CrewTrack slots[PATROL_SLOTS];
    MarketPerson people[CREW_BURGLARS];
    MarketCar car;
    CampaignCrew crew;
    uint32_t retained, discarded; // this job only, pounds before selling
    uint8_t ready;
} Mission;

// Pass sorted, zero-padded people or all zeros for the current MARKET_CREW.
// Use campaignForced(campaign) for Tower/Starford. Returns 1 if ready to call
// playDraft(m, campaign, hz, &job). Cancel by dropping the Mission.
int missionPrepare(Mission *m, Campaign *campaign, const CampaignCrew *crew);
// Called by the planner on confirmation, once the live streams have passed
// jobInit but before the first tick. Updates both copies of the gameplay RNG.
int missionCommit(Mission *m, Campaign *campaign, Job *job);
// Once per exit from a London organization session without committing.
void missionLeave(Campaign *campaign);
// Includes the Downing Street document (present with a value of zero).
int missionHasLoot(const Job *job);
// Call once for either nonzero playDraft result. LONDON_NONE means ending or
// invalid/stale input. Tower returns Southampton (63) for the next forced job.
uint8_t missionFinish(Mission *m, Campaign *campaign, const Job *job, PoliceReport *report);

#endif
