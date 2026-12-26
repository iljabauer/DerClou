// cc -std=c11 -Igenesis/src -Ibuild/genesis/project/inc genesis/src/{police,market,buildings}.c genesis/tests/police.c -o build/genesis/check-police
#include <assert.h>
#include <stdio.h>
#include "police.h"

static void checkTrails(const PoliceEvidence *e, const uint32_t expected[POLICE_TRAILS])
{
    for (int i = 0; i < POLICE_TRAILS; ++i) assert(e->trail[i] == expected[i]);
}

// Headless SDL Phase 2 route, srand(1), continued into tcStartEvidence with
// Present replaced by a trace. Search: 130 walk + 84 work + 1 terminal tick.
static void kiosk(void)
{
    PoliceReport r;
    assert(policeKiosk(&r, 215) == POLICE_ESCAPED);
    assert(r.seconds == 71 && r.flags == 0x80 && r.timeLeft == INT32_MAX);
    assert(r.headStart == 5000 && r.speed == 7 && r.policeSpeed == 77);
    checkTrails(&r.people[0], (uint32_t[]){41, 0, 39, 0, 0, 0, 0});
    assert(r.people[0].knownToPolice == 26 && r.people[0].status == POLICE_CLEAR);
    assert(r.people[0].panic == 64 && r.people[0].known == 240);
    assert(!r.caught && !r.carFound && r.carStrike == 90 && r.minutes == 5);
    assert(policeKiosk(&r, 150) == POLICE_INVALID); // short plan at register
    assert(policeKiosk(&r, 1107) == POLICE_INVALID);
    assert(policeKiosk(&r, 1106) == POLICE_ESCAPED);
    assert(r.people[0].trail[POLICE_WALK] > 41 && r.people[0].trail[POLICE_WORK] < 39);
}

// tests/reference/driver.json: the organized two-person job, including
// Justin's 214-tick WAIT at (64,174), followed by tcStartEvidence.
static void kioskTeam(void)
{
    PoliceReport r;
    MarketContacts contacts;
    marketInitContacts(&contacts);
    assert(marketRecruit(&contacts, 9840, 1));
    marketContact(&contacts, 9840)->flags |= MARKET_CREW;
    uint8_t share = marketMattShare(&contacts);
    assert(share == 53);
    assert(policeKioskTeam(&r, 215, 9840, &share) == POLICE_ESCAPED);
    assert(r.seconds == 71 && r.flags == POLICE_STANDARD && !r.caught);
    assert(r.headStart == 5000 && r.speed == 9 && r.policeSpeed == 71);
    checkTrails(&r.people[0], (uint32_t[]){41, 0, 39, 0, 0, 0, 0});
    checkTrails(&r.people[1], (uint32_t[]){0, 47, 0, 0, 0, 0, 0});
    assert(r.people[0].knownToPolice == 26 && r.people[1].knownToPolice == 15);
    assert(r.people[1].known == 24 && marketPerson(9840)->ability[0] == 110);
    assert(!r.carFound && r.carStrike == 90 && r.minutes == 11);
    assert(share == 62 && marketPayout(190, share) == 117);

    // Other initial drivers in organize.c. Each has a second ability,
    // lookout, that also grows despite waiting for the whole plan.
    share = 10;
    assert(policeKioskTeam(&r, 215, MARKET_MALOYA, &share) == POLICE_ESCAPED);
    assert(!r.caught && share == 10 && r.people[1].trail[POLICE_WAIT] == 9);
    assert(policeKioskTeam(&r, 215, 9851, &share) == POLICE_ESCAPED);
    assert(!r.caught && share == 10 && r.people[1].trail[POLICE_WAIT] == 11);
    share = 53;
    assert(policeKioskTeam(&r, 150, 9840, &share) == POLICE_INVALID);
    assert(policeKioskTeam(&r, 215, MARKET_MATT, &share) == POLICE_INVALID);
    assert(policeKioskTeam(&r, 215, 0, &share) == POLICE_INVALID);
    assert(policeKioskTeam(&r, 215, 9840, NULL) == POLICE_INVALID && share == 53);
}

