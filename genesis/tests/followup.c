#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "followup.h"
#include "panel.h"

static unsigned frame, buttons;
extern unsigned short shownPortrait;
void panelClear(void) { shownPortrait = 0; }
void panelShow(void) { }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) assert(*p >= 32 && *p <= 129);
}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    assert(++frame < 100);
    return frame == 1 ? buttons : frame % 2 ? PAD_A : 0;
}

static void checkBook(void)
{
    assert(!followupText(0) && !followupText("ST_14") && !followupSection(104));
    assert(followupText("THE_END_PRISON") == narrativeText("THE_END_PRISON"));
    assert(strcmp(followupText("THE_END_MONASTERY")->text, narrativeText("THE_END_MONASTERY")->text));
    assert(strcmp(followupText("DEADLOCK")->text, narrativeText("DEADLOCK")->text));
    for (unsigned i = 0; i < FOLLOWUP_SECTIONS; ++i)
    {
        const NarrativeText *t = followupSection(i);
        assert(t && followupText(t->key) == t && *t->speaker && *t->text);
        frame = 0;
        assert(followupRead(t->key) == 0);
        assert(shownPortrait == t->portrait);
    }
    const NarrativeText *choice = followupText("ST_18_MATT_0");
    assert(!strcmp(narrativeResponse(choice, 0), "Das kann ich nicht."));
    buttons = PAD_DOWN;
    frame = 0;
    assert(followupRead(choice->key) == 1);
    buttons = PAD_B;
    frame = 0;
    assert(followupRead("KEN_PLAN") == FOLLOWUP_CANCEL);
}

typedef struct {
    const char *lines[24];
    int answer;
    unsigned n, cancelAt, guest, rolled, picture, pictureAt;
    uint32_t visit, present;
} Trace;

static unsigned seen[FOLLOWUP_SECTIONS];
static int collect(void *context, const NarrativeEvent *e)
{
    Trace *t = context;
    if (e->kind == NARRATIVE_PICTURE)
    {
        assert(!e->text && !t->picture);
        t->picture = e->value;
        t->pictureAt = t->n;
        return 0;
    }
    if (e->kind == NARRATIVE_VISIT) { t->visit = e->value; return 0; }
    if (e->kind == NARRATIVE_PRESENT) { t->present = e->value; return 0; }
    assert(e->kind == NARRATIVE_SAY || e->kind == NARRATIVE_CHOICE);
    assert(e->text && t->n < 24);
    t->lines[t->n++] = e->text->key;
    for (unsigned i = 0; i < FOLLOWUP_SECTIONS; ++i)
        if (!strcmp(followupSection(i)->key, e->text->key)) ++seen[i];
    if (e->value)
    {
        t->guest = e->value;
        assert(!strcmp(marketPerson(t->guest)->name, e->text->speaker));
        assert(marketPerson(t->guest)->picture == e->text->portrait);
    }
    if (t->n == t->cancelAt) return -1;
    return e->kind == NARRATIVE_CHOICE ? t->answer : 0;
}

static uint8_t draw(void *context)
{
    Trace *t = context;
    return t->rolled++ == 0 ? 6 : 7;
}

