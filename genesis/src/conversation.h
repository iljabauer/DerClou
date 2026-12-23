#ifndef CLOU_CONVERSATION_H
#define CLOU_CONVERSATION_H

#include "campaign.h"

// Standard London actions, including their time charges on cancellation.
void conversationLook(Campaign *c, unsigned location);
void conversationTalk(Campaign *c, unsigned location);
void conversationPhone(Campaign *c);

// Paged lists reuse the same modal presentation for business transactions.
// Up to seven rows per page. Returns -1 on B, unless cancel is disabled.
int conversationChoose(const char *title, const char *const *items, unsigned count,
                       unsigned cursor, int cancel);
int conversationSay(uint16_t id, const char *text);

#endif
