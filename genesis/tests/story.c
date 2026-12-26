// Compare the cartridge event streams with desktop/e1.tsv. The scene UI,
// footsteps, clocks and checkpoint resumes are exercised by chapters.c.
#include "followup.h"
#include "password.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    (void)x; (void)y; (void)s; (void)color;
    assert(0);
}

static unsigned reply, guest;
static const char *mode;
static int show(void *context, const NarrativeEvent *e)
{
    (void)context;
    if (!e->text) return 0;
    const NarrativeText *t = e->text;
    const char *key = t->key;
    if (!strcmp(key, "PRISON_MONASTERY"))
    {
        key = "THE_END_MONASTERY";
        assert(!strcmp(t->text, followupText(key)->text));
    }
    if (!strcmp(key, "ST_15_ALLEN_0")) assert(!strcmp(t->speaker, "Margret Allen"));
    if (e->value) printf("%s guest %u\n", mode, (unsigned)e->value);
    int later = !strncmp(key, "ST_", 3) || !strcmp(key, "KEN_PLAN") || !strcmp(key, "DEADLOCK") ||
                !strcmp(key, "THE_END_PRISON") ||
                (!strcmp(key, "THE_END_MONASTERY") && t != narrativeText(key));
    printf("%s say %u %s %d\n", mode, t->portrait, key, later);
    return e->kind == NARRATIVE_CHOICE ? (int)reply : 0;
}

static uint8_t draw(void *context)
{
    (void)context;
    static const uint8_t rolls[] = {6, 7, 0, 9, 1};
    assert(guest < sizeof rolls);
    return rolls[guest++];
}

static const FollowupView view = {show, 0, draw};
static void journey(int love, int family, int success)
{
    Campaign c;
    campaignInit(&c);
    c.inLove = love;
    reply = family;
    if (love) campaignRetain(&c, CAMPAIGN_CASE, 1);
    assert(!followupPlay(&c, 29360128, &view));
    assert(!followupPlay(&c, 44302336, &view));
    if (love) assert(!followupPlay(&c, 40370176, &view));
    assert(!followupPlay(&c, 40108032, &view));
    if (love) assert(followupPlay(&c, 40632320, &view) == family);
    if (family) return;
    assert(!followupPlay(&c, love ? 44040192 : 41418752, &view));
    c.phase = CAMPAIGN_SOUTH;
    c.day = 713518;
    campaignEnterSouth(&c, 0, 0);
    for (unsigned i = 0; i < 12; ++i) assert(!followupSouth(&c, campaignSouth(&c, 180), &view));
    if (love) campaignRetain(&c, CAMPAIGN_CROWN, 850000);
    assert(campaignFinal(&c, CAMPAIGN_TOWER, POLICE_ESCAPED, 0));
    assert(!followupTower(&c, &view));
    assert(campaignFinal(&c, CAMPAIGN_STARFORD, POLICE_ESCAPED, success));
    assert(!followupEnding(&c, 1, &view));
}

