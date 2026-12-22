#ifndef CLOU_STORAGE_H
#define CLOU_STORAGE_H

enum { STORAGE_GAME, STORAGE_PLAN };
enum { STORAGE_SLOTS = 3, STORAGE_GAME_CAPACITY = 6144, STORAGE_PLAN_CAPACITY = 4096 };

// Slots 0..2. Write returns 1 on success. Read returns the nonzero payload
// length; treat data as scratch until then. Both return 0 on failure.
int storageWrite(unsigned short slot, unsigned short kind, const unsigned char *data,
                 unsigned short length);
unsigned short storageRead(unsigned short slot, unsigned short kind, unsigned char *data,
                           unsigned short capacity);
// Distinguish an erased record from an unreadable one after a failed read.
int storageEmpty(unsigned short slot, unsigned short kind);

#ifndef __m68k__
// Host-only cartridge image and fault injection. Negative budget = unlimited.
extern unsigned char storageHostSRAM[32768];
extern int storageHostWritesLeft;
extern int storageHostStuckByte;
extern unsigned long storageHostRomEnd;
#endif

#endif
