#ifndef CLOU_JOB_H
#define CLOU_JOB_H

#include "buildings.h"
#include "crew.h"
#include "lookout.h"
#include "market.h"

// Positions come from the building, not the tracks. Matt first, followed by
// other burglars and optional .GUA tracks (508500..508503). A null tracks
// pointer selects a single live Matt with no guards. Tools = MarketInventory.tools.
typedef struct JobPlan
{
    uint32_t building, tools;
    const CrewTrack *tracks;
    uint8_t burglars, guards, uncertainty; // 255 - building Exactlyness
    uint8_t preview; // Editor may seek past a scripted interruption.
    const MarketPerson *people[CREW_BURGLARS]; // optional current stats instead of ROM
    void *context;
    uint16_t (*randomBelow)(void *context, uint16_t exclusive); // optional controlled draws
    // Nonzero: jobInit binds the callback to its own copy of this sequence
    // until settlement. Zero with no callback: no random checks.
    uint32_t rng;
} JobPlan;

enum { JOB_OBJECTS = 768, JOB_LINKS = 144, JOB_ROOMS = 16, JOB_CLOCKS = 2,
       JOB_FIRST_BAG = 9701, JOB_BAGS = 8, JOB_SPOTS = 16 };

typedef struct
{
    uint32_t area;
    uint16_t x, y, loot;
    uint8_t busy;
} JobBag;

// Caller-owned, fixed address (internal pointers). Prefer static allocation.
// State bytes and loot ownership span all floors; no scenery or masks copied.
typedef struct
{
    Crew crew;
    CrewJob scheduler;
    CrewTrack tracks[CREW_BURGLARS + CREW_GUARDS];
    CrewRoom rooms[JOB_ROOMS];
    CrewClock clocks[JOB_CLOCKS];
    JobPlan plan;
    const BuildingDef *building;
    const BuildingFloor *start;
    JobBag bags[JOB_BAGS];
    uint16_t killSeconds[CREW_BURGLARS], skipped;
    uint8_t states[JOB_OBJECTS], owner[JOB_LINKS];
    uint8_t selected; // SDL CurrentPerson. jobInit selects Matt; set to the viewed slot before ticking.
    Lookout lookout;
    uint8_t warnings; // bit per burglar on the most recent tick
    CrewFatigue fatigue;
    uint8_t health[CREW_BURGLARS], injuries; // warning mask 29 ticks after damage
    MarketPractice practice[CREW_BURGLARS];
    uint8_t motion; // last tick's walking actors; retained for emergency flight
    uint8_t spotTouches[CREW_BURGLARS]; // Search.SpotTouchCount wraps at 256
    uint8_t spotPhase[JOB_SPOTS], spotFloor;
    uint8_t openedWC; // completed OPEN actions this tick; includes patrols
} Job;

// Copies descriptors; keep streams, current stats and RNG context alive.
int jobInit(Job *job, const JobPlan *plan);
int jobTick(Job *job); // crewTick codes. Blocked movement/waiting can stall indefinitely.
int jobKarateOpa(const Job *job); // tcBurglary's scripted interruption on this tick
void jobFlee(Job *job); // stop burglar handlers; still run one final tick
int jobAtCar(const Job *job); // position check, independent of finish/police result
uint32_t jobLoot(const Job *job, uint16_t loot); // combined carried value, 0 selects all IDs

// Renderer/planner queries use the object's/actor's own floor, even off-screen.
// jobState includes CREW_WIRED/PANEL/MISSING.
const uint8_t *jobFloorStates(const Job *job, const BuildingFloor *floor);
uint16_t jobState(const Job *job, uint32_t target);
// Current upper-left pixel, or null if unlit, absent or not yet displayed.
// Match BuildingSpot.floor to the viewed floor. Only contact-enabled paths
// are dangerous, at offsets 3..size-7 inclusive along both axes.
const BuildingPoint *jobSpot(const Job *job, unsigned index);
int jobCanMove(const Job *job, unsigned slot, unsigned direction);
int jobInReach(const Job *job, unsigned slot, uint32_t target);
// Duration for eligible work at the current position; zero if unavailable.
// USE param: tool ID, source area for stairs, 0 to climb an open window.
uint16_t jobWorkTicks(const Job *job, unsigned slot, uint8_t type, uint32_t target, uint32_t param);
// Prefer bags, guards, loose loot, opening/use, then closing. Cycling wraps
// over distinct actionable targets (step -1/+1) and updates the suggestion.
int jobSuggest(const Job *job, unsigned slot, CrewAction *action);
int jobCycleTarget(const Job *job, unsigned slot, CrewAction *action, int step);
// Zero-based legal actions on one target; index 0 is its suggestion. A tool
// or loot type is one entry. Optional noise receives the tool's actor noise.
int jobActionAt(const Job *job, unsigned slot, uint32_t target, unsigned index,
                CrewAction *action, uint8_t *noise);
// Start an action on an idle, empty burglar track. Tick for its duration,
// then supply the next action before the terminal tick. No time passes here.
int jobStart(Job *job, unsigned slot, CrewAction action);

#endif