static void special(void)
{
    Campaign c;
    campaignInit(&c);
    assert(!followupPlay(&c, 36962304, &view));
    c.present = 1;
    assert(!followupPlay(&c, 36962304, &view));
    const unsigned ids[] = {9844, 9824, 9822, 9825, 9814, 9840, 9846, 9805, 9823, 9847};
    for (unsigned i = 0; i < sizeof ids / sizeof *ids; ++i)
    {
        campaignKnow(&c, ids[i]);
        unsigned index = ids[i] - MARKET_MATT;
        c.residents[index / 8] |= 1u << (index % 8);
    }
    campaignKnow(&c, 9824); // repeat contact does not move Mary
    char code[PASSWORD_MAX + 1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    assert(!followupPlay(&c, 38797312, &view) && guest == 5);
    reply = 0;
    assert(narrativePlay(30932992, 0, show, 0));
    assert(narrativePlay(31195136, 0, show, 0) == NARRATIVE_NEW_GAME);
    reply = 1;
    assert(narrativePlay(31195136, 0, show, 0) == londonSceneId(7));
    assert(narrativePlay(30932992, &(NarrativeFacts){.identityCard=1}, show, 0) == londonSceneId(3));
    assert(narrativePlay(31195136, &(NarrativeFacts){.identityCard=1}, show, 0) == londonSceneId(7));
    assert(narrativePlay(25165824, 0, show, 0) == londonSceneId(0));
    reply = 0;
    assert(narrativePlay(25165824, 0, show, 0) == NARRATIVE_NEW_GAME);
    c.ending = CAMPAIGN_DEADLOCK;
    assert(!followupEnding(&c, 0, &view));
}

// Synthetic hotel entry for story_ui.py. Limit taxi stops and mark unrelated
// interrupts seen. Keep all normal departures, arrivals and attendance rolls.
static void hotel(void)
{
    Campaign c;
    assert(campaignCheckpoint(&c, 127, 0, CAMPAIGN_LONDON, 0, 1));
    c.choices.briggs = 1;
    const uint8_t prior[] = {55,60,65,66,71,72,81,82,83,84,85,87,88,89,90,91,92,95,96,97,106,113};
    for (unsigned i = 0; i < sizeof prior; ++i) c.history.count[prior[i]] = 1;
    memset(c.taxi, 0, sizeof c.taxi);
    c.taxi[0] = 5; // Watling, Holland
    c.minute = 600;
    c.present = c.downingDocument = 1;
    memset(c.met, 0, sizeof c.met);
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i) c.contacts.people[i].flags &= ~MARKET_KNOWS;
    const unsigned ids[] = {9844, 9824, 9825, 9814, 9840};
    for (unsigned i = 0; i < sizeof ids / sizeof *ids; ++i)
    {
        campaignKnow(&c, ids[i]);
        unsigned index = ids[i] - MARKET_MATT;
        c.residents[index / 8] |= 1u << (index % 8);
    }
    // After 8 departures/scene durations and 6 full + 2 partial scans:
    // [3,9,4,9,6] produces the same accept/reject pattern as the SDL probe.
    c.rng = 68;
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    puts(code);
}

// Isolate each still for stills_ui.py. Mark competing interrupts as read,
// keep only Watling and Holland taxi stops and enter with the normal pad.
static void pictures(void)
{
    const uint8_t scenes[] = {68, 84, 87, 90, 95, 79};
    const uint8_t prior[] = {55,60,65,66,71,72,81,82,83,84,85,87,88,89,90,91,92,95,96,97,98,99,100,101,106,113};
    for (unsigned i = 0; i < sizeof scenes; ++i)
    {
        unsigned scene = scenes[i];
        Campaign c;
        unsigned completed = scene == 68 ? 7 : scene == 79 ? 511 : scene == 95 ? 63 : 31;
        int pending = scene == 68 || scene == 79;
        assert(campaignCheckpoint(&c, completed, pending, CAMPAIGN_LONDON, scene == 79, 1));
        c.choices.briggs = 1;
        for (unsigned j = 0; j < sizeof prior; ++j)
            if (prior[j] != scene) c.history.count[prior[j]] = 1;
        memset(c.taxi, 0, sizeof c.taxi);
        c.taxi[0] = 5;
        c.minute = 100;
        c.rng = 68;
        char code[PASSWORD_MAX+1];
        assert(passwordEncode(&c, code) && passwordDecode(code, &c));
        printf("%u %s\n", scene, code);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--pictures")) { pictures(); return 0; }
    if (argc == 2 && !strcmp(argv[1], "--hotel")) { hotel(); return 0; }
    mode = "solo"; journey(0, 0, 1);
    mode = "love"; journey(1, 0, 1);
    mode = "family"; journey(1, 1, 1);
    mode = "fail"; journey(1, 0, 0);
    mode = "special"; special();
}
