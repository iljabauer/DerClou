#ifndef CLOU_PLANFILE_H
#define CLOU_PLANFILE_H

#include "editor.h"
#include "job.h"

enum { PLANFILE_OK, PLANFILE_EMPTY, PLANFILE_PROTECTED, PLANFILE_CONFIRM,
       PLANFILE_MISMATCH, PLANFILE_TOOLS, PLANFILE_FULL, PLANFILE_ERROR };

// Slot 0..2. Pass the original configuration (not a live preview). A save
// returning CONFIRM must be retried with overwrite set after a second press.
// A failed load never changes the editor. Shared scratch, not reentrant.
int planFile(Editor *editor, const JobPlan *configuration, unsigned short slot,
             int save, int overwrite);
int planFilePresent(unsigned short slot);

#endif
