// Host regression: the panel stub checks the text before panel.c could clip it.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "narrative.h"
#include "panel.h"

static char screen[10][41], pages[32][41];
static unsigned frame, pageCount, held;
static const char *buttons;
extern unsigned short shownPortrait;

void panelClear(void) { memset(screen, 0, sizeof(screen)); shownPortrait = 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p)
        assert(*p >= 32 && *p <= 129);
    strcpy(screen[y] + x, text);
}
void panelShow(void)
{
    assert(screen[0][1] && screen[9][1] && pageCount < 32);
    strcpy(pages[pageCount++], screen[1] + 1);
}
unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    assert(++frame < 200);
    if (frame % 3 == 1) held = 0;
    if (frame % 3 == 2)
    {
        switch (*buttons ? *buttons++ : 'a')
        {
            case 'a': held = PAD_A; break;
            case 's': held = PAD_START; break;
            case 'b': held = PAD_B; break;
            case 'u': held = PAD_UP; break;
            case 'd': held = PAD_DOWN; break;
            default: assert(0);
        }
    }
    return held;
}

static void pad(const char *keys)
{
    held = PAD_A;
    buttons = keys;
    frame = pageCount = 0;
}

static void reader(void)
{
    assert(!narrativeText(0) && !narrativeText("HOTEL_MATT") && !narrativeSection(118));
    assert(narrativeRead("missing") == -1);
    pad("as");
    assert(explainTool(9502) == 0 && !*buttons && pageCount == 2);
    assert(strstr(pages[0], "Ein Dietrich") && strcmp(pages[0], pages[1]));
    pad("sbb");
    assert(explainTool(9502) == -1 && !*buttons && pageCount == 3);
    assert(!strcmp(pages[0], pages[2]));
    pad("");
    assert(explainTool(0) == -1 && explainTool(9501) == -1 && !pageCount);
    unsigned answers = 0;
    for (unsigned i = 0; i < NARRATIVE_SECTIONS; ++i)
    {
        const NarrativeText *t = narrativeSection(i);
        assert(t && narrativeText(t->key) == t && *t->text);
        pad("");
        assert(narrativeRead(t->key) == 0);
        assert(shownPortrait == t->portrait);
        assert(!strcmp(screen[0] + 1, t->speaker));
        for (unsigned j = 0; j < t->choices; ++j)
        {
            assert(*narrativeResponse(t, j));
            ++answers;
        }
        assert(!narrativeResponse(t, t->choices));
    }
    assert(answers == 31);
    assert(!strcmp(narrativeResponse(narrativeText("HOTEL_MATT_2"), 1), "Mark Goldberg"));
    pad("us");
    assert(narrativeRead("HOTEL_MATT_1") == 4 && screen[6][1] == '>');
    pad("da");
    assert(narrativeRead("BRIGGS_MATT_3") == 1);
    pad("aabb");
    assert(!narrativeRead("ST_30_OLD"));
    assert(pageCount >= 7 && !strcmp(pages[0], pages[4]) && !strcmp(pages[1], pages[3]));
    pad("b");
    assert(!narrativePlay(NARRATIVE_MAMI, 0, 0, 0));
    pad("");
    assert(narrativePlay(NARRATIVE_MAMI, 0, 0, 0) == 2097152);
    assert(pageCount == 5 && !strcmp(pages[1], "Hallo Mami."));
    assert(strstr(screen[2] + 1, "Mr. Briggs") && strstr(screen[3] + 1, "Holland Street"));
}

static unsigned draws;
static uint8_t draw(void *p) { ++draws; return *(uint8_t *)p; }

