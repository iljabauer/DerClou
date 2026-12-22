#ifndef CLOU_INVESTIGATE_H
#define CLOU_INVESTIGATE_H

// Original building number, or zero to browse the full catalogue. The caller
// restores its own scene and music after B; invalid IDs leave it untouched.
void investigate(unsigned long buildingId);

#endif
