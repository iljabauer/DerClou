#include "conversation.h"
#include "information.h"
#include "panel.h"
#include "random_game.h"
#include "residents.h"
#include "streets.h"
#include "talk_text.h"

// People lists close before the first question. Share their scratch space
// so the nested speech and offer menus fit the 2,560-byte SGDK stack.
static union {
    struct {
        uint16_t ids[MARKET_PEOPLE - 1];
        const char *names[MARKET_PEOPLE];
    } list;
    char questions[TALK_TOPICS][TALK_BUFFER];
} scratch;

int conversationSay(uint16_t id, const char *text)
{
    const MarketPerson *p = marketPerson(id);
    if (!text || !p) return -1;
    NarrativeText speech = {.speaker = p->name, .portrait = p->picture, .text = text};
    return narrativePanel(0, &(NarrativeEvent){.kind = NARRATIVE_SAY, .text = &speech});
}

// Keep a two-line question on one page. A continuation has the same ink
// as its first line but no separate cursor stop.
static const char *line(const char *s, unsigned row, int selected)
{
    char text[37];
    unsigned n = 0;
    while (*s && *s != '\n' && n < 36) text[n++] = *s++;
    text[n] = 0;
    label(3, row, text, selected ? GOLD : PAPER);
    return *s == '\n' ? s + 1 : s;
}

int conversationChoose(const char *title, const char *const *items, unsigned count,
                       unsigned cursor, int cancel)
{
    if (cursor >= count || count > MARKET_PEOPLE) return -1;
    // At most 58 one-line names (including cancel), or ten questions
    // with up to two lines each. Leave a sentinel after the last page.
    uint8_t first[(MARKET_PEOPLE + 6) / 7 + 1] = {0};
    unsigned pages = 1, rows = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned height = 1;
        for (const char *p = items[i]; *p; ++p) height += *p == '\n';
        if (rows + height > 7)
        {
            if (pages >= sizeof first - 1) return -1;
            first[pages++] = i;
            rows = 0;
        }
        rows += height;
    }
    first[pages] = count;
    unsigned held = padRead();
    for (;;)
    {
        unsigned page = 0;
        while (cursor >= first[page+1]) ++page;
        panelClear();
        label(1, 0, title, GOLD);
        if (pages > 1)
        {
            char text[] = "< 1/1 >";
            text[2] += page;
            text[4] += pages - 1;
            label(1, 1, text, PAPER);
        }
        unsigned row = 2;
        for (unsigned i = first[page]; i < first[page+1]; ++i)
        {
            if (i == cursor) label(1, row, ">", GOLD);
            const char *p = items[i];
            do p = line(p, row++, i == cursor); while (*p);
        }
        unsigned key = panelMenu(MENU_NORMAL, !cancel ? "A W" AE "hlen" :
                       pages > 1 ? "<> Seite  A OK  B Zur" UE "ck" : "A W" AE "hlen  B Zur" UE "ck");
        do
        {
            unsigned pad = nextFrame();
            key |= pad & ~held;
            held = pad;
        } while (!key);
        if (cancel && (key & PAD_B)) return -1;
        if (key & (PAD_A | PAD_START)) return cursor;
        if (key & PAD_UP) cursor = cursor ? cursor-1 : count-1;
        else if (key & PAD_DOWN) cursor = cursor+1 == count ? 0 : cursor+1;
        else if ((key & PAD_LEFT) && page) cursor = first[page-1];
        else if ((key & PAD_RIGHT) && page+1 < pages) cursor = first[page+1];
    }
}

static int menu(const char *title, unsigned first, unsigned count, int cancel)
{
    const char *items[3];
    for (unsigned i = 0; i < count; ++i) items[i] = talkLabel(first + i);
    return conversationChoose(title, items, count, 0, cancel);
}

static uint16_t people(const Campaign *c, unsigned location, int talk)
{
    uint16_t *ids = scratch.list.ids;
    const char **items = scratch.list.names;
    unsigned count = residentsHere(c, location, ids, MARKET_PEOPLE - 1);
    if (!count)
    {
        conversationSay(MARKET_MATT, talkLabel(talk ? TALK_EMPTY : LOOK_EMPTY));
        return 0;
    }
    for (unsigned i = 0; i < count; ++i) items[i] = marketPerson(ids[i])->name;
    items[count] = talkLabel(talk ? TALK_CANCEL : LOOK_DONE);
    unsigned cursor = 0;
    for (;;)
    {
        int answer = conversationChoose(talkLabel(talk ? TALK_MENU : LOOK_PEOPLE), items, count+1, cursor, 1);
        if (answer < 0 || (unsigned)answer == count) return 0;
        cursor = answer;
        uint16_t id = ids[cursor];
        if (talk) return id;
        if (c->contacts.people[id - MARKET_MATT].flags & MARKET_FILE) informationPerson(c, id);
        else conversationSay(MARKET_MATT, lookPerson(id));
    }
}

