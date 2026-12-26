#include "narrative.h"
#include "cues.h"
#include "market.h"
#include "panel.h"
#include "narrative_data.h"
#include "tool_text.h"

const NarrativeScene *narrativeScene(uint32_t id)
{
    unsigned lo = 0, hi = NARRATIVE_SCENES;
    while (lo < hi)
    {
        unsigned i = (lo + hi) / 2;
        if (narrativeScenes[i].id == id) return &narrativeScenes[i];
        if (narrativeScenes[i].id < id) lo = i + 1;
        else hi = i;
    }
    return 0;
}

const NarrativeScene *narrativeLocation(uint8_t location)
{
    // GetLocScene takes the first match: room 3, not the NewGame sentinel.
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
        if (narrativeScenes[i].location == location) return &narrativeScenes[i];
    return 0;
}

const NarrativeScene *narrativeLink(const NarrativeScene *s, unsigned group, unsigned index)
{
    if (!s || group > NARRATIVE_SUCCESSOR) return 0;
    unsigned offset = s->links, count = s->required;
    if (group >= NARRATIVE_EXCLUDED)
    {
        offset += count;
        count = s->excluded;
    }
    if (group == NARRATIVE_SUCCESSOR)
    {
        offset += count;
        count = s->successors;
    }
    return index < count ? &narrativeScenes[links[offset + index]] : 0;
}

uint16_t narrativeCount(const NarrativeHistory *h, uint32_t id)
{
    const NarrativeScene *s = narrativeScene(id);
    return s ? h->count[s - narrativeScenes] : 0;
}

void narrativeRecord(NarrativeHistory *h, uint32_t id)
{
    const NarrativeScene *s = narrativeScene(id);
    if (!s) return;
    uint16_t *count = &h->count[s - narrativeScenes];
    if (*count < 65535) ++*count;
}

void narrativeReset(NarrativeHistory *h, uint32_t id)
{
    const NarrativeScene *s = narrativeScene(id);
    if (s) h->count[s - narrativeScenes] = 0;
}

static int eligible(const NarrativeHistory *h, const NarrativeScene *s, uint8_t location)
{
    if (s->location != -1) return 1;
    if (s->limit != 65535 && h->count[s - narrativeScenes] >= s->limit) return 0;
    if (s->at != -1 && s->at != location) return 0;
    const uint8_t *link = links + s->links;
    for (unsigned i = 0; i < s->required; ++i)
        if (!h->count[*link++]) return 0;
    for (unsigned i = 0; i < s->excluded; ++i)
        if (h->count[*link++]) return 0;
    return 1;
}

int narrativeEligible(const NarrativeHistory *h, uint32_t id, uint8_t location)
{
    const NarrativeScene *s = narrativeScene(id);
    return s && eligible(h, s, location);
}

uint32_t narrativeInterrupt(const NarrativeHistory *h, uint32_t current, uint8_t location,
                            uint8_t (*draw)(void *), void *context)
{
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
    {
        const NarrativeScene *s = &narrativeScenes[i];
        if (s->location != -1 || s->id == current) continue;
        if (draw && draw(context) > s->probability) continue;
        if (eligible(h, s, location)) return s->id;
    }
    return 0;
}

const NarrativeText *narrativeSection(unsigned index)
{
    return index < NARRATIVE_SECTIONS ? &texts[index] : 0;
}

static int compareKey(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a - *b;
}

static const NarrativeText *lookup(const char *key, unsigned lo, unsigned hi)
{
    while (lo < hi)
    {
        unsigned i = (lo + hi) / 2;
        int order = compareKey(texts[i].key, key);
        if (!order) return &texts[i];
        if (order < 0) lo = i + 1;
        else hi = i;
    }
    return 0;
}

const NarrativeText *narrativeText(const char *key)
{
    if (!key) return 0;
    const NarrativeText *t = lookup(key, 0, NARRATIVE_SECTIONS);
    return t ? t : lookup(key, NARRATIVE_SECTIONS, sizeof(texts) / sizeof(*texts));
}

