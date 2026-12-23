#ifndef CLOU_EDITOR_H
#define CLOU_EDITOR_H

#include "buildings.h"
#include "crew.h"

enum { EDITOR_BYTES = 8064 };

typedef struct
{
    const uint8_t *script; // non-null: immutable ROM partner, no pool allocation
    uint32_t id, ticks;     // nominal ticks, excluding stalls and work adjustments
    uint16_t size, last;    // stream bytes, offset of final action within stream
    uint8_t combat;
} EditorActor;

// Caller-owned; prefer static allocation. Treat fields as read-only. Editable
// CrewTrack streams share one pool in roster order, without fixed per-actor caps.
typedef struct
{
    const BuildingDef *building;
    EditorActor actors[CREW_BURGLARS];
    uint16_t used;
    uint8_t burglars;
    uint8_t data[EDITOR_BYTES];
} Editor;

// Pass 1..4 burglars (Matt first), with id and optional combat. Supply nonempty
// data/size ONLY for mandatory partners; keep that ROM alive. For Starford pass
// starfordTracks, 4. Guards belong to the replay job, not the editor.
int editorInit(Editor *editor, uint32_t building, const CrewTrack *roster, unsigned burglars);
int editorEditable(const Editor *editor, unsigned slot);
uint16_t editorFree(const Editor *editor);

// Actions use database IDs (including radio peers), not slot indices. Unused
// fields must be zero. Dynamic eligibility, tools, reach and collision are the
// world's responsibility. Failures leave the plan unchanged.
int editorAppend(Editor *editor, unsigned slot, CrewAction action);
// Undo one step of a GO run or one entire other command. Backtrack retains
// exactly `ticks` nominal ticks; only GO and WAIT may be cut in the middle.
int editorUndo(Editor *editor, unsigned slot);
int editorBacktrack(Editor *editor, unsigned slot, uint32_t ticks);

// Fill `burglars` descriptors and return that count. Append guards afterwards.
// Streams alias the editor/ROM: do not edit during replay. Refresh after edits.
unsigned editorTracks(const Editor *editor, CrewTrack *out);

// Inspect a bound burglar stream without consuming it. Return the nominal
// start of the action at tick (zero-based), or the track length and type 0
// at/past the end. Includes fixed ROM tracks.
uint32_t editorActionAt(const CrewTrack *track, uint32_t tick, CrewAction *action);

#endif
