#ifndef CLOU_INFORMATION_H
#define CLOU_INFORMATION_H

#include "campaign.h"

// Browse the current campaign on the caller's ten-row menu panel.
// B from the categories returns without changing the scene or game clock.
void information(const Campaign *c);

// Inspect a stock item without buying. Mary explains tools first; use
// the shop's current selling draw for the tool's displayed value.
void informationShop(uint16_t id, uint32_t draw);

#endif
