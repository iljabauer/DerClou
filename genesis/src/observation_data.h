#ifndef CLOU_OBSERVATION_DATA_H
#define CLOU_OBSERVATION_DATA_H

#include <stdint.h>

// Original INVESTID order, including duplicate times. Compare minute directly
// with the clock: 24:xx (1440+xx) and the malformed time (UINT16_MAX) never
// match, but still contribute to count. Text omits the HH:MM and padding.
typedef struct {
    uint16_t minute;
    const char *text;
} ObservationEvent;

typedef struct {
    const ObservationEvent *events;
    uint8_t count, guarding; // Building.GRate
} ObservationSchedule;

// Null for Buckingham Palace (use observationPalace), Starford and unknown IDs.
const ObservationSchedule *observationSchedule(uint32_t building);

// All messages use label() encoding. Matt's thoughts wrap at 38 columns.
extern const char observationPatrol[], observationFullDay[], observationPalace[];

#endif
