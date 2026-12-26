#include "followup.h"

typedef struct {
    uint32_t scene;
    uint8_t first, count;
} Script;

#include "followup_data.h"

_Static_assert(sizeof(book) / sizeof(*book) == FOLLOWUP_SECTIONS, "Missing STORY_1 section");

const NarrativeText *followupSection(unsigned i)
{
    if (i >= FOLLOWUP_SECTIONS) return 0;
    return book[i].text ? &book[i] : narrativeText(book[i].key);
}

const NarrativeText *followupText(const char *key)
{
    if (!key) return 0;
    for (unsigned i = 0; i < FOLLOWUP_SECTIONS; ++i)
    {
        const char *a = key, *b = book[i].key;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return followupSection(i);
    }
    return 0;
}

// campaignScene, campaignSouth and campaignFinal own the mutations and clock.
// Forward only the intervening story.c presentation calls to the UI.
static int show(const FollowupView *view, NarrativeKind kind, const NarrativeText *text, uint32_t value)
{
    NarrativeEvent event = {kind, text, value, 0};
    int result = view && view->sink ? view->sink(view->context, &event) : narrativePanel(0, &event);
    if (result < 0) return FOLLOWUP_CANCEL;
    if (kind != NARRATIVE_CHOICE) return 0;
    return result < text->choices ? result : FOLLOWUP_CANCEL;
}

static int speak(const FollowupView *view, const NarrativeText *text)
{
    if (!text) return FOLLOWUP_CANCEL;
    return show(view, text->choices ? NARRATIVE_CHOICE : NARRATIVE_SAY, text, 0);
}

int followupRead(const char *key)
{
    return speak(0, followupText(key));
}

static int still(const FollowupView *view, unsigned picture, int16_t ticks)
{
    if (!ticks || !view || !view->sink) return 0;
    NarrativeEvent event = {NARRATIVE_PICTURE, 0, picture, ticks};
    return view->sink(view->context, &event);
}

static int sequence(const FollowupView *view, const uint8_t *ids, unsigned count, unsigned minute)
{
    static const uint8_t pictures[FOLLOWUP_SECTIONS] = {
        [F_ST_13_OLD_0] = 165,
        [F_ST_19_OLD_0] = 152, [F_ST_25_PATE_0] = 168
    };
    for (unsigned i = 0; i < count; ++i)
    {
        uint8_t pic = pictures[ids[i]];
        if (pic && show(view, NARRATIVE_PICTURE, 0, pic) < 0) return FOLLOWUP_CANCEL;
        if (speak(view, followupSection(ids[i])) < 0) return FOLLOWUP_CANCEL;
        // tcAsTimeGoesBy waits ten ticks per minute, including midnight
        // rollover. The earlier 187 minutes precede the morning narration.
        int result = 0;
        switch (ids[i])
        {
            case F_MORNING_MATT_0: result = still(view, 212, 10*((1440+546-187-minute)%1440)); break;
            case F_ST1_OLD_0: result = still(view, 212, 10*((1440+517-minute)%1440)); break;
            case F_ST_8_OLD_0: result = still(view, 212, 10*(1440+424-1220)); break;
            case F_ST_3_OLD_0: result = still(view, 157, 180); break;
            case F_ST_11_OLD_0: result = show(view, NARRATIVE_PICTURE, 0, 141); break;
            case F_ST_13_OLD_0: result = show(view, NARRATIVE_PICTURE, 0, 158); break;
            case F_ST_17_OLD_0: result = still(view, 176, 150+200+260); break;
            case F_ST_19_OLD_0: result = still(view, 164, -1); break;
        }
        if (result < 0) return FOLLOWUP_CANCEL;
    }
    return 0;
}

// Short, conditional groups of speech with immediate cancellation. All cue
// constants are generated from the source keys; no second set of ROM strings.
#define LINES(...) do { \
    static const uint8_t ids[] = {__VA_ARGS__}; \
    if (sequence(view, ids, sizeof(ids), c->minute) < 0) return FOLLOWUP_CANCEL; \
} while (0)

static int birthday(const Campaign *c, const FollowupView *view)
{
    if (show(view, NARRATIVE_PICTURE, 0, 172) < 0) return FOLLOWUP_CANCEL;
    uint8_t indices[MARKET_PEOPLE - 1];
    unsigned count = campaignAcquaintances(c, indices);
    for (unsigned i = 0; i < count; ++i)
    {
        uint16_t id = MARKET_MATT + indices[i];
        if (id == 9846 || id == 9805 || id == 9822 || id == 9823 || id == 9847) continue;
        if (!campaignResident(c, id)) continue;
        if (view && view->draw10 && view->draw10(view->context) >= 7) continue;
        const MarketPerson *p = marketPerson(id);
        NarrativeText greeting = book[F_ST_11_ALL_0];
        greeting.speaker = p->name;
        greeting.portrait = p->picture;
        if (show(view, NARRATIVE_SAY, &greeting, id) < 0) return FOLLOWUP_CANCEL;
    }
    LINES(F_ST_11_OLD_0);
    return 0;
}

