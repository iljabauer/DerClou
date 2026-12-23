#include "talk_text.h"

typedef struct {
    const char *look, *job, *ability;
    uint8_t unknown, known;
} TalkPerson;

#include "talk_data.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static const TalkPerson *contact(unsigned person)
{
    return person >= 9802 && person - 9802 < COUNT(people) ? &people[person - 9802] : 0;
}

const char *lookScene(unsigned location)
{
    return location < COUNT(places) ? places[location] : 0;
}

const char *lookPerson(unsigned person)
{
    const TalkPerson *p = contact(person);
    return p ? p->look : 0;
}

const TalkNode *talkGreeting(unsigned person, unsigned location, int knows)
{
    const TalkPerson *p = contact(person);
    if (!p) return 0;
    if (person == WORKER && location == WORKPLACE) return &nodes[BUSINESS];
    return &nodes[knows ? p->known : p->unknown];
}

const char *talkLabel(unsigned index)
{
    return index < COUNT(labels) ? labels[index] : 0;
}

const char *talkAnswer(unsigned person, unsigned question, uint8_t knownToPolice)
{
    const TalkPerson *p = contact(person);
    if (!p) return 0;
    switch (question)
    {
        case TALK_JOB: return p->job;
        case TALK_POLICE: return police[knownToPolice / 52];
        case TALK_ABILITY: return p->ability;
        default: return 0;
    }
}

// Each generated template has exactly one %s and fits in at most two rows.
// Avoid stdio and variable-sized scratch storage on the cartridge.
static const char *insert(const char *format, const char *value, unsigned width, char *out)
{
    if (!out || !value) return 0;
    unsigned n = 0, space = 0;
    while (*format)
    {
        if (n >= TALK_BUFFER - 1) return 0;
        if (*format != '%') out[n] = *format++;
        else if (*value) out[n] = *value++;
        else { format += 2; continue; }
        if (out[n] == ' ' && n <= width) space = n;
        ++n;
    }
    if (n > width)
    {
        if (!space || n - space - 1 > width) return 0;
        out[space] = '\n';
    }
    out[n] = 0;
    return out;
}

const char *talkQuestion(const TalkTopic *topic, unsigned style, char buffer[TALK_BUFFER])
{
    if (!topic || style >= COUNT(styles)) return 0;
    return insert(styles[style], topic->word, 36, buffer);
}

const char *talkOffer(unsigned percent, char buffer[TALK_BUFFER])
{
    if (!percent || percent > 90) return 0;
    char digits[3] = {'0' + percent / 10, '0' + percent % 10, 0};
    return insert(offer, digits + (percent < 10), 38, buffer);
}
