#ifndef CLOU_INFORMATION_H
#define CLOU_INFORMATION_H

#include "campaign.h"

// Browse the current campaign on the caller's ten-row menu panel.
// B from the categories returns without changing the scene or game clock.
void information(const Campaign *c);
void informationPerson(const Campaign *c, uint16_t person);
// tcGetBuildValues for a Profi building and one draw in [0,254].
uint32_t informationEstimate(int32_t base, uint8_t knowledge, uint8_t draw);

// Inspect a stock item without buying. Mary explains tools first; show
// the shop's next offer without consuming its draws.
void informationShop(uint16_t id, uint32_t rng);
void informationPreviewFor(const Campaign *c, uint16_t id);

// Scripted Present: show one car or building, even before transfer.
void informationPresent(const Campaign *c, uint32_t id);

#endif
