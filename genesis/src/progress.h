#ifndef CLOU_PROGRESS_H
#define CLOU_PROGRESS_H

#include "campaign.h"

// Slots 0..2, STORAGE_GAME only. A successful save replaces any kiosk game
// in that slot. No plan, UI location or in-flight simulation is stored here.
// Return 1 on success. Present validates the whole record; a failed load
// leaves the destination unchanged. Shared staging, not reentrant.
int progressPresent(unsigned short slot);
// Read-only view of the validated staging buffer, or NULL. Valid until the
// next progress call; never points to the live campaign.
const Campaign *progressPreview(unsigned short slot);
int progressLoad(unsigned short slot, Campaign *campaign);
int progressSave(unsigned short slot, const Campaign *campaign);

#endif
