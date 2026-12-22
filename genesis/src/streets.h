#ifndef CLOU_STREETS_H
#define CLOU_STREETS_H

// With display disabled: draw LocationNr on BG_B (40x18), using PAL0/PAL2
// and at most 720 tiles from TILE_USER_INDEX. Returns 0 without touching
// the VDP if the caller needs to supply a fallback, 1 on success.
int streetDraw(unsigned short location);

// Optional: call once per frame while the London backdrop is visible.
// Queues only tilemap changes. Safe after a failed streetDraw.
void streetAnimate(void);
void streetStop(void);

#endif
