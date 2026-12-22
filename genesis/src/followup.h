#ifndef CLOU_FOLLOWUP_H
#define CLOU_FOLLOWUP_H

#include "campaign.h"

enum { FOLLOWUP_SECTIONS = 104, FOLLOWUP_CANCEL = -1, FOLLOWUP_UNHANDLED = -2 };

// STORY_1D keys only. DEADLOCK and THE_END_MONASTERY differ from STORY_0D.
const NarrativeText *followupSection(unsigned index);
const NarrativeText *followupText(const char *key);
int followupRead(const char *key); // same controls and result as narrativeRead

// Presentation only. Null view (or sink) uses narrativePanel, panelInit(..., 10).
// Custom sinks receive SAY/CHOICE, VISIT, PICTURE and PRESENT. A birthday greeting's
// value is the guest's object ID. Event and text valid during the callback.
typedef struct {
    NarrativeSink sink;
    void *context;
    uint8_t (*draw10)(void *context); // birthday: [0,9], null = invite all eligible
} FollowupView;

// Before campaignScene, for an interrupt already selected by narrativeInterrupt.
// Pass the result to campaignScene once if >= 0. -1 cancelled, -2 not STORY_1.
int followupPlay(const Campaign *campaign, uint32_t scene, const FollowupView *view);
// Pass only the newly triggered bits returned by campaignSouth.
int followupSouth(const Campaign *campaign, unsigned bits, const FollowupView *view);
// After campaignFinal(Tower) commits. Includes the Mafia and Ken's plan.
int followupTower(const Campaign *campaign, const FollowupView *view);
// After Starford (starford = 1), or a normal job's prison/deadlock (0).
// The confession's family ending is played by followupPlay itself.
int followupEnding(const Campaign *campaign, int starford, const FollowupView *view);

#endif
