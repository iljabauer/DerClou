// Replay one German Profi job + two actors + ordered draws from d7.c.
#include <assert.h>
#include <stdio.h>
#include "police.h"

static int get(void)
{
    int value;
    int read = scanf("%d", &value);
    assert(read == 1);
    return value;
}

static uint16_t draw(void *context, uint16_t bound)
{
    (void)context;
    int lo = get(), hi = get(), value = get();
    if (hi - lo != bound)
        fprintf(stderr, "SDL draw [%d,%d), cartridge requested bound %u\n", lo, hi, bound);
    assert(hi - lo == bound && lo <= value && value < hi);
    return value - lo;
}

int main(void)
{
    unsigned b = get(), id = get();
    assert(buildingFind(b) && marketCar(id));
    BuildingDef building = *buildingFind(b);
    const BuildingFloor *floor = buildingFloor(&building, 0);
    assert(floor);
    MarketCar car = *marketCar(id);
    CrewTrack tracks[2] = {0};
    MarketPerson people[2];
    CrewJob scheduler = {.tracks = tracks, .burglars = 2, .randomBelow = draw};
    Crew crew = {.job = &scheduler};
    PoliceJob job = {.crew = &crew, .building = &building, .car = &car, .carId = id,
                     .startArea = floor->id, .profidisk = 1, .moveResidents = 1};
    car.strike = get();
    job.carAge = get();
    job.buildingStrike = get();
    job.teamMood = get();
    job.jobOffers = get();
    job.mask = get();
    building.radioGuarding = get();
    crew.ticks = get();
    crew.flags = get();
    crew.alarmSecond = get();
    crew.calls = get();
    for (unsigned i = 0; i < 2; ++i)
    {
        tracks[i].id = get();
        MarketPerson *p = &people[i];
        assert(marketPerson(tracks[i].id));
        *p = *marketPerson(tracks[i].id);
        job.people[i] = p;
        p->knownToPolice = get();
        p->known = get();
        p->panic = get();
        p->health = get();
        p->popularity = get();
        p->loyalty = get();
        int autos = get();
        if (i) job.driver = autos;
        CrewActor *a = &crew.actors[i];
        a->area = floor->id;
        a->x = get();
        a->y = get();
        a->walkTicks = get();
        a->waitTicks = get();
        a->workTicks = get();
        job.killSeconds[i] = get(); // feed the exact SDL KillTime counter
        job.spots[i] = get();
    }
    PoliceReport report;
    int result = policeResolve(&report, &job);
    int extra;
    assert(result != POLICE_INVALID && result == report.escape);
    assert(scanf("%d", &extra) == EOF); // no unused draws
    printf("escape %u %u %u\n", report.seconds, report.flags, report.timeLeft);
    if (report.timeLeft)
        printf("chase %u %u %u %u\n", report.speed, report.policeSpeed, report.pursuit,
               report.pursuit ? report.headStart : 0);
    else
        assert(!report.pursuit && !report.speed && !report.policeSpeed && !report.headStart);
    if (result == POLICE_ESCAPED)
    {
        for (unsigned i = 0; i < 2; ++i)
        {
            printf("trail %u", tracks[i].id);
            for (unsigned k = 0; k < POLICE_TRAILS; ++k) printf(" %u", report.people[i].trail[k]);
            puts("");
        }
        for (unsigned i = 0; i < report.clocks; ++i)
        {
            const PoliceClock *t = &report.clock[i];
            printf("clock %u %u %u\n", t->minutes, MARKET_MATT + t->moves[0], MARKET_MATT + t->moves[1]);
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            const PoliceEvidence *e = &report.people[i];
            printf("person %u %u %u %u %u %u %u %u\n", tracks[i].id, e->previous,
                   e->knownToPolice, e->known, e->panic, e->status, e->confessed, e->hours);
        }
    }
    else assert(!report.clocks);
    printf("car %u %u %u %u %u %u\n", report.oldStrike, report.carStrike, report.carFound,
           report.protectedCar, report.protectedCar ? 0 : report.effectiveStrike, report.carHours);
    printf("result %d %u %u %u\n", result, report.caught, report.traitor, report.minutes);
}