const char *narrativeResponse(const NarrativeText *t, unsigned index)
{
    if (!t || index >= t->choices) return 0;
    const char *p = t->text;
    while (index--)
        while (*p++) { }
    return p;
}

// Text is wrapped offline. Only one line and a ROM cursor are needed in RAM.
static const char *line(const char *p, unsigned x, unsigned y, unsigned color)
{
    char row[39];
    unsigned n = 0;
    while (*p && *p != '\n' && n < 38) row[n++] = *p++;
    row[n] = 0;
    label(x, y, row, color);
    return *p == '\n' ? p + 1 : p;
}

static const char *show(const NarrativeText *t, const char *page, unsigned selected, int fast)
{
    panelClear();
    label(1, 0, t->speaker, GOLD);
    unsigned y = 1;
    if (t->choices)
    {
        for (unsigned i = 0; i < t->choices; ++i)
        {
            if (i == selected) label(1, y, ">", GOLD);
            const char *p = narrativeResponse(t, i);
            while (*p) p = line(p, 3, y++, i == selected ? GOLD : PAPER);
        }
        label(1, 9, "Oben/Unten   A W" AE "hlen   B Zur" UE "ck", GOLD);
    }
    else
    {
        while (*page && y <= 7) page = line(page, 1, y++, PAPER);
        // Use the spacer above the controls rather than orphan a final line.
        const char *end = page;
        while (*end && *end != '\n') ++end;
        if (*page && !*end) page = line(page, 1, y, PAPER);
        label(1, 9, "A Weiter    B Zur" UE "ck", GOLD);
        if (*page) label(36, 9, "...", GOLD);
    }
    panelPortrait(t->portrait, t->choices ? HINT_ANSWER : fast ? HINT_FAST : HINT_STORY);
    panelShow();
    return page;
}

static int readText(const NarrativeText *t, uint8_t *skip, int skipStart)
{
    if (!t) return -1;
    const char *page = t->text;
    unsigned mask = PAD_A | PAD_START | PAD_B;
    if (t->choices)
    {
        mask |= PAD_UP | PAD_DOWN;
        if (skip) *skip = 0;
        if (skipStart) mask &= ~PAD_START;
    }
    else if (skip)
    {
        if (*skip) return 0;
        mask |= PAD_C;
    }
    unsigned selected = 0, held = padRead();
    for (;;)
    {
        const char *next = show(t, page, selected, skip != 0);
        unsigned pressed;
        do
        {
            unsigned pad = nextFrame();
            pressed = pad & ~held & mask;
            held = pad;
        } while (!pressed);
        if (skip && ((pressed & PAD_C) || (skipStart && (pressed & PAD_START))))
        {
            *skip = 1;
            return 0;
        }
        if (pressed & PAD_B)
        {
            if (page == t->text) return -1;
            // Skip the separator, then find the previous seven-line boundary.
            unsigned rows = 7;
            --page;
            while (page > t->text && rows)
                if (*--page == '\n') --rows;
            if (!rows) ++page;
        }
        else if (pressed & (PAD_A | PAD_START))
        {
            if (t->choices || !*next) return (int)selected;
            page = next;
        }
        else if (t->choices && (pressed & PAD_UP))
            selected = selected ? selected - 1 : t->choices - 1U;
        else if (t->choices && (pressed & PAD_DOWN))
            selected = selected + 1 == t->choices ? 0 : selected + 1;
    }
}

int narrativeReread(const NarrativeText *text)
{
    return readText(text, 0, 0);
}

static int present(const NarrativeText *text, uint8_t *skip, int skipStart)
{
    if (!text) return -1;
    if (skip && *skip && !text->choices) return 0;
    cueBefore(text->key);
    int result = readText(text, skip, skipStart);
    if (result >= 0) cueAfter(text->key);
    return result;
}

int narrativeRead(const char *key)
{
    return present(narrativeText(key), 0, 0);
}

