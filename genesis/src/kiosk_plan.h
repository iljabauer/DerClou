#ifndef CLOU_KIOSK_PLAN_H
#define CLOU_KIOSK_PLAN_H

#include "editor.h"
#include "game.h"
#include "job.h"
#include "plan.h"

// Keep this at a fixed address until the last replay has been settled.
typedef struct
{
    JobPlan config;
    CrewTrack tracks[2];
    MarketPerson people[2];
} KioskPlan;

int kioskPrepare(KioskPlan *session, const GameState *game);
// Append the zoom editor's steps to Matt's empty track. The original plan
// remains available when the player backs out of the full editor.
int kioskImport(Editor *editor, const Plan *quick);

#endif
