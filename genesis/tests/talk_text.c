// Host regression for the public ROM reader. No renderer or campaign needed.
#include "talk_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check(const char *text, unsigned width)
{
    assert(text && *text);
    unsigned row = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p)
    {
        if (*p == '\n') { assert(row); row = 0; continue; }
        assert(*p >= 32 && *p <= 129 && ++row <= width);
        assert(*p != '[' && *p != ']' && *p != '%' && *p != '*');
    }
    assert(row);
}

static const TalkNode *seen[256];
static unsigned speeches, topics;

static void visit(const TalkNode *node)
{
    assert(node);
    for (unsigned i = 0; i < speeches; ++i) if (seen[i] == node) return;
    assert(speeches < 256);
    seen[speeches++] = node;
    check(node->text, 38);
    assert(node->count <= TALK_TOPICS && !!node->count == !!node->topics);
    for (unsigned i = 0; i < node->count; ++i)
    {
        const TalkTopic *topic = &node->topics[i];
        ++topics;
        assert(topic->before == 0);
        check(topic->word, 36);
        for (unsigned style = 0; style < TALK_STYLES; ++style)
        {
            char text[TALK_BUFFER];
            assert(talkQuestion(topic, style, text) == text);
            check(text, 36);
            for (char *p = text; *p; ++p) if (*p == '\n') *p = ' ';
            assert(strstr(text, topic->word));
        }
        visit(topic->reply);
    }
}

static void coverage(void)
{
    unsigned scenes = 0, abilities = 0;
    for (unsigned i = 0; i < 82; ++i)
        if (lookScene(i)) { check(lookScene(i), 38); ++scenes; }
    assert(scenes == 69 && !lookScene(8) && !lookScene(65) && !lookScene(66));
    assert(!lookScene(82) && !lookScene(255) && !strcmp(lookScene(9), lookScene(10)));
    for (unsigned p = 9802; p <= 9858; ++p)
    {
        check(lookPerson(p), 38);
        check(talkAnswer(p, TALK_JOB, 0), 38);
        const char *ability = talkAnswer(p, TALK_ABILITY, 0);
        if (ability) { check(ability, 38); ++abilities; }
        visit(talkGreeting(p, 255, 0));
        visit(talkGreeting(p, 255, 1));
    }
    visit(talkGreeting(9832, 5, 0));
    assert(abilities == 46 && speeches == 251 && topics == 179);
    for (unsigned i = 0; i < TALK_LABELS; ++i)
    {
        int speech = i == LOOK_EMPTY || i == TALK_EMPTY || i == TALK_REFUSED ||
                     i == TALK_CONNECT || (i >= TALK_NO_CONTACTS && i <= TALK_HI);
        check(talkLabel(i), speech ? 38 : 36);
    }
    assert(!talkLabel(TALK_LABELS) && !lookPerson(9801) && !lookPerson(9859));
    assert(!talkGreeting(9801, 0, 0) && !talkGreeting(65535, 5, 1));
    assert(!talkAnswer(0, TALK_JOB, 0) && !talkAnswer(9802, TALK_OFFER, 0));
    assert(!talkAnswer(9802, TALK_BYE, 0) && !talkAnswer(9803, TALK_ABILITY, 0));
}

static void dialogue(void)
{
    char text[TALK_BUFFER];
    const TalkNode *first = talkGreeting(9842, 4, 0);
    const TalkNode *again = talkGreeting(9842, 49, 1);
    assert(first != again && first->count == 2 && again->count == 2);
    assert(!strcmp(talkQuestion(first->topics, 0, text), "Was ist mit England?"));
    assert(first->topics[0].after == 30 && first->topics[1].after == 100);
    assert(again->topics[1].after == 120);
    const TalkNode *poland = first->topics[1].reply;
    assert(first->topics[0].reply->topics[0].reply == poland && again->topics[1].reply == poland);
    assert(poland->count == 1 && poland->topics->after == 200);
    assert(!strcmp(talkQuestion(poland->topics, 2, text), "Bierut?"));
    assert(strstr(poland->topics->reply->text, "2000") && !poland->topics->reply->count);
    assert(!talkQuestion(0, 0, text) && !talkQuestion(first->topics, TALK_STYLES, text));
    assert(!talkQuestion(first->topics, 0, 0));

    // Office and private greetings, SDL's exact-key fallbacks, cyclic replies.
    const TalkNode *business = talkGreeting(9832, 5, 0);
    assert(business == talkGreeting(9832, 5, 1) && business->count == 3);
    assert(!strcmp(business->topics[0].word, "Angebot"));
    assert(!strcmp(talkGreeting(9832, 255, 1)->topics->word, "Wagen"));
    assert(talkGreeting(9817, 4, 0) == talkGreeting(9803, 4, 0));
    assert(talkGreeting(9826, 4, 1) == talkGreeting(9834, 4, 1));
    const TalkNode *groul = talkGreeting(9819, 4, 0);
    assert(groul->count == 5);
    const TalkNode *women = groul->topics[0].reply->topics[0].reply;
    assert(women->topics->reply->topics->reply == women);

    assert(!strcmp(talkAnswer(9802, TALK_JOB, 0), "Ich bin Mechaniker."));
    assert(!strcmp(talkAnswer(9805, TALK_JOB, 0), "Ich habe keinen Beruf."));
    for (unsigned i = 0; i < 256; ++i)
    {
        const char *a = talkAnswer(9842, TALK_POLICE, i);
        check(a, 38);
        if (i) assert(!!strcmp(a, talkAnswer(9842, TALK_POLICE, i-1)) == (i % 52 == 0));
    }
    assert(!talkOffer(0, text) && !talkOffer(91, text) && !talkOffer(10, 0));
    for (unsigned i = 1; i <= 90; ++i)
    {
        char expected[TALK_BUFFER];
        snprintf(expected, sizeof expected, "Gut, dann will ich %u Prozent von der Beute.", i);
        check(talkOffer(i, text), 38);
        char *wrap = strchr(text, '\n');
        assert(wrap);
        *wrap = ' ';
        assert(!strcmp(text, expected));
    }
}

int main(void)
{
    coverage();
    dialogue();
    puts("Talk: 69 locations, 57 people, 251 speeches, 179 topics x 6 styles, 90 offers passed");
    return 0;
}
