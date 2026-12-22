#ifndef CLOU_WALK_H
#define CLOU_WALK_H

#include "campaign.h"

// From the campaign hotel. B returns to the caller; completed moves, waits,
// trades and surveys remain committed. Restore the hotel panel on return.
void walkLondon(Campaign *c);

#endif
