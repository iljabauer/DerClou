#ifndef CLOU_CONVERSATION_H
#define CLOU_CONVERSATION_H

#include "campaign.h"

// Standard London actions, including their time charges on cancellation.
void conversationLook(Campaign *c, unsigned location);
void conversationTalk(Campaign *c, unsigned location);
void conversationPhone(Campaign *c);

#endif
