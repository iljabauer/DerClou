#include "observation_data.h"
#include "observation_tables.h"

const ObservationSchedule *observationSchedule(uint32_t building)
{
    for (unsigned i = 0; i < sizeof schedules / sizeof *schedules; ++i)
        if (schedules[i].building == building) return &schedules[i].schedule;
    return 0;
}
