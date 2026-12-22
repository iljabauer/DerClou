#ifndef CLOU_AGENCY_H
#define CLOU_AGENCY_H

#include "campaign.h"

// London business menus. Transactions, acquaintances and visit time apply
// immediately. Both menus use travelScene; restore the caller's scene on exit.
void agencyTrade(Campaign *c);

// BUSINESS_TALK at an entered shop. The caller handles GO and scene time.
int agencyCanVisit(unsigned short location);
void agencyVisit(Campaign *c, unsigned short location);

// Normal jobs only. On 1, crew and MARKET_CREW are in matching ID order,
// unused slots are zero, and recruitment is committed. On 0 both arguments
// are unchanged. campaignFinish, not this preview, sets the loot percentage.
int agencyCrew(Campaign *c, uint32_t building, CampaignCrew *crew);

#endif
