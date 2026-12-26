#ifndef CLOU_POLICE_H
#define CLOU_POLICE_H

#include "buildings.h"
#include "crew.h"
#include "game.h"
#include "market.h"

// scenes/evidence.h: other EscapeBits (including alarm sources) are CREW_*.
enum { POLICE_EMERGENCY = CREW_EMERGENCY, POLICE_STANDARD = 128 };
enum { POLICE_INVALID, POLICE_NOT_ESCAPED, POLICE_ESCAPED };
enum { POLICE_WALK, POLICE_WAIT, POLICE_WORK, POLICE_KILL, POLICE_CALL,
       POLICE_PAPER, POLICE_PHOTO, POLICE_TRAILS };
enum { POLICE_CLEAR, POLICE_FLED, POLICE_JAILED };

typedef struct
{
    const Crew *crew; // final snapshot, Matt first; randomBelow/context from CrewJob
    const BuildingDef *building;
    const MarketCar *car;
    const MarketPerson *people[CREW_BURGLARS]; // current stats, same order as crew
    uint32_t startArea; // startsWith area ID for plLivingsPosAtCar
    uint16_t killSeconds[CREW_BURGLARS]; // Search.KillTime, credited on first fight tick
    uint8_t spots[CREW_BURGLARS];      // Search.SpotTouchCount
    int16_t driver; // Ability_Autos (0..255, -1 for no relation)
    uint8_t carId, carAge, buildingStrike, teamMood, jobOffers;
    uint8_t gloves, mask, profidisk, moveResidents;
} PoliceJob;

typedef struct
{
    // Raw components can exceed 255 (especially on spotlight contact).
    uint32_t trail[POLICE_TRAILS];
    uint8_t knownToPolice, status, confessed, panic, known, hours, previous;
} PoliceEvidence;

// At most 27 delays between sheets, six hours per suspect, four per car.
enum { POLICE_CLOCKS = CREW_BURGLARS * (POLICE_TRAILS + 6) - 1 + 4 };
typedef struct { uint8_t minutes, moves[2]; } PoliceClock;

typedef struct
{
    uint32_t seconds, timeLeft; // INT32_MAX if no alarm, 0 if surrounded
    uint32_t headStart;         // metres, 0 if no car sequence
    uint16_t flags, speed, policeSpeed, minutes, traitor;
    uint8_t escape, caught, carFound, carStrike;
    uint8_t pursuit, carHours, protectedCar, effectiveStrike, oldStrike;
    uint8_t timed, clocks;
    PoliceClock clock[POLICE_CLOCKS]; // replay these draws without charging the RNG twice
    PoliceEvidence people[CREW_BURGLARS];
} PoliceReport;

// Pure pre-chase result for a completed replay. Writes the effective escape
// bits (including unfinished tracks away from the car); zero time means caught.
uint32_t policeBuildingTime(const Crew *crew, const BuildingDef *building,
                            uint32_t startArea, uint16_t *flags);

// Returns the plPlayer result (0 invalid input, 1 caught, 2 escaped). Only
// escape 2 runs Fahndung; check caught for final imprisonment and minutes for
// elapsed investigation time. No game state writes. Without randomBelow,
// uses the midpoint of each draw. Caller supplies any manual EMERGENCY flag.
int policeResolve(PoliceReport *report, const PoliceJob *job);
// Tower and Starford story handlers stop before the investigation.
int policeEscape(PoliceReport *report, const PoliceJob *job);
// Only after a successful policeEscape and the originating room's Done.
void policeInvestigate(PoliceReport *report, const PoliceJob *job);

// After atCar + cash on the quiet solo kiosk route, pass replay.actor.ticks
// including the terminal tick. Uses the Phase 2 loadout and SDL random trace.
int policeKiosk(PoliceReport *report, uint16_t ticks);

// First adventure job: driver is the recruited person's object ID. Pass
// Matt's organization percentage in *share; successful escape replaces it
// with his post-learning percentage. minutes excludes the 47-minute scene.
int policeKioskTeam(PoliceReport *report, uint16_t ticks, uint16_t driver, uint8_t *share);

// Validate a staged escape, saving the police draw position on success.
// The opening advances once, from the end of playback through investigation.
int policeKioskCommit(GameState *game, uint32_t rng);
// Reproduce the investigation without changing the gameplay sequence.
int policeKioskResult(PoliceReport *report, const GameState *game, uint8_t *share);

#endif