void conversationLook(Campaign *c, unsigned location)
{
    for (;;)
    {
        int action = menu(talkLabel(LOOK_MENU), LOOK_AREA, 3, 1);
        if (action == 0) conversationSay(MARKET_MATT, lookScene(location));
        else if (action == 1) people(c, location, 0);
        else break;
    }
    campaignAdvance(c, 1);
}

static void offer(Campaign *c, uint16_t id)
{
    char text[TALK_BUFFER];
    unsigned group = 2 + menu("Wie viele Leute?", TALK_TWO, 3, 0);
    unsigned share = marketShare(&c->contacts, id, group);
    conversationSay(id, talkOffer(share, text));
    int accept = menu("Angebot", TALK_ACCEPT, 2, 0) == 0;
    marketRecruit(&c->contacts, id, accept);
    if (!accept) conversationSay(id, talkLabel(TALK_REFUSED));
}

static void speak(Campaign *c, uint16_t id, unsigned location)
{
    MarketContact *contact = marketContact(&c->contacts, id);
    const MarketPerson *p = marketPerson(id);
    const TalkNode *node = talkGreeting(id, location, contact->flags & MARKET_KNOWS);
    campaignKnow(c, id);
    marketMeet(&c->contacts, id);
    // Vary Matt's phrasing without advancing gameplay on cosmetic draws.
    uint32_t style = c->rng;
    int greeting = 1;
    while (node)
    {
        if (greeting && conversationSay(id, node->text) < 0) return;
        const char *items[TALK_TOPICS + 5];
        uint8_t choice[TALK_TOPICS + 4];
        unsigned n = 0;
        for (unsigned i = 0; i < node->count; ++i)
        {
            const TalkTopic *topic = node->topics + i;
            if (contact->known < topic->before) continue;
            items[n] = talkQuestion(topic, gameDraw(&style, TALK_STYLES), scratch.questions[i]);
            choice[n++] = i;
        }
        unsigned topics = n;
        unsigned bits = (p->talkBits & ~MARKET_JOB) | (contact->flags & MARKET_JOB);
        for (unsigned bit = 0; bit < TALK_BYE; ++bit)
            if (bits & (1u << bit))
            {
                items[n] = talkLabel(bit);
                choice[n++] = bit;
            }
        items[n] = talkLabel(TALK_BYE);
        int picked = conversationChoose(p->name, items, n+1, 0, 1);
        if (picked < 0 || (unsigned)picked == n) return;
        unsigned index = choice[picked];
        greeting = (unsigned)picked < topics;
        if (greeting)
        {
            const TalkTopic *topic = node->topics + index;
            if (contact->known < topic->after) contact->known = topic->after;
            node = topic->reply;
        }
        else if (index == TALK_OFFER) offer(c, id);
        else conversationSay(id, talkAnswer(id, index, c->recognition[id - MARKET_MATT]));
    }
}

void conversationTalk(Campaign *c, unsigned location)
{
    uint16_t id = people(c, location, 1);
    if (id) speak(c, id, location);
    campaignAdvance(c, 7);
}

// tcTelefon lists Matt's knows relations, including people who left London.
// Use Information's table order; reserve the last entry for DONT_CONNECT_ME.
static uint16_t phoneBook(const Campaign *c)
{
    uint16_t *ids = scratch.list.ids;
    const char **items = scratch.list.names;
    unsigned count = 0;
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        if (c->contacts.people[i].flags & MARKET_KNOWS)
        {
            ids[count] = MARKET_MATT + i;
            items[count] = marketPerson(ids[count])->name;
            ++count;
        }
    if (!count)
    {
        conversationSay(MARKET_MATT, talkLabel(TALK_NO_CONTACTS));
        return 0;
    }
    if (conversationSay(MARKET_MATT, talkLabel(TALK_CONNECT)) < 0) return 0;
    items[count] = talkLabel(TALK_HANG_UP);
    int picked = conversationChoose(talkLabel(TALK_PHONE), items, count + 1, 0, 1);
    return picked < 0 || (unsigned)picked == count ? 0 : ids[picked];
}

void conversationPhone(Campaign *c)
{
    enum { BEN = 9844 };
    // StdHandle charges once before tcTelefon, including empty and cancelled calls.
    campaignAdvance(c, 4);
    streetIllustration(175);
    uint16_t id = phoneBook(c);
    if (id)
    {
        // Ben's aside still falls through to the ordinary livesIn and busy checks.
        if (id == BEN) conversationSay(BEN, talkLabel(TALK_BEN));
        if (!campaignResident(c, id)) conversationSay(BEN, talkLabel(TALK_ABSENT));
        else if (gameDraw(&c->rng, 9) == 3) conversationSay(BEN, talkLabel(TALK_BUSY));
        else speak(c, id, LONDON_NONE);
    }
    streetIllustration(173);
}
