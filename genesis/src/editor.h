#ifndef CLOU_EDITOR_H
#define CLOU_EDITOR_H

#include "buildings.h"
#include "crew.h"

// Even with a separate 4 KiB SRAM staging buffer the plan fits in 12 KiB.
// Leave space for save.c's schema and generation in the plan record.
enum { EDITOR_BYTES = 8064, EDITOR_SAVE_BYTES = 4096 - 5 };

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

// Separate non-overlapping SRAM buffer. Pack returns byte count or 0 (scratch
// contents unspecified). Unpack requires an initialized matching building and
// roster, validates before committing, and never loads scripts from SRAM.
// The storage layer handles CRC and generation pairing.
uint16_t editorPack(const Editor *editor, uint8_t *data, uint16_t capacity);
int editorUnpack(Editor *editor, const uint8_t *data, uint16_t size);

#endif