int explainTool(uint16_t id)
{
    if (!marketTool(id) || !explanations[id - MARKET_TOOL]) return -1;
    const MarketPerson *mary = marketPerson(MARKET_MARY);
    NarrativeText speech = {.speaker = mary->name, .portrait = mary->picture,
                            .text = explanations[id - MARKET_TOOL]};
    return readText(&speech, 0, 0);
}

int narrativePanel(void *context, const NarrativeEvent *event)
{
    (void)context;
    return event->text ? present(event->text, 0, 0) : 0;
}

int narrativeStory(const NarrativeEvent *event, uint8_t *skip, int skipStart)
{
    return event->text ? present(event->text, skip, skipStart) : 0;
}

// STORY_0D contains individual Say calls, not their order or branches. Those
// live in story/story.c. Keep the scripts independent of game state and video.
typedef struct {
    NarrativeSink sink;
    void *context;
    int aborted;
} Stream;

static int sendEvent(Stream *s, NarrativeEvent event)
{
    if (s->aborted) return -1;
    int answer = s->sink(s->context, &event);
    if (answer < 0 || (event.kind == NARRATIVE_CHOICE && answer >= event.text->choices))
    {
        s->aborted = 1;
        return -1;
    }
    return answer;
}

static void effect(Stream *s, NarrativeKind kind, uint32_t value, int16_t amount)
{
    sendEvent(s, (NarrativeEvent){kind, 0, value, amount});
}

static int say(Stream *s, const char *key)
{
    const NarrativeText *t = narrativeText(key);
    if (!t)
    {
        s->aborted = 1;
        return -1;
    }
    return sendEvent(s, (NarrativeEvent){t->choices ? NARRATIVE_CHOICE : NARRATIVE_SAY, t, 0, 0});
}

static void taxi(Stream *s, uint8_t location)
{
    effect(s, NARRATIVE_TAXI, location, 0);
}

static uint32_t destination(uint8_t location)
{
    const NarrativeScene *scene = narrativeLocation(location);
    return scene ? scene->id : 0;
}

static uint32_t hotel(Stream *s, const NarrativeFacts *f)
{
    effect(s, NARRATIVE_KNOW, 9844, 0);
    if (f->room == 2) return destination(48);
    taxi(s, 2);
    taxi(s, 1);
    if (f->money >= 10)
    {
        say(s, "THE_KEY_PLEASE");
        say(s, "I_LL_FETCH_THE_KEY");
        say(s, "THANKS_FOR_KEY");
        effect(s, NARRATIVE_ROOM, 2, 0);
        effect(s, NARRATIVE_CASH, 0, -10);
        return destination(3);
    }
    if (f->room == 1)
    {
        say(s, "YOU_HAVE_NO_MONEY");
        return destination(0);
    }
    int choice;
    do
    {
        choice = say(s, "HOTEL_MATT_1");
        if (choice == 2) say(s, "HOTEL_ANT_13");
        if (choice == 3) say(s, "HOTEL_ANT_14");
    } while (choice == 2 || choice == 3);
    if (choice == 0)
    {
        say(s, "HOTEL_ANT_11");
        if (say(s, "HOTEL_MATT_2") == 1)
        {
            say(s, "HOTEL_ANT_22");
            effect(s, NARRATIVE_ROOM, 2, 0);
            say(s, "MILLIONAIRE");
            say(s, "THANKS_FOR_KEY");
            return destination(3);
        }
        say(s, "HOTEL_ANT_21");
    }
    if (choice == 1) say(s, "HOTEL_ANT_12");
    if (choice == 0 || choice == 1)
    {
        say(s, "HOTEL_MATT_3");
        say(s, "HOTEL_ANT_31");
    }
    effect(s, NARRATIVE_ROOM, 1, 0);
    return destination(0);
}

