#ifndef CLOU_PREVIEW_H
#define CLOU_PREVIEW_H

// NULL for live input. A test controller sees the most recent text plane.
typedef unsigned short (*Controller)(const char rows[10][41]);
void previewInit(Controller script);

#endif
