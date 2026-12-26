#ifndef CLOU_NARRATIVE_H
#define CLOU_NARRATIVE_H

#include <stdint.h>

// Scene IDs from story.h. Location numbers and object IDs are different namespaces.
#define NARRATIVE_START     21495808UL
#define NARRATIVE_ARRIVAL   22282240UL
#define NARRATIVE_FREE_RIDE 21233664UL
#define NARRATIVE_HOTEL     22544384UL
#define NARRATIVE_DANNER    22806528UL
#define NARRATIVE_GLUDO     23068672UL
#define NARRATIVE_MAMI      23855104UL
#define NARRATIVE_BRIGGS    24117248UL
#define NARRATIVE_SEARCH    24641536UL
#define NARRATIVE_FIRST_JOB 24903680UL
#define NARRATIVE_SAILOR    25165824UL
#define NARRATIVE_CALL      25427968UL
#define NARRATIVE_NEW_GAME  45350912UL
#define NARRATIVE_END        3932160UL

enum { NARRATIVE_SCENES = 131, NARRATIVE_SECTIONS = 118 };
typedef struct {
    uint32_t id;
    const char *name;
    int16_t minutes; // -1 for the SDL 0xffffffff sentinel
    uint16_t actions, limit; // 65535 = unlimited
    int8_t location, at; // -1 = interrupt, -1 = anywhere, respectively
    uint8_t probability, required, excluded, successors;
    uint16_t links;
} NarrativeScene;

// ROM in TCSTORY.PC order after PatchStory. Links within each group use zero-based indices.
extern const NarrativeScene narrativeScenes[NARRATIVE_SCENES];
const NarrativeScene *narrativeScene(uint32_t id);
const NarrativeScene *narrativeLocation(uint8_t location);
enum { NARRATIVE_REQUIRED, NARRATIVE_EXCLUDED, NARRATIVE_SUCCESSOR };
const NarrativeScene *narrativeLink(const NarrativeScene *scene, unsigned group, unsigned index);

// Start with a zeroed history. Record only completed scenes (including normal
// locations), not the interrupted scene. Serialize counters individually.
typedef struct { uint16_t count[NARRATIVE_SCENES]; } NarrativeHistory;
uint16_t narrativeCount(const NarrativeHistory *history, uint32_t id);
void narrativeRecord(NarrativeHistory *history, uint32_t id);
void narrativeReset(NarrativeHistory *history, uint32_t id);
int narrativeEligible(const NarrativeHistory *history, uint32_t id, uint8_t location);
// After location init, before its menu. PC draws [0,254] once per candidate,
// even for guaranteed scenes. Null draw = 0. No second interrupt until Done.
uint32_t narrativeInterrupt(const NarrativeHistory *history, uint32_t current, uint8_t location,
                            uint8_t (*draw)(void *), void *context);

typedef struct {
    const char *key, *speaker, *text; // panel.h encoding; '\n' between wrapped lines
    uint8_t portrait, choices; // 0 choices = speech, otherwise NUL-separated responses
} NarrativeText;
const NarrativeText *narrativeSection(unsigned index); // STORY_0D, sorted by key
const NarrativeText *narrativeText(const char *key);
const char *narrativeResponse(const NarrativeText *text, unsigned index);
// Requires panelInit(..., 10). Up/Down wrap, A/Start confirm, B back a page
// or cancel on the first. Returns zero-based response, 0 for speech, -1 on cancel/error.
int narrativeRead(const char *key);
// Revisit a previous page without replaying its sound or cosmetic draws.
int narrativeReread(const NarrativeText *text);
// Mary's shop dialogue: 0 on completion, -1 on cancellation or missing text.
int explainTool(uint16_t id);

typedef struct {
    uint32_t money;
    uint8_t room; // 0 first visit, 1 refused, 2 has key
    uint8_t identityCard, ring;
} NarrativeFacts;

typedef enum {
    NARRATIVE_SAY, NARRATIVE_CHOICE,         // text is non-null
    NARRATIVE_KNOW, NARRATIVE_PRESENT,       // object ID
    NARRATIVE_GIVE,                         // object ID; amount = loot value if any
    NARRATIVE_EXACT, NARRATIVE_STRIKE,     // building ID; amount = increment
    NARRATIVE_CASH,                         // signed delta in amount
    NARRATIVE_ROOM, NARRATIVE_CARD,         // value = new state
    NARRATIVE_TAXI, NARRATIVE_VISIT,        // unlock / show LocationNr
    NARRATIVE_PICTURE,                      // picture ID; amount = 60 Hz ticks, 0 backdrop, -1 wait
    NARRATIVE_RESIDENT,                     // person ID; amount = in London (0/1)
    NARRATIVE_RESTOCK,                      // burglary number for marketRestock
    NARRATIVE_TIME, NARRATIVE_DAY, NARRATIVE_TOMORROW, // extra minutes, set day, next day's minute
    NARRATIVE_RESET,                        // clear this scene counter
    NARRATIVE_DONE                          // record scene ID and charge amount minutes
} NarrativeKind;

typedef struct {
    NarrativeKind kind;
    const NarrativeText *text;
    uint32_t value;
    int16_t amount;
} NarrativeEvent;

// Synchronous, ordered event stream. Return a zero-based choice, 0 for other
// events, negative to abort. Stage effects until DONE if allowing cancellation.
typedef int (*NarrativeSink)(void *context, const NarrativeEvent *event);
int narrativePanel(void *context, const NarrativeEvent *event); // handles SAY/CHOICE only
// C skips prose until a choice. The kiosk exchanges also accept Start
// for skipping, so only A can confirm an answer there.
int narrativeStory(const NarrativeEvent *event, uint8_t *skip, int skipStart);
// Runs one story.c Done handler; returns the next scene ID, or 0 on cancel,
// invalid response or unsupported handler. Null facts = all zero. Null sink = panel.
uint32_t narrativePlay(uint32_t id, const NarrativeFacts *facts, NarrativeSink sink, void *context);

#endif