int followupPlay(const Campaign *c, uint32_t scene, const FollowupView *view)
{
    if (!c) return FOLLOWUP_UNHANDLED;
    if (scene == 43515904UL) scene = 37748736UL; // both missed dates use the same letter
    for (unsigned i = 0; i < sizeof(scripts) / sizeof(*scripts); ++i)
        if (scripts[i].scene == scene)
            return sequence(view, cues + scripts[i].first, scripts[i].count, c->minute);
    switch (scene)
    {
        case 29360128UL: // ninth job, before campaignScene snapshots the suitcase
            if (c->loot[CAMPAIGN_CASE - MARKET_LOOT])
                LINES(F_ST_15_OLD_0);
            else
                LINES(F_ST_15_OLD_NOT_0, F_ST_15_MATT_NOT_0, F_ST_15_OLD_NOT_1);
            if (still(view, 174, 150) < 0) return FOLLOWUP_CANCEL;
            LINES(F_ST_15_OLD_1, F_ST_15_ALLEN_0);
            return 0;
        case 36175872UL: // dinner
            LINES(F_ST_4_OLD_0);
            if (show(view, NARRATIVE_VISIT, 0, 62) < 0) return FOLLOWUP_CANCEL;
            LINES(F_ST_4_OLD_1, F_ST_4_OLD_2);
            return 0;
        case 36962304UL: // disguised at the police station
            if (!c->present) return 0;
            LINES(F_ST_7_OLD_0);
            return show(view, NARRATIVE_PRESENT, 0, CAMPAIGN_TOWER);
        case 38010880UL:
            if (speak(view, narrativeText("A_CALL_FOR_YOU")) < 0) return FOLLOWUP_CANCEL;
            LINES(F_ST_10_SABIEN);
            return 0;
        case 38797312UL: return birthday(c, view);
        case 40632320UL: // confession
        {
            LINES(F_ST_18_OLD_0, F_ST_18_SABIEN_0, F_ST_18_OLD_1, F_ST_18_SABIEN_1);
            int choice = speak(view, &book[F_ST_18_MATT_0]);
            if (choice == 1) LINES(F_ST_19_OLD_0);
            return choice;
        }
        default: return FOLLOWUP_UNHANDLED;
    }
}

int followupSouth(const Campaign *c, unsigned bits, const FollowupView *view)
{
    if (!c || bits > 15) return FOLLOWUP_UNHANDLED;
    if (bits & 1) LINES(F_ST_21_OLD);
    if (bits & 2)
    {
        if (speak(view, &book[c->inLove ? F_ST_22_MATT : F_ST_22O_MATT]) < 0) return FOLLOWUP_CANCEL;
    }
    if (bits & 4)
    {
        if (speak(view, &book[c->inLove ? F_ST_23_MATT : F_ST_23O_MATT]) < 0) return FOLLOWUP_CANCEL;
    }
    if (bits & 8)
    {
        LINES(F_ST_24_OLD_0, F_ST_24_BRIGGS_0, F_ST_24_MATT_0, F_ST_24_BRIGGS_1,
              F_ST_24_MATT_1, F_ST_24_BRIGGS_2);
        if (c->inLove) LINES(F_ST_24_MATT_2, F_ST_24_BRIGGS_3);
        LINES(F_ST_24_OLD_1, F_ST_24_MATT_3, F_ST_24_OLD_2);
        return speak(view, &book[c->inLove ? F_ST_24_OLD_3 : F_ST_24O_OLD_3]);
    }
    return 0;
}

int followupTower(const Campaign *c, const FollowupView *view)
{
    if (!c || c->phase != CAMPAIGN_LAST_JOB) return FOLLOWUP_UNHANDLED;
    if (speak(view, &book[c->jewels ? F_ST_25_OLD_0 : F_ST_25O_OLD_0]) < 0) return FOLLOWUP_CANCEL;
    LINES(F_ST_25_PATE_0, F_ST_25_OLD_1, F_ST_25_BRIGGS_0, F_ST_25_MATT_0, F_ST_25_OLD_2);
    if (show(view, NARRATIVE_VISIT, 0, 25) < 0) return FOLLOWUP_CANCEL;
    LINES(F_ST_26_OLD_0, F_ST_26_PATE_0, F_KEN_PLAN, F_ST_26_OLD_1);
    return 0;
}

int followupEnding(const Campaign *c, int starford, const FollowupView *view)
{
    if (!c) return FOLLOWUP_UNHANDLED;
    switch (c->ending)
    {
        case CAMPAIGN_PRISON:
            if (starford) LINES(F_ST_28_OLD_1);
            if (show(view, NARRATIVE_VISIT, 0, 7) < 0) return FOLLOWUP_CANCEL;
            if (show(view, NARRATIVE_PICTURE, 0, 169) < 0) return FOLLOWUP_CANCEL;
            LINES(F_THE_END_PRISON);
            break;
        case CAMPAIGN_DEADLOCK:
            LINES(F_DEADLOCK);
            break;
        case CAMPAIGN_WITH_SABIEN:
            LINES(F_ST_27_OLD_0, F_ST_29_OLD_0);
            return 0;
        case CAMPAIGN_ALONE:
            LINES(F_ST_28_OLD_0, F_ST_29_OLD_0);
            return 0;
        default: return FOLLOWUP_UNHANDLED;
    }
    if (show(view, NARRATIVE_VISIT, 0, 60) < 0) return FOLLOWUP_CANCEL;
    return speak(view, &book[F_THE_END_MONASTERY]);
}
