#ifndef CLOU_WALK_H
#define CLOU_WALK_H

#include "campaign.h"

// Start in the room or at the stop returned by a completed chapter.
// Only B in the room opens the checkpoint. B in a taxi cancels the ride.
void walkLondon(Campaign *c, unsigned short here);

#endif