static void graph(void)
{
    NarrativeHistory h = {0};
    unsigned interrupts = 0, links = 0;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
    {
        const NarrativeScene *s = &narrativeScenes[i];
        assert(narrativeScene(s->id) == s && *s->name);
        if (s->location == -1) ++interrupts;
        else if (s->id != NARRATIVE_NEW_GAME) assert(narrativeLocation(s->location) == s);
        for (unsigned group = 0; group < 3; ++group)
        {
            unsigned n = group == 0 ? s->required : group == 1 ? s->excluded : s->successors;
            for (unsigned j = 0; j < n; ++j) assert(narrativeLink(s, group, j));
            assert(!narrativeLink(s, group, n));
            links += n;
        }
    }
    assert(interrupts == 52 && links == 215 && !narrativeScene(1) && !narrativeLocation(255));
    assert(narrativeLocation(58)->actions == 331 && narrativeLocation(75)->id == 50855936);
    assert(narrativeLink(narrativeLocation(65), NARRATIVE_SUCCESSOR, 0) == narrativeLocation(66));
    assert(narrativeScene(26214400)->at == 3 && narrativeScene(26738688)->at == 7);
    assert(narrativeInterrupt(&h, NARRATIVE_START, 58, 0, 0) == NARRATIVE_ARRIVAL);
    narrativeRecord(&h, NARRATIVE_ARRIVAL);
    assert(!narrativeEligible(&h, NARRATIVE_ARRIVAL, 58));
    assert(!narrativeInterrupt(&h, 2359296, 4, 0, 0));
    assert(narrativeInterrupt(&h, 18612224, 48, 0, 0) == NARRATIVE_HOTEL);
    narrativeRecord(&h, NARRATIVE_HOTEL);
    assert(narrativeEligible(&h, NARRATIVE_HOTEL, 48));
    assert(narrativeInterrupt(&h, 2097152, 3, 0, 0) == NARRATIVE_MAMI);
    narrativeRecord(&h, NARRATIVE_MAMI);
    narrativeRecord(&h, 2097152);
    assert(!narrativeEligible(&h, NARRATIVE_HOTEL, 48));
    assert(narrativeInterrupt(&h, 2359296, 4, 0, 0) == NARRATIVE_BRIGGS);
    assert(!narrativeInterrupt(&h, NARRATIVE_BRIGGS, 4, 0, 0));
    narrativeRecord(&h, NARRATIVE_BRIGGS);
    assert(narrativeInterrupt(&h, 2097152, 3, 0, 0) == 31457280);
    narrativeRecord(&h, NARRATIVE_SEARCH);
    assert(narrativeInterrupt(&h, 2097152, 3, 0, 0) == NARRATIVE_FIRST_JOB);
    narrativeRecord(&h, NARRATIVE_FIRST_JOB);
    narrativeReset(&h, NARRATIVE_SEARCH);
    assert(!narrativeEligible(&h, 25690112, 3));
    for (unsigned i = 0; i < 65537; ++i) narrativeRecord(&h, 2097152);
    assert(narrativeCount(&h, 2097152) == 65535);
    narrativeRecord(&h, 28573696); // sixth job enables GeschenkImHotel
    uint8_t roll = 222;
    assert(!narrativeInterrupt(&h, 18612224, 48, draw, &roll) && draws == 52);
    roll = 221;
    assert(narrativeInterrupt(&h, 18612224, 48, draw, &roll) == 36700160);
}

typedef struct {
    const char *answers;
    const char *lines[32];
    unsigned count, done, minutes, room, card, fiat, kiosk, ring, taxi, reset;
    unsigned pictures, id[2], at[2];
    int cash;
} Trace;

static int collect(void *context, const NarrativeEvent *e)
{
    Trace *t = context;
    assert(!t->done);
    if (e->text)
    {
        assert(t->count < 32);
        t->lines[t->count++] = e->text->key;
        if (e->kind == NARRATIVE_CHOICE)
        {
            assert(e->text->choices && t->answers && *t->answers);
            return *t->answers++ - '0';
        }
        assert(e->kind == NARRATIVE_SAY && !e->text->choices);
    }
    switch (e->kind)
    {
        case NARRATIVE_PICTURE:
            assert(!e->text && !e->amount && t->pictures < 2);
            t->at[t->pictures] = t->count;
            t->id[t->pictures++] = e->value;
            break;
        case NARRATIVE_TAXI: ++t->taxi; break;
        case NARRATIVE_CASH: t->cash += e->amount; break;
        case NARRATIVE_ROOM: t->room = e->value; break;
        case NARRATIVE_CARD: t->card = e->value; break;
        case NARRATIVE_GIVE:
            if (e->value == 15) ++t->fiat;
            if (e->value == 509000) ++t->kiosk;
            if (e->value == 9634) t->ring = e->amount;
            break;
        case NARRATIVE_RESET: t->reset = e->value; break;
        case NARRATIVE_DONE: t->done = e->value; t->minutes = e->amount; break;
        default: break;
    }
    return 0;
}

