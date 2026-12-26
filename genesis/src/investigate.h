#ifndef CLOU_INVESTIGATE_H
#define CLOU_INVESTIGATE_H

#include "job.h"

// Original building number, or zero to browse the full catalogue. The caller
// restores its own scene and music after B; invalid IDs leave it untouched.
// X cycles known networks/off, Y toggles this floor's patrols, C changes
// floor. Z opens contents, Left/Right turn pages and B returns to the map.
void investigate(unsigned long buildingId);

// Interior LOOK: reveal the known fraction of each floor (0..255).
// Requires a building ID. The caller handles time and restores the scene.
void investigateInterior(unsigned long buildingId, unsigned char knowledge);

// Nonblocking plan view. Begin stops street animation and initializes the
// 40x8 panel; the caller owns its contents, music, input and frame pacing.
// Queue at most one draw and one panelShow() per nextFrame(). End after
// flushing the last frame. Begin/draw return zero for invalid arguments.
enum { FLOOR_ACTORS = 8, FLOOR_PANEL_ROWS = 8 };
int floorBegin(unsigned long buildingId);

// Supply job->bags (JOB_BAGS slots) until the next floorDraw only. Omit
// this call or pass NULL for a draw without dropped loot.
void floorBags(const JobBag *bags);

// Use the simulation's displayed points for the next floorDraw only.
// The atlas and partial-knowledge surveys never receive a live job.
void floorSpots(const Job *job);

// Parallel arrays of absolute sprite top-left positions; burglars first,
// guards last. Use 0xffff for actors on another floor. The selected slot
// must be on this floor. states is NULL (original layout) or objectCount
// raw BUILDING_* bytes in local floor order. No input pointers are retained.
int floorDraw(unsigned long area, const unsigned short *x, const unsigned short *y,
              unsigned short count, unsigned short selected, unsigned short burglars,
              const unsigned char *states);
// Terminal Seniorenheim view. Flushes the maps, returns held buttons and
// queues picture 217 for the same VBlank as the flight panel.
unsigned short floorKarateOpa(void);
// Terminal campaign sequence, after any flight acknowledgement and before
// settlement. Only a same-floor result redraw or floorEnd may follow.
void floorEscape(unsigned long area, const unsigned char *states, int emergency, int escaped, unsigned hz);
void floorEnd(void);

#endif
