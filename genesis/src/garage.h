#ifndef CLOU_GARAGE_H
#define CLOU_GARAGE_H

#include "campaign.h"

// GARAGE menu order. DoneGarage adds nine minutes once on leaving a
// selected car's menu, even if no work was done. The caller handles this.
enum { GARAGE_OVERHAUL, GARAGE_BODY, GARAGE_TYRES, GARAGE_ENGINE, GARAGE_PAINT };
enum { GARAGE_COLORS = 10, GARAGE_EXIT_MINUTES = 9 };
enum { GARAGE_RETRY = 0, GARAGE_TIMEOUT = 1, GARAGE_STOP = 2 }; // timeout and stop may coincide
enum {
    GARAGE_INVALID = 0, GARAGE_RUNNING = 1, GARAGE_READY = 2, GARAGE_NO_MONEY = 4,
    GARAGE_STOPPED = 8, GARAGE_REFUSED = 16, GARAGE_DECLINED = 32, GARAGE_PAINTED = 64
};

// Per installment or paint job. Quote gives the advertised hourly price
// for overhaul and the rate otherwise. Zero for invalid IDs or Jaguar paint.
uint16_t garageRate(uint16_t id, unsigned service);
uint16_t garageQuote(uint16_t id, unsigned service);

// Start only after accepting an overhaul. RUNNING means draw the sheet
// now: three minutes have passed, but this interval's work is unpaid.
// spent omits the initial installment, as in tcRepairCar. Pass the same
// campaign and unmodified repair to Step. READY can coincide with NO_MONEY.
typedef struct { uint16_t rate, spent; uint8_t id, service, status; } GarageRepair;
int garageStart(Campaign *c, GarageRepair *r, uint16_t id, unsigned service);
int garageStep(Campaign *c, GarageRepair *r, unsigned action);

// Convenience loop. wait returns GARAGE_TIMEOUT after 500 ms, GARAGE_STOP
// on interruption, or both to finish this increment before stopping.
// GARAGE_RETRY models a different SDL event waking the wait: redraw
// after another three minutes, without work. NULL wait runs unattended.
int garageRepair(Campaign *c, uint16_t id, unsigned service,
                 unsigned (*wait)(void *, const GarageRepair *), void *context);

// Call even for a declined quote. choose runs only AFTER successful
// payment: return 0..9 or -1 to cancel without refund (NULL also cancels).
// Every valid non-Jaguar paint prompt costs 137 minutes on return.
int garagePaint(Campaign *c, uint16_t id, int accept,
                int (*choose)(void *, uint8_t current), void *context);

#endif
