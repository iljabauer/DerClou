#include "observation_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    // Building number minus 509000, INVESTID lines, TCBUILD.DAT GRate.
    static const uint8_t expected[][3] = {
        {0,9,10}, {1,10,30}, {2,14,100}, {3,9,90}, {4,9,10}, {5,13,20},
        {6,11,70}, {7,15,70}, {8,19,190}, {9,25,160}, {10,20,180},
        {11,20,140}, {12,16,211}, {13,21,200}, {14,12,170}, {15,14,194},
        {16,16,204}, {17,22,220}, {18,18,230}, {101,18,28}, {102,28,76},
        {103,25,85}, {104,28,130}, {105,27,10}, {106,18,180}, {108,20,230}
    };
    unsigned total = 0, duplicates = 0, unmatched = 0;
    for (unsigned i = 0; i < sizeof expected / sizeof *expected; ++i)
    {
        const ObservationSchedule *s = observationSchedule(509000UL + expected[i][0]);
        assert(s && s->events && s->count == expected[i][1] && s->guarding == expected[i][2]);
        for (unsigned j = 0; j < s->count; ++j)
        {
            const ObservationEvent *e = &s->events[j];
            assert(e->text && *e->text && *e->text != ' ' && strlen(e->text) <= 43);
            for (const unsigned char *p = (const unsigned char *)e->text; *p; ++p)
                assert(*p >= 32 && *p <= 129);
            if (j && e->minute == s->events[j-1].minute) ++duplicates;
            if (e->minute >= 1440) ++unmatched;
            ++total;
        }
    }
    assert(total == 457 && duplicates == 13 && unmatched == 8);
    assert(!observationSchedule(509019) && !observationSchedule(509107));
    assert(!observationSchedule(0) && !observationSchedule(509100) && !observationSchedule(UINT32_MAX));

    const ObservationEvent *emma = observationSchedule(509001)->events;
    assert(emma[6].minute == 840 && !strcmp(emma[6].text, "Gesch\177ft wird wieder ge\200ffnet"));
    const ObservationEvent *tower = observationSchedule(509018)->events;
    assert(tower[2].minute == 510 && !strcmp(tower[2].text, "Touristen f\201ttern Raben vor Tower"));
    assert(tower[13].minute == 1410 && tower[14].minute == 160 && tower[15].minute == 160);
    assert(!strcmp(tower[14].text, "Beefeaters verweisen senilen alten Penner"));
    assert(!strcmp(tower[15].text, "vom Gel\177nde"));
    assert(observationSchedule(509101)->events[13].minute == 1440);
    assert(observationSchedule(509102)->events[21].minute == 1470);
    assert(observationSchedule(509108)->events[18].minute == UINT16_MAX);

    assert(!strcmp(observationPatrol, "Eine Patrouille f\177hrt vorbei..."));
    assert(strlen(observationFullDay) == 187 && strstr(observationFullDay, "m\201de"));
    assert(strlen(observationPalace) == 121 && strstr(observationPalace, "W\177chter"));
    puts("Observation: 26 schedules, 457 messages and original guarding rates");
    return 0;
}
