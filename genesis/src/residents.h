#ifndef CLOU_RESIDENTS_H
#define CLOU_RESIDENTS_H

#include "campaign.h"

// TCMAIN.REL: livesIn controls roaming. A person's current has relation
// is independent: Jim Danner, for example, starts at 19 outside livesIn.
enum { RESIDENT_NIRVANA = 57, RESIDENT_HOURS = 16 };
void residentsInit(Campaign *c);
int residentsValid(const Campaign *c); // check placement tokens after decoding
uint8_t residentsLocation(const Campaign *c, uint16_t person); // LONDON_NONE if unplaced
uint8_t residentsPreference(uint16_t person, unsigned index); // LONDON_NONE at end
// Return the total, writing at most capacity IDs to out, newest relation first.
unsigned residentsHere(const Campaign *c, unsigned location, uint16_t *out, unsigned capacity);
// tcMoveAPerson, including a move to the same location (reorders Talk).
// Returns 0 and changes nothing for an unsupported person/location pair.
int residentsPlace(Campaign *c, uint16_t person, unsigned location);
void residentsAdvance(Campaign *c); // once after campaignAdvance updates the clock
void residentsMove(Campaign *c, const uint8_t offsets[2]); // pre-drawn offsets from Matt

// tcPersonIsHere before each standard action menu, including after stopping
// a wait. Returns the current count. Do not call between consecutive hours.
unsigned residentsMenu(Campaign *c, unsigned location);
// DoneTools/DoneDealer: enter once after interrupts; leave before charging
// the scene's duration. No saving inside these scenes.
void residentsShop(Campaign *c, unsigned location, int enter);

// Caller checks WAIT availability. Start each wait with {0}, take one hour
// per call and discard on interruption. Both notices can apply at hour 16.
typedef struct { uint8_t hours, previous; } ResidentWait;
enum { RESIDENT_ARRIVAL = 1, RESIDENT_LIMIT = 2 };
unsigned residentsWait(Campaign *c, unsigned location, ResidentWait *wait);

#endif