static uint32_t briggs(Stream *s)
{
    uint32_t next;
    effect(s, NARRATIVE_KNOW, 9805, 0);
    say(s, "BRIGGS_BRIGGS_1");
    say(s, "BRIGGS_MATT_1");
    say(s, "BRIGGS_BRIGGS_2");
    say(s, "BRIGGS_MATT_2");
    say(s, "BRIGGS_BRIGGS_3");
    if (say(s, "BRIGGS_MATT_3") == 0)
    {
        effect(s, NARRATIVE_GIVE, 509000UL, 0);
        effect(s, NARRATIVE_CASH, 0, 15);
        effect(s, NARRATIVE_EXACT, 509000UL, 255);
        effect(s, NARRATIVE_STRIKE, 509000UL, 5);
        say(s, "BRIGGS_BRIGGS_4");
        effect(s, NARRATIVE_PRESENT, 15, 0);
        effect(s, NARRATIVE_PRESENT, 509000UL, 0);
        say(s, "AFTER_MEETING_BRIGGS");
        effect(s, NARRATIVE_GIVE, 15, 0);
        next = destination(4);
    }
    else
    {
        say(s, "BRIGGS_BRIGGS_5");
        effect(s, NARRATIVE_PICTURE, 170, 0);
        say(s, "BRIGGS_MR_WHISKY");
        effect(s, NARRATIVE_TIME, 793, 0);
        effect(s, NARRATIVE_VISIT, 60, 0);
        say(s, "KLOSTER");
        say(s, "ABT");
        if (say(s, "HOLY_MATT") == 0)
        {
            say(s, "THE_END_MONASTERY");
            say(s, "THE_EDGE");
            next = NARRATIVE_NEW_GAME;
        }
        else
        {
            say(s, "EVIL_MATT");
            say(s, "EVIL_MATT_ABT");
            say(s, "EVIL_MATT_1");
            say(s, "EVIL_OLD_MATT");
            effect(s, NARRATIVE_GIVE, 9634, 320);
            effect(s, NARRATIVE_TOMORROW, 525, 0);
            next = destination(0);
        }
    }
    taxi(s, 10);
    taxi(s, 18);
    taxi(s, 20);
    taxi(s, 12);
    taxi(s, 68);
    return next;
}

static uint32_t burglary(Stream *s, unsigned job)
{
    // tcDone1stBurglary .. tcDone5thBurglary (including Profidisk).
    static const uint8_t stops[5][3] = {{22,16,75}, {14,72,0}, {35,33,74}, {31,29,70}, {27,39,77}};
    static const uint16_t residents[5][13] = {
        {9832,9818,9819,9831,9829,9842,9849,9856}, {9828,9802,9806}, {9809,9841,9830},
        {9834,9833,9826,9853,9850}, {9843,9811,9804,9838,9816,9839,9815,9813,9810,9808,9852,9858}
    };
    for (unsigned i = 0; i < 3 && stops[job - 1][i]; ++i) taxi(s, stops[job - 1][i]);
    if (job == 2) say(s, "FAHNDUNG");
    if (job == 3) effect(s, NARRATIVE_KNOW, 9822, 0);
    if (job == 4)
    {
        say(s, "ARREST_OLD_MATT_0");
        say(s, "ARREST_GLUDO_0");
        say(s, "ARREST_MATT_0");
        say(s, "ARREST_OLD_MATT_1");
        say(s, "ARREST_GLUDO_1");
    }
    if (job == 5) say(s, "5TH_OLD_0");
    effect(s, NARRATIVE_RESTOCK, job, 0);
    for (const uint16_t *p = residents[job - 1]; *p; ++p) effect(s, NARRATIVE_RESIDENT, *p, 1);
    if (job == 1) say(s, "LOBHUDEL");
    if (job == 3)
    {
        effect(s, NARRATIVE_PICTURE, 166, 0);
        say(s, "READ_TIMES_0");
        say(s, "READ_TIMES_GLUDO");
        say(s, "READ_TIMES_1");
        effect(s, NARRATIVE_PICTURE, 150, 0);
    }
    effect(s, NARRATIVE_RESET, NARRATIVE_SEARCH, 0);
    return destination(job == 4 ? 7 : job == 3 ? 58 : 3);
}

