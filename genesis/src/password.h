#ifndef CLOU_PASSWORD_H
#define CLOU_PASSWORD_H

#include "campaign.h"
#include "unlock.h"

// Each character holds five bits. Allow even a full inventory of unsold
// goods, without allocating a second copy of the encoded data on the stack.
enum { PASSWORD_MAX = 2240 }; // 16 pages of 140 symbols, including the CRC
extern const char passwordAlphabet[33];

// V7 for acquaintance order, V6 for police memory, V5 for learned skills,
// V4 for modified cars or V3. V1..6 import without acquisition order.
// V1..4 preserve their aggregate offers and start with ROM skill values.
// V1 restores its original scripted history, with
// unknown answers and the initial RNG. V1/V2 inherit checkpoint placements
// without consuming gameplay draws. The codec also accepts a fresh
// campaign; the caller controls which menus offer a password. NUL-terminated,
// no separators. Invalid input leaves the campaign untouched. Not reentrant.
unsigned passwordEncode(const Campaign *campaign, char code[PASSWORD_MAX + 1]);
int passwordDecode(const char *code, Campaign *campaign);
void passwordShow(const Campaign *campaign);
int passwordEnter(Campaign *campaign, TitleUnlock *unlock);

#endif
