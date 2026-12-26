#ifndef CLOU_REPORTS_H
#define CLOU_REPORTS_H

#include "job.h"

// One live replay (planner or Starford example). No preview or save state.
void reportsReset(void);
void reportsCall(const Job *job, unsigned recipient);
// Poll even in menus so a release there also rearms fast-forward.
int reportsFast(unsigned keys);
int reportsAge(void); // true if the compact warning just expired
// Call once after each running tick. On a new warning stop the current batch.
int reportsCollect(const Job *job, unsigned hz, int fast);
void reportsSpeed(unsigned row, int fast);
int reportsNotice(const Job *job); // replaces rows 2-4 while active
unsigned reportsBrowse(const Job *job, unsigned held); // modal, returns current pad

#endif