static void pictureOrder(void)
{
    // Positions count desktop Say calls, including the answer prompt.
    static const struct {
        uint32_t scene;
        const char *answers;
        unsigned first, at, second, then;
    } cases[] = {
        {NARRATIVE_BRIGGS, "0", 0,0,0,0},
        {NARRATIVE_BRIGGS, "11", 170,7,0,0},
        {25165824, "0", 169,5,0,0},
        {25165824, "1", 0,0,0,0},
        {25952256, "", 166,0,150,3},
        {26738688, "", 169,0,161,1},
        {27000832, "", 162,7,153,13},
        {31195136, "0", 169,0,221,4},
        {31195136, "1", 169,0,161,4},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i)
    {
        Trace t = {.answers = cases[i].answers};
        assert(narrativePlay(cases[i].scene, 0, collect, &t));
        assert(t.id[0] == cases[i].first && t.at[0] == cases[i].at);
        assert(t.id[1] == cases[i].second && t.at[1] == cases[i].then);
    }
    Trace t = {0};
    NarrativeFacts badge = {.identityCard = 1};
    assert(narrativePlay(31195136, &badge, collect, &t) && !t.pictures);
}

static void scripts(void)
{
    NarrativeFacts f = {.money = 3};
    Trace t = {.answers = "2301"};
    assert(narrativePlay(NARRATIVE_HOTEL, &f, collect, &t) == 2097152);
    assert(t.room == 2 && !t.cash && t.taxi == 2 && t.minutes == 10);
    assert(!strcmp(t.lines[1], "HOTEL_ANT_13") && !strcmp(t.lines[3], "HOTEL_ANT_14"));
    assert(!strcmp(t.lines[7], "HOTEL_ANT_22") && !strcmp(t.lines[9], "THANKS_FOR_KEY"));
    t = (Trace){.answers = "00"};
    assert(narrativePlay(NARRATIVE_HOTEL, &f, collect, &t) == 20185088 && t.room == 1);
    t = (Trace){.answers = "0"};
    assert(narrativePlay(NARRATIVE_GLUDO, &f, collect, &t) == 20971520 && t.card && t.cash == 10);
    f.room = 1;
    f.money += t.cash;
    t = (Trace){0};
    assert(narrativePlay(NARRATIVE_HOTEL, &f, collect, &t) == 2097152 && t.room == 2 && t.cash == -10);
    t = (Trace){.answers = "0"};
    assert(narrativePlay(NARRATIVE_BRIGGS, &f, collect, &t) == 2359296);
    assert(t.cash == 15 && t.fiat == 1 && t.kiosk == 1 && t.minutes == 33 && t.taxi == 5);
    t = (Trace){.answers = "10"};
    assert(narrativePlay(NARRATIVE_BRIGGS, &f, collect, &t) == NARRATIVE_NEW_GAME && !t.kiosk);
    t = (Trace){.answers = "11"};
    assert(narrativePlay(NARRATIVE_BRIGGS, &f, collect, &t) == 20185088 && t.ring == 320);
    t = (Trace){.answers = "9"};
    assert(!narrativePlay(NARRATIVE_BRIGGS, &f, collect, &t) && !t.done && !t.kiosk);
    t = (Trace){0};
    assert(narrativePlay(NARRATIVE_FIRST_JOB, &f, collect, &t) == 2097152);
    assert(t.reset == NARRATIVE_SEARCH && t.minutes == 17);
    unsigned scripted = 0;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
    {
        uint32_t id = narrativeScenes[i].id;
        t = (Trace){.answers = "00"};
        uint32_t next = narrativePlay(id, 0, collect, &t);
        if (!next) { assert(!t.count && !t.done); continue; }
        assert(narrativeScene(next) && t.done == id);
        ++scripted;
    }
    assert(scripted == 23);
}

int main(void)
{
    graph();
    reader();
    scripts();
    pictureOrder();
    puts("Narrative: scene graph, conditions, dialogue, scripts and three-button reader passed");
    return 0;
}
