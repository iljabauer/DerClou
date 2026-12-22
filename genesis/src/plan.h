#ifndef KIOSK_PLAN_H
#define KIOSK_PLAN_H

#include "kiosk_data.h"

enum { GO_UP, GO_DOWN, GO_RIGHT, GO_LEFT, OPEN_DOOR, OPEN_TILL, TAKE_CASH, NO_ACTION };
// Duration in thirds of a second for each recordable action.
extern const unsigned char planDuration[NO_ACTION];
enum { LOCKED, INSIDE, REGISTER_OPEN };

typedef struct
{
    unsigned short x, y, ticks, loot;
    unsigned char facing, landscape;
} Burglar;

typedef struct
{
    Burglar end;
    unsigned short count;
    unsigned char actions[1024];
} Plan;

typedef struct
{
    Burglar actor;
    unsigned short cursor, elapsed, phase;
} Replay;

void planReset(Plan *plan);
unsigned short planContext(const Burglar *actor);
int planRecord(Plan *plan, unsigned short action);
void planUndo(Plan *plan);
// Store only the commands. Rebuild and validate the endpoint against this map.
unsigned short planPack(const Plan *plan, unsigned char *data, unsigned short capacity);
int planUnpack(Plan *plan, const unsigned char *data, unsigned short size);
int atCar(const Burglar *actor);
void replayStart(Replay *replay);
int replayFrame(Replay *replay, const Plan *plan, unsigned short hz);

#endif