static uint32_t dealer(Stream *s, uint8_t at)
{
    static const uint16_t people[] = {9820, 9814, 9825};
    static const char *const names[] = {"Helen Parker", "Frank Maloya", "Eric Pooly"};
    static const uint8_t pictures[] = {60, 62, 148};
    unsigned i = at - 52;
    if (i >= 3) return 0;
    effect(s, NARRATIVE_KNOW, people[i], 0);
    NarrativeText t = *narrativeText("DEALER_IS_AFRAID");
    t.speaker = names[i];
    t.portrait = pictures[i];
    sendEvent(s, (NarrativeEvent){NARRATIVE_SAY, &t, 0, 0});
    return destination(at == 52 ? 2 : 0);
}

static uint32_t run(Stream *s, const NarrativeScene *scene, const NarrativeFacts *f)
{
    int choice;
    switch (scene->id)
    {
        case NARRATIVE_ARRIVAL:
            say(s, "ST_30_OLD");
            taxi(s, 0);
            taxi(s, 58);
            return NARRATIVE_START;
        case NARRATIVE_FREE_RIDE:
            effect(s, NARRATIVE_KNOW, 9821, 0);
            say(s, "AEHHH");
            say(s, "FREE_TICKET");
            return destination(8);
        case NARRATIVE_HOTEL: return hotel(s, f);
        case NARRATIVE_MAMI:
            say(s, "ST_31_OLD_0");
            say(s, "ST_31_MATT_0");
            say(s, "ST_31_OLD_1");
            return destination(3);
        case NARRATIVE_GLUDO:
            effect(s, NARRATIVE_KNOW, 9822, 0);
            switch (say(s, "POLI_MATT_1"))
            {
                case 0:
                    say(s, "POLI_ANT_11");
                    say(s, "POLI_MATT_2");
                    say(s, "POLI_ANT_21");
                    say(s, "POLI_MATT_5");
                    say(s, "POLI_ANT_51");
                    effect(s, NARRATIVE_CASH, 0, 10);
                    break;
                case 1: say(s, "POLI_ANT_12"); break;
                case 2: say(s, "POLI_ANT_13"); break;
                case 3: say(s, "BUSINESS_BYE"); break;
            }
            say(s, "POLI_MATT_6");
            effect(s, NARRATIVE_CARD, 1, 0);
            return destination(2);
        case NARRATIVE_DANNER:
            if (f->money < 10)
            {
                effect(s, NARRATIVE_KNOW, 9817, 0);
                say(s, "DANNER_1");
                choice = say(s, "DANNER_2");
                say(s, choice == 0 ? "DANNER_21" : choice == 1 ? "DANNER_22" : "DANNER_23");
                say(s, "DANNER_3");
                effect(s, NARRATIVE_CASH, 0, 20);
            }
            effect(s, NARRATIVE_RESIDENT, 9817, f->money >= 10);
            return destination(1);
        case NARRATIVE_BRIGGS: return briggs(s);
        case 31457280UL: // call from Pooly
            effect(s, NARRATIVE_KNOW, 9825, 0);
            if (f->ring)
            {
                say(s, "A_CALL_FOR_YOU");
                say(s, "DEALER_0");
                choice = say(s, "DEALER_MATT_1");
                say(s, choice == 2 ? "DEALER_2" : "DEALER_1");
            }
            return destination(3);
        case 46399488UL: // credits
            say(s, "A_LETTER_FOR_YOU");
            say(s, "SOME_CREDITS");
            say(s, "SO_EIN_SCH");
            return destination(3);
        case NARRATIVE_FIRST_JOB: return burglary(s, 1);
        case 25690112UL: return burglary(s, 2);
        case 25952256UL: return burglary(s, 3);
        case 26214400UL: return burglary(s, 4);
        case 26476544UL: return burglary(s, 5);
        case NARRATIVE_SAILOR:
            effect(s, NARRATIVE_KNOW, 9822, 0);
            say(s, "SAILOR_GLUDO_0");
            say(s, "SAILOR_MATT_0");
            say(s, "SAILOR_GLUDO_1");
            if (say(s, "SAILOR_MATT_1"))
            {
                say(s, "SAILOR_OLD_MATT_0");
                return destination(0);
            }
            say(s, "SAILOR_GLUDO_2");
            effect(s, NARRATIVE_DAY, 719792UL, 0);
            effect(s, NARRATIVE_VISIT, 7, 0);
            effect(s, NARRATIVE_PICTURE, 169, 0);
            say(s, "THE_END_PRISON");
            effect(s, NARRATIVE_VISIT, 60, 0);
            say(s, "PRISON_MONASTERY");
            return NARRATIVE_NEW_GAME;
        case NARRATIVE_CALL:
            effect(s, NARRATIVE_TIME, 130, 0);
            say(s, "A_CALL_FOR_YOU");
            say(s, "CALL_BRIGGS_0");
            say(s, "CALL_MATT_0");
            say(s, "CALL_BRIGGS_1");
            return destination(3);
        case 26738688UL: // arrest
            effect(s, NARRATIVE_PICTURE, 169, 0);
            effect(s, NARRATIVE_TIME, 1439, 0);
            say(s, "IN_PRISON_OLD_0");
            effect(s, NARRATIVE_PICTURE, 161, 0);
            return destination(7);
        case 27000832UL: // Gludo burns the office
            say(s, "5TH_OLD_1");
            say(s, "5TH_MATT_0");
            say(s, "5TH_GLUDO_0");
            say(s, "5TH_OLD_2");
            say(s, "5TH_GLUDO_1");
            say(s, "5TH_OLD_3");
            say(s, "5TH_GLUDO_2");
            effect(s, NARRATIVE_PICTURE, 162, 0);
            say(s, "5TH_OLD_4");
            say(s, "5TH_GLUDO_3");
            say(s, "5TH_OLD_5");
            say(s, "5TH_MATT_1");
            say(s, "5TH_GLUDO_4");
            say(s, "5TH_OLD_6");
            effect(s, NARRATIVE_PICTURE, 153, 0);
            say(s, "5TH_GLUDO_5");
            say(s, "5TH_OLD_7");
            return destination(2);
        case 27787264UL:
        case 28049408UL:
        case 28311552UL: return dealer(s, scene->at);
        case 30932992UL: // Walrus raid
            effect(s, NARRATIVE_KNOW, 9847, 0);
            say(s, "RAID_POLICE_0");
            say(s, "RAID_OLD_MATT_0");
            say(s, "RAID_MATT_0");
            say(s, "RAID_POLICE_1");
            say(s, f->identityCard ? "RAID_MATT_1" : "RAID_MATT_2");
            say(s, f->identityCard ? "RAID_OLD_MATT_1" : "RAID_OLD_MATT_2");
            return destination(f->identityCard ? 3 : 7);
        case 31195136UL: // Dart Jäger
            if (f->identityCard) return destination(7);
            effect(s, NARRATIVE_PICTURE, 169, 0);
            effect(s, NARRATIVE_KNOW, 9831, 0);
            say(s, "DART_GRULL_0");
            if (say(s, "DART_MATT_1") == 0)
            {
                say(s, "DART_GRULL_1");
                say(s, "DART_JAEGER_0");
                effect(s, NARRATIVE_PICTURE, 221, 0);
                say(s, "DART_JAEGER_1");
                effect(s, NARRATIVE_VISIT, 60, 0);
                say(s, "THE_END_MONASTERY");
                return NARRATIVE_NEW_GAME;
            }
            say(s, "DART_GRULL_2");
            say(s, "DART_OLD_MATT_0");
            effect(s, NARRATIVE_PICTURE, 161, 0);
            return destination(7);
        default: return 0;
    }
}

uint32_t narrativePlay(uint32_t id, const NarrativeFacts *facts, NarrativeSink sink, void *context)
{
    static const NarrativeFacts initial = {0};
    const NarrativeScene *scene = narrativeScene(id);
    if (!scene) return 0;
    Stream stream = {sink ? sink : narrativePanel, context, 0};
    uint32_t next = run(&stream, scene, facts ? facts : &initial);
    if (next) effect(&stream, NARRATIVE_DONE, id, scene->minutes);
    return stream.aborted ? 0 : next;
}