// Additional SDL fixture: inject Paul O'Conner (9802) into joined_by and Search
// after the kiosk replay. Use midpoint CalcRandomNr in evidence.c/dataappl.c,
// skip presentation/input, run tcCalcEscapeTime, tcCalcCarEscape (twice) and
// tcStartEvidence. Changed building, car and action fields are below.
static void twoActors(void)
{
    CrewTrack tracks[] = {{.id = MARKET_MATT}, {.id = 9802}};
    CrewJob job = {.burglars = 2, .tracks = tracks};
    Crew crew = {.job = &job, .ticks = 215, .calls = 2, .flags = CREW_ALARM, .alarmSecond = 20,
                 .actors = {{.area = 508001, .x = 44, .y = 174, .walkTicks = 130, .workTicks = 84},
                            {.area = 508001, .x = 335, .y = 275, .walkTicks = 30, .waitTicks = 40, .workTicks = 76}}};
    BuildingDef b = {.id = 509000, .carX = 35, .carY = 175, .policeSeconds = 600,
                     .guardRate = 70, .radioGuarding = 40, .escapeRoute = 1, .routeLength = 10};
    MarketCar car = {.speed = 88, .power = 13, .tyres = 90, .motor = 80, .body = 70, .color = 7, .strike = 50};
    MarketPerson matt = {.skill = 100, .stamina = 120, .health = 210, .strength = 200,
                         .panic = 80, .known = 200, .intelligence = 218, .popularity = 50};
    MarketPerson paul = {.skill = 170, .stamina = 130, .health = 210, .strength = 210, .panic = 160,
                         .known = 55, .intelligence = 130, .popularity = 220, .loyalty = 170, .knownToPolice = 10};
    PoliceJob j = {.crew = &crew, .building = &b, .car = &car, .people = {&matt, &paul},
                   .startArea = 508001, .killSeconds = {1}, .spots = {0, 1}, .driver = -1, .carId = 15,
                   .carAge = 13, .buildingStrike = 35, .teamMood = 110, .gloves = 1, .mask = 1};
    PoliceReport r;
    assert(policeResolve(&r, &j) == POLICE_NOT_ESCAPED);
    assert(r.flags == (POLICE_EMERGENCY | CREW_ALARM) && r.timeLeft == 519);
    assert(r.speed == 3 && r.policeSpeed == 85 && r.headStart == 2000);
    assert(r.caught && !r.minutes && r.carStrike == 50);

    car.speed = 210;
    car.power = 180;
    car.tyres = car.motor = 240;
    j.driver = 200;
    j.carAge = 1;
    assert(policeResolve(&r, &j) == POLICE_ESCAPED);
    assert(r.speed == 205 && r.policeSpeed == 85 && r.headStart == 5000);
    checkTrails(&r.people[0], (uint32_t[]){100, 0, 18, 32, 16, 0, 0});
    checkTrails(&r.people[1], (uint32_t[]){255, 4200, 3990, 0, 16, 250, 151});
    assert(r.people[0].knownToPolice == 55 && r.people[1].knownToPolice == 255);
    assert(r.people[0].panic == 67 && r.people[1].panic == 134);
    assert(r.people[0].known == 240 && r.people[1].known == 66);
    assert(r.people[1].status == POLICE_JAILED && r.people[1].confessed && r.caught);
    assert(r.carStrike == 90 && r.minutes == 354);

    // At exactly zero time left even a faster car cannot help.
    crew.flags = CREW_QUIET | CREW_RADIO;
    b.policeSeconds = 81;
    assert(policeResolve(&r, &j) == POLICE_NOT_ESCAPED && !r.timeLeft && !r.headStart);
    ++b.policeSeconds;
    assert(policeResolve(&r, &j) == POLICE_ESCAPED && r.timeLeft == 1 && r.headStart == 2000);
    crew.flags |= CREW_SURROUNDED;
    assert(policeResolve(&r, &j) == POLICE_NOT_ESCAPED && r.caught && !r.timeLeft);

    // Exception buildings skip only the car chase. A suspect can flee, or
    // be jailed without confessing. The car can be seized independently.
    crew.flags = CREW_ALARM;
    b.id = 509019;
    b.routeLength = 0;
    paul.intelligence = 255;
    paul.panic = paul.popularity = 0;
    car.strike = 255;
    assert(policeResolve(&r, &j) == POLICE_ESCAPED && !r.headStart && !r.caught && r.carFound);
    assert(r.people[1].status == POLICE_FLED);
    b.id = 509018;
    j.carId = 10;
    paul.intelligence = 0;
    paul.known = paul.loyalty = 255;
    assert(policeResolve(&r, &j) == POLICE_ESCAPED && !r.caught && !r.carFound);
    assert(r.people[1].status == POLICE_JAILED && !r.people[1].confessed);
}

static void fourActors(void)
{
    CrewTrack tracks[] = {{.id = MARKET_MATT}, {.id = 9802}, {.id = 9803}, {.id = 9857}};
    CrewJob job = {.burglars = 4, .tracks = tracks};
    Crew crew = {.job = &job, .ticks = 300};
    BuildingDef b = {.id = 509000, .routeLength = 10};
    MarketCar car = {0};
    MarketPerson p = {.popularity = 200, .known = 80};
    MarketPerson stranger = {.known = 2};
    PoliceJob j = {.crew = &crew, .building = &b, .car = &car, .people = {&p, &p, &stranger, &p}};
    PoliceReport r;
    crew.actors[3].x = 300;
    crew.actors[3].y = 24; // still on the car band
    assert(policeResolve(&r, &j) == POLICE_ESCAPED && !r.caught && r.flags == POLICE_STANDARD);
    crew.actors[3].area = 1;
    j.profidisk = 1;
    assert(policeResolve(&r, &j) == POLICE_ESCAPED && r.caught && r.traitor == 9857);
    assert(r.flags == POLICE_EMERGENCY && r.people[3].trail[POLICE_WALK] == 100);
    j.profidisk = 0;
    j.jobOffers = 61;
    assert(policeResolve(&r, &j) == POLICE_ESCAPED && r.caught && r.traitor == 9803);
    b.escapeRoute = 4;
    assert(policeResolve(&r, &j) == POLICE_INVALID);
    b.escapeRoute = 0;
    job.burglars = 5;
    assert(policeResolve(&r, &j) == POLICE_INVALID);
}

int main(void)
{
    kiosk();
    kioskTeam();
    twoActors();
    fourActors();
    puts("Police: SDL kiosk and two-person traces, escape and arrest checks passed");
    return 0;
}
