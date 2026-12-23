#ifndef CLOU_OPENING_H
#define CLOU_OPENING_H

#include "london.h"

// Optional history for the handoff to London. Replies are 1-based, 0 if unseen.
typedef struct
{
    unsigned short visits[LONDON_COUNT]; // Completed normal scenes only.
    unsigned short receptions;
    unsigned char hotel, name, gludo, danner;
    unsigned long balance, stockTools, stockCars; // At organization.
    unsigned short hired[3]; // All accepted offers, including replaced drivers.
    unsigned char dealer, rate; // Cash sale: location and rate out of 255.
    unsigned char sailor;
    unsigned long rng; // Gameplay state until London takes over.
    const struct Campaign *live; // London remains in RAM while the kiosk runs.
} Opening;

static inline void openingVisit(Opening *o, unsigned location)
{
    if (location < LONDON_COUNT && o->visits[location] < 65535) ++o->visits[location];
}

#endif
