#ifndef CLOU_PASSWORD_H
#define CLOU_PASSWORD_H

#include "campaign.h"
#include "unlock.h"

// Each character holds five bits. Allow even a full inventory of unsold
// goods, without allocating a second copy of the encoded data on the stack.
enum { PASSWORD_MAX = 1040 };
extern const char passwordAlphabet[33];

// Hotel checkpoints only. NUL-terminated, no separators. Invalid input
// leaves the current campaign untouched. Shared scratch, not reentrant.
unsigned passwordEncode(const Campaign *campaign, char code[PASSWORD_MAX + 1]);
int passwordDecode(const char *code, Campaign *campaign);
void passwordShow(const Campaign *campaign);
int passwordEnter(Campaign *campaign, TitleUnlock *unlock);

#endif
