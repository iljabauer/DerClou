#ifndef CLOU_INFORMATION_H
#define CLOU_INFORMATION_H

#include "campaign.h"

// Browse the current campaign on the caller's ten-row menu panel.
// B from the categories returns without changing the scene or game clock.
void information(const Campaign *c);
void informationPerson(const Campaign *c, uint16_t person);

// Inspect a stock item without buying. Mary explains tools first; show
// the shop's next offer without consuming its draws.
void informationShop(uint16_t id, uint32_t rng);
void informationPreviewFor(const Campaign *c, uint16_t id);

#endif
