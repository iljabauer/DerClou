#ifndef CLOU_OPENING_EVENTS_H
#define CLOU_OPENING_EVENTS_H

#include "campaign.h"

// Once at Victoria immediately after campaignInit, then once per successful
// journey before residentsMenu/residentsShop. The caller records and charges
// only the normal scene it actually leaves. Return the final menu LocationNr,
// or LONDON_NONE for an ending or invalid entry. No call on a menu redraw.
unsigned short openingArrive(Campaign *c, unsigned short location);

// Same dispatcher with an alternate synchronous presentation. Receives VISIT
// before each interrupt and on the monastery cut, SAY, CHOICE, PRESENT and
// DONE (just before the count/time charge). Return a zero-based choice or
// -1 to back up within the current exchange, 0 otherwise. No state edits.
unsigned short openingEvents(Campaign *c, unsigned short location,
                             NarrativeSink show, void *context);

// StdHandle(PLAN), from the room menu. Show a missing building/car notice
// and return 0, or return 1 to enter organization. Neither path charges time.
int openingPlan(const Campaign *c);

#endif