static void checkScenes(void)
{
    Campaign c;
    campaignInit(&c);
    Trace t;
    FollowupView view = {collect, &t, draw};
    unsigned count = 0;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
    {
        t = (Trace){0};
        int answer = followupPlay(&c, narrativeScenes[i].id, &view);
        if (answer == FOLLOWUP_UNHANDLED) continue;
        assert(!answer && narrativeScenes[i].location == -1);
        ++count;
    }
    assert(count == 28);
    t = (Trace){0};
    assert(!followupPlay(&c, 35913728, &view) && t.n == 2);
    assert(t.picture == 157 && t.pictureAt == 1 && !strcmp(t.lines[1], "ST_3_OLD_0"));
    t = (Trace){0};
    assert(!followupPlay(&c, 39059456, &view) && t.n == 1);
    assert(t.picture == 165 && !t.pictureAt && !strcmp(t.lines[0], "ST_13_OLD_0"));
    t = (Trace){0};
    assert(!followupPlay(&c, 38010880, &view) && t.n == 2);
    assert(!strcmp(t.lines[0], "A_CALL_FOR_YOU") && !strcmp(t.lines[1], "ST_10_SABIEN"));
    t = (Trace){.cancelAt = 3};
    assert(followupPlay(&c, 35127296, &view) == FOLLOWUP_CANCEL && t.n == 3);
    t = (Trace){0};
    c.present = 1;
    assert(!followupPlay(&c, 36962304, &view) && t.present == CAMPAIGN_TOWER);
    t = (Trace){0};
    c.loot[CAMPAIGN_CASE - MARKET_LOOT] = 1;
    assert(!followupPlay(&c, 29360128, &view) && !strcmp(t.lines[0], "ST_15_OLD_0"));
    t = (Trace){0};
    memset(&c.contacts, 0, sizeof(c.contacts));
    c.contacts.people[9822 - MARKET_MATT].flags = MARKET_KNOWS; // Gludo excluded
    c.contacts.people[9824 - MARKET_MATT].flags = MARKET_KNOWS;
    c.contacts.people[9825 - MARKET_MATT].flags = MARKET_KNOWS;
    assert(!followupPlay(&c, 38797312, &view));
    assert(t.guest == 9824 && t.rolled == 2 && t.n == 2);
    assert(!strcmp(t.lines[1], "ST_11_OLD_0"));

    for (int answer = 0; answer <= 2; ++answer)
    {
        campaignInit(&c);
        narrativeRecord(&c.history, 40108032); // explosion enables confession
        t = (Trace){.answer = answer};
        int choice = followupPlay(&c, 40632320, &view);
        assert(!c.ending && !narrativeCount(&c.history, 40632320));
        assert(t.picture == (answer == 1 ? 152 : 0));
        if (answer == 1) assert(t.pictureAt == 5 && !strcmp(t.lines[5], "ST_19_OLD_0"));
        if (answer == 2) { assert(choice == FOLLOWUP_CANCEL); continue; }
        assert(choice == answer && t.n == 5u + answer);
        assert(campaignScene(&c, 40632320, 62, choice) == (answer ? LONDON_NONE : 63));
        assert(c.ending == (answer ? CAMPAIGN_FAMILY : CAMPAIGN_PLAYING));
    }
}

static void checkFinal(void)
{
    Campaign c;
    Trace t;
    FollowupView view = {collect, &t, 0};
    for (unsigned love = 0; love < 2; ++love)
    {
        campaignInit(&c);
        c.inLove = love;
        c.phase = CAMPAIGN_SOUTH;
        campaignEnterSouth(&c, 0, 0);
        t = (Trace){0};
        for (unsigned i = 0; i < 9; ++i)
            assert(!followupSouth(&c, campaignSouth(&c, 240), &view));
        assert(t.n == (love ? 15 : 13));
        assert(!strcmp(t.lines[t.n - 1], love ? "ST_24_OLD_3" : "ST_24O_OLD_3"));
        t = (Trace){0};
        c.loot[CAMPAIGN_CROWN - MARKET_LOOT] = love;
        assert(campaignFinal(&c, CAMPAIGN_TOWER, POLICE_ESCAPED, 0));
        assert(!followupTower(&c, &view) && t.n == 10 && t.visit == 25);
        assert(t.picture == 168 && t.pictureAt == 1 && !strcmp(t.lines[1], "ST_25_PATE_0"));
        assert(!strcmp(t.lines[0], love ? "ST_25_OLD_0" : "ST_25O_OLD_0"));
        assert(!strcmp(t.lines[8], "KEN_PLAN"));
        t = (Trace){0};
        assert(campaignFinal(&c, CAMPAIGN_STARFORD, POLICE_ESCAPED, 1));
        assert(!followupEnding(&c, 1, &view) && t.n == 2 && !strcmp(t.lines[1], "ST_29_OLD_0"));
    }
    c.ending = CAMPAIGN_PRISON;
    t = (Trace){0};
    assert(!followupEnding(&c, 1, &view) && t.n == 3 && t.visit == 60);
    assert(!strcmp(t.lines[0], "ST_28_OLD_1") && !strcmp(t.lines[1], "THE_END_PRISON"));
    c.ending = CAMPAIGN_DEADLOCK;
    t = (Trace){0};
    assert(!followupEnding(&c, 0, &view) && t.n == 2 && !strcmp(t.lines[0], "DEADLOCK"));
    for (unsigned i = 0; i < FOLLOWUP_SECTIONS; ++i)
        assert(!!seen[i] == !!strcmp(followupSection(i)->key, "ST_12_AGENT"));
}

int main(void)
{
    checkBook();
    checkScenes();
    checkFinal();
    puts("Followup: 104 sections, 28 interrupts, Southampton, Tower and endings passed");
    return 0;
}
