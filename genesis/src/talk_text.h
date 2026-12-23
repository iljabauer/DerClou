#ifndef CLOU_TALK_TEXT_H
#define CLOU_TALK_TEXT_H

#include <stdint.h>

// Immutable German Profi text, panel.h encoding. '\n' separates rows,
// 38 columns for speech, 36 for options. Invalid IDs return null.
// LocationNr (not object ID); TCMAIN person IDs 9802..9858.
const char *lookScene(unsigned location);
const char *lookPerson(unsigned person); // for contacts without MARKET_FILE

typedef struct TalkNode TalkNode;
typedef struct {
    const char *word;
    const TalkNode *reply;
    uint8_t before, after; // offer if known >= before; raise known to at least after
} TalkTopic;
struct TalkNode {
    const char *text;
    const TalkTopic *topics; // count entries, in source order; cycles are legal
    uint8_t count;
};

// knows = previous MARKET_KNOWS flag (not the numeric sympathy score).
// Use LONDON_NONE for phone. Marc at his office overrides both greetings.
const TalkNode *talkGreeting(unsigned person, unsigned location, int knows);
enum { TALK_TOPICS = 5, TALK_STYLES = 6, TALK_BUFFER = 64 };
// One gameDraw(rng, TALK_STYLES) per eligible topic upon preparing a menu.
// Cache styles across redraws. Both formatters return buffer or null on error.
const char *talkQuestion(const TalkTopic *topic, unsigned style, char buffer[TALK_BUFFER]);
const char *talkOffer(unsigned percent, char buffer[TALK_BUFFER]); // 1..90

// After topics, enumerate the active TalkBits in ascending order, then BYE.
// Indices 0..3 correspond to bit positions, not masks. OFFER invokes the
// recruitment menu. For POLICE pass the current KnownToPolice (0..255).
enum { TALK_OFFER, TALK_JOB, TALK_POLICE, TALK_ABILITY, TALK_BYE,
       LOOK_AREA, LOOK_PEOPLE, LOOK_DONE, LOOK_EMPTY, TALK_EMPTY, TALK_CANCEL,
       TALK_TWO, TALK_THREE, TALK_FOUR, TALK_ACCEPT, TALK_DECLINE, TALK_REFUSED,
       TALK_CONNECT, TALK_HANG_UP, TALK_NO_CONTACTS, TALK_BEN, TALK_BUSY, TALK_ABSENT,
       TALK_HI, TALK_MENU, LOOK_MENU, TALK_PHONE, TALK_LABELS };
const char *talkLabel(unsigned index);
const char *talkAnswer(unsigned person, unsigned question, uint8_t knownToPolice);

#endif
