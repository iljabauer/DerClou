#ifndef CLOU_POLICE_UI_H
#define CLOU_POLICE_UI_H
#include "police.h"

// Show a frozen resolution. The caller owns story choices and transitions.
void policePanel(const PoliceReport *r, const uint16_t *ids, unsigned count,
                 unsigned car, uint32_t haul, unsigned share, int deadlock);
#endif
