#ifndef CLOU_AGENCY_H
#define CLOU_AGENCY_H

#include "campaign.h"

// BUSINESS_TALK at an entered shop. The caller handles GO and scene time.
int agencyCanVisit(unsigned short location);
void agencyVisit(Campaign *c, unsigned short location);

// On 1, crew is in ID order with zero padding. Only the opening checkpoint
// writes MARKET_CREW here; missionFinish assigns later jobs at settlement.
// On 0 both arguments are unchanged.
int agencyCrew(Campaign *c, uint32_t building, CampaignCrew *crew);
// Restore still-eligible selections from a session draft for this building.
int agencyCrewFrom(Campaign *c, uint32_t building, CampaignCrew *crew, const CampaignCrew *saved);

#endif
