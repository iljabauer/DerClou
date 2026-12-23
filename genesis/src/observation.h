#ifndef CLOU_OBSERVATION_H
#define CLOU_OBSERVATION_H

#include "campaign.h"

// 0 unavailable (unchanged), 1 stopped, 2 observed a full day after the search.
// show receives the displayed minute and one patrol or message, before its
// knowledge gain. Nonzero requests a stop. During the initial search SDL checks
// only the last patrol's answer on reaching the first scheduled message.
// NULL show runs unattended. draw overrides the campaign sequence for
// controlled strike rolls in [0,6); NULL advances the live campaign.
int observeBuilding(Campaign *c, uint32_t building,
                    int (*show)(void *context, uint16_t minute, const char *text),
                    uint16_t (*draw)(void *context, uint16_t exclusive), void *context);

#endif
