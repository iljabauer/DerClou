#ifndef CLOU_STREETS_H
#define CLOU_STREETS_H

// With display disabled: draw LocationNr on BG_B (40x18), using PAL0/PAL2
// and at most 720 tiles from TILE_USER_INDEX. Some interiors reuse their
// exterior. Returns 1 on success or 0 without touching the
// VDP for an unknown location or a name with no illustration.
int streetDraw(unsigned short location);

// Between dialogue panels, replace the backdrop with a static gfxShow
// picture. Keep the travel panel tiles and music; no arrival effects.
// In travelScene(LONDON_ROOM), use 175 to show the phone and 173 to restore.
void streetIllustration(unsigned short picture);

// Use the original first-floor raster on an interior's entry menu.
void streetInterior(unsigned short location, unsigned short knowledge);

// Queue one work pose over the car (1 repair, 2 paint, 0 clear).
void streetService(unsigned short pose);

// Synchronous presentation only. Duration in desktop 60 Hz ticks; -1 waits
// for a fresh advance. Does not advance the campaign clock or draw RNG.
void streetTimed(unsigned short picture, short ticks);

// tcMattGoesTo redraws the scene without running tcPlaySound.
#if defined(__m68k__) || defined(CUES_TEST)
void streetBackdrop(unsigned short location);
#else
#define streetBackdrop travelScene
#endif

// Keep the exterior animated while INVEST.BK plays; restore its cue on exit.
void streetObserve(int active);

// Optional: call once per frame while the London backdrop is visible.
// Queues only tilemap changes. Safe after a failed streetDraw.
void streetAnimate(void);

// Before another screen takes over the planes or music, stop animation and
// invalidate the backdrop so even a return to the same location reloads it.
void streetStop(void);

#endif
