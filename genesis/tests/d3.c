// Compare the cartridge implementation to desktop/d3.tsv. Include the
// production translation unit to probe all relations without a ROM test API.
#include "../src/job.c"
#include "mission.h"
#include "password.h"
#include "panel.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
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

static Job j;
static Mission m;
static Campaign c;
static PoliceReport report;
static struct { char name[16], key[16]; int v[16]; } rows[600];
static int lines, pairs, hazards, tools, states;

static void readTrace(void)
{
    FILE *f = fopen("genesis/tests/desktop/d3.tsv", "r");
    char line[256];
    assert(f);
    while (fgets(line, sizeof line, f))
    {
        assert(lines < 600);
        char *name = strtok(line, "\t"), *key = strtok(NULL, "\t");
        assert(name && key && strlen(name) < 16 && strlen(key) < 16);
        strcpy(rows[lines].name, name);
        strcpy(rows[lines].key, key);
        int n = 0;
        for (char *s; (s = strtok(NULL, "\t\n")); )
        {
            assert(n < 16);
            if (!strcmp(s, "PLAYER_VERLETZUNG")) rows[lines].v[n++] = -2;
            else if (!strcmp(s, "PLAYER_UTW_EXHAUST")) rows[lines].v[n++] = -3;
            else rows[lines].v[n++] = (int)strtol(s, NULL, 10);
        }
        ++lines;
    }
    assert(feof(f) && lines == 581);
    fclose(f);
}

static void profile(const MarketPerson *p, const int *v, int reset)
{
    assert(p->health == v[1] && p->panic == (reset ? marketPerson(v[0])->panic : v[2]));
    assert(condition(p, p->health) == v[3]);
    for (int k = 0; k < 7; ++k)
        assert((p->ability[k] ? (int)p->ability[k] : -1) == v[4+k]);
}

static int draws, low, second;
static uint16_t probe(void *ctx, uint16_t limit)
{
    (void)ctx;
    ++draws;
    assert(limit);
    if (limit == 215) return low - 40;
    if (limit == 230) return 229;
    if (limit == 10) return second;
    return limit > 1;
}

static void fatigue(int action, int rest)
{
    Crew crew;
    CrewJob spec = {.tracks = j.tracks, .burglars = 1, .randomBelow = probe, .fatigue = &j.fatigue};
    assert(crewInit(&crew, &spec));
    CrewActor *a = crew.actors;
    a->exhaustion = 100;
    a->action = (CrewAction){CREW_GO, 1, CREW_RIGHT, 0};
    crewTick(&crew);
    assert(a->exhaustion == action);
    a->exhaustion = 100;
    a->elapsed = 0;
    a->action = (CrewAction){CREW_WAIT, 1, 0, 0};
    crewTick(&crew);
    assert(a->exhaustion == rest);
}

static void pair(const int *v)
{
    const MarketPerson *p = marketPerson(v[5]);
    j.plan.people[0] = p;
    j.tracks[0].combat = p->ability[6];
    const ToolUse *u = toolUse(&j, 0, v[0], v[1]);
    assert(u && u->seconds == v[2] && u->hurt == v[3] && u->noise == v[4]);
    uint8_t ability;
    j.plan.uncertainty = 0;
    assert(useTicks(&j, 0, u, &ability) == 3*v[7] && ability == v[6]);
    j.plan.uncertainty = 255;
    uint16_t saved = useTicks(&j, 0, u, NULL);
    assert(saved == 3*v[8]);
    draws = 0;
    second = 1;
    assert(liveTicks(&j, 0, u, 0) == 3*v[10] && draws == v[9]);
    assert(liveTicks(&j, 0, u, saved) == saved && draws == 2*v[9]);
    j.health[0] = p->health;
    j.fatigue.condition[0] = condition(p, p->health);
    if (u->item != GUARD)
    {
        if (v[11])
        {
            ++hazards;
            low = v[11];
            draws = 0;
            assert(!injury(&j, 0, u) && draws == 1);
            --low;
            second = 0;
            assert(!injury(&j, 0, u) && draws == 3);
            second = 1;
        }
        else low = 40;
        assert(injury(&j, 0, u) == v[11]);
    }
    assert(j.health[0] == v[12] && j.fatigue.condition[0] == v[13]);
    fatigue(v[14], v[15]);
    ++pairs;
}

static void survey(void)
{
    JobPlan plan = {.building = 509001, .tools = 0xfffffff, .randomBelow = probe};
    assert(jobInit(&j, &plan));
    int relations = 0;
    for (int i = 0; i < lines; ++i)
    {
        const char *key = rows[i].key;
        int *v = rows[i].v;
        if (!strcmp(key, "person"))
        {
            const MarketPerson *p = marketPerson(v[0]);
            profile(p, v, 0);
            for (int k = 0; k < 7; ++k) relations += !!p->ability[k];
            j.fatigue.condition[0] = condition(p, p->health);
        }
        if (!strcmp(key, "fatigue")) fatigue(v[1], v[2]);
        if (!strcmp(key, "pair")) pair(v);
        if (!strcmp(key, "tool"))
        {
            MarketPractice counts = {0};
            practice(&counts, v[0]);
            for (int k = 0; k < 7; ++k) assert(counts.uses[k] == (173+k == v[1]));
            ++tools;
        }
        if (!strcmp(key, "missing") || !strcmp(key, "cap"))
        {
            MarketPerson p = *marketPerson(v[0]);
            MarketPractice counts = {0};
            for (int n = 0; n < 65; ++n) practice(&counts, 9510);
            marketTrain(&p, &counts);
            profile(&p, v, 1);
        }
    }
    assert(pairs == 56 && hazards == 26 && tools == 28 && relations == CAMPAIGN_SKILLS);
}

// Same tracks as desktop/d3.py. Guard patrols come from patrolPlan.
#define GO(dir,n) {CREW_GO,n,CREW_##dir,0}
#define WAIT(n) {CREW_WAIT,n,0,0}
#define FORCE(id,n) {CREW_USE,n,id,9510}
static const CrewAction emma[] = {
    GO(RIGHT,19), GO(UP,4), FORCE(40029,45), GO(UP,2), GO(RIGHT,10), GO(UP,9),
    FORCE(40079,30), {CREW_TAKE,9,40079,9602}, GO(DOWN,1), GO(LEFT,10), GO(DOWN,14), GO(LEFT,19)
};
static const CrewAction pink[] = {
    GO(RIGHT,53), GO(UP,1), FORCE(100074,45), GO(RIGHT,7), GO(UP,41), FORCE(100153,24),
    {CREW_TAKE,9,100153,9608}, GO(LEFT,1), GO(DOWN,30), GO(LEFT,12), GO(DOWN,9), GO(LEFT,10), GO(DOWN,1)
};
static const CrewAction tower[] = {
    WAIT(180), WAIT(180), WAIT(90), WAIT(30), WAIT(30), WAIT(3), WAIT(3), WAIT(3),
    GO(LEFT,31), GO(UP,36), GO(RIGHT,15), GO(UP,8), GO(RIGHT,26), GO(UP,9), GO(RIGHT,1),
    {CREW_USE,87,508501,9509}
};
static uint8_t data[4][192];
static void add(int slot, CrewAction a)
{
    CrewTrack *t = &m.slots[slot];
    t->data = data[slot];
    unsigned n = crewWrite(data[slot]+t->size, sizeof data[slot]-t->size, a);
    assert(n);
    t->size += n;
}
#define SERIES(slot,list) for (unsigned n = 0; n < sizeof list / sizeof *list; ++n) add(slot, list[n])
static const char *scenario;
static int is(const char *name) { return !strcmp(scenario, name); }

static void prepare(int next)
{
    if (!next)
    {
        assert(campaignCheckpoint(&c, 0, 0, CAMPAIGN_LONDON, 0, 0));
        c.day = 712897;
        c.wallet.money = 1000;
        marketSet(&c.shop.owned, 15, 1);
        marketSet(&c.shop.owned, 9510, 1);
    }
    if (is("win") || is("loss"))
    {
        c.phase = CAMPAIGN_SOUTH;
        campaignEnterSouth(&c, 0, 0);
        for (int i = 0; i < 11; ++i) campaignSouth(&c, 210);
        assert(missionPrepare(&m, &c, campaignForced(&c)));
        m.plan.uncertainty = 255;
        m.people[2].ability[6] = 250 - is("loss");
        for (int i = 0; i < 4; ++i) if (i != 2) add(i, (CrewAction)WAIT(900));
        SERIES(2, tower);
        return;
    }
    unsigned driver = is("reset") || is("ignored") ? 9840 : is("fatigue") ? 9832 : 9802;
    uint32_t id = next ? 509004 : 509001;
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_GIVE, .value = id});
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_EXACT, .value = id, .amount = 255});
    CampaignCrew crew = {id, {9801, driver}, driver, 15, 0};
    assert(missionPrepare(&m, &c, &crew));
    if (next)
    {
        SERIES(0, pink);
        add(1, (CrewAction)GO(RIGHT,18));
    }
    else if (driver == 9840)
    {
        for (unsigned n = 0; n < sizeof emma / sizeof *emma; ++n)
        {
            add(0, emma[n]);
            if (is("ignored") && n == 2) add(0, emma[n]);
        }
        add(1, (CrewAction)WAIT(90));
    }
    else if (driver == 9832)
    {
        add(0, (CrewAction)WAIT(3));
        for (int n = 0; n < 8; ++n)
        {
            add(1, (CrewAction)GO(RIGHT,8));
            add(1, (CrewAction)GO(LEFT,8));
        }
    }
    else
    {
        int stale = is("short") || is("discount");
        CrewAction paul[] = {GO(RIGHT,9), GO(UP,4), {CREW_USE,stale ? 180 : 195,40029,9501},
                             GO(DOWN,4), GO(LEFT,9)};
        add(0, (CrewAction)WAIT(is("alone") ? 3 : 90));
        if (stale) add(1, (CrewAction)WAIT(180));
        SERIES(1, paul);
    }
}

static int active, rest, cursor, last, resolving;
static uint16_t controlled(void *ctx, uint16_t bound)
{
    (void)ctx;
    assert(bound);
    if (resolving) return bound == 2 ? 0 : bound-1;
    if (is("loss") && j.crew.ticks == 732 && bound == 2) return 1; // guard alarm
    if (bound == 15) { ++active; return !is("reset") && !is("ignored"); }
    if (bound == 4) { ++rest; return 0; }
    if (bound == 215 || bound == 230 || bound == 10 || bound == 2)
    {
        while (cursor < last && strcmp(rows[cursor].key, "draw")) ++cursor;
        assert(cursor < last);
        const int *v = rows[cursor++].v;
        assert(v[0] == (int)j.crew.ticks && v[3]-v[2] == bound && v[4] >= v[2] && v[4] < v[3]);
        return v[4]-v[2];
    }
    return bound-1;
}

static int slot(int id)
{
    for (int i = 0; i < m.plan.burglars; ++i) if (m.crew.people[i] == id) return i;
    abort();
}

static void sample(const char *key, const int *v)
{
    if (!strcmp(key, "state"))
    {
        int i = slot(v[1]);
        CrewActor *a = j.crew.actors+i;
        assert(a->ended == v[2] && (!m.plan.guards || j.crew.actors[5].guardState == v[3]));
        assert((int)a->walkTicks == v[4] && (int)a->waitTicks == v[5] && (int)a->workTicks == v[6]);
        assert(j.killSeconds[i] == v[7] && a->exhaustion == v[8] && j.fatigue.condition[i] == v[9]);
        assert(j.health[i] == v[10] && (int)j.lookout.deriTime == v[11]);
        ++states;
    }
    if (!strcmp(key, "counts"))
        for (int k = 0; k < 7; ++k) assert(j.practice[slot(v[1])].uses[k] == v[2+k]);
    if (!strcmp(key, "changes")) assert(j.crew.changes == v[1]);
    if (!strcmp(key, "duration")) assert(j.crew.actors[slot(v[1])].action.ticks == 3*v[3]);
    if (!strcmp(key, "say") && v[1] == -2) assert(j.injuries == (1 << v[2]));
    if (!strcmp(key, "say") && v[1] == -3) assert(j.fatigue.exhausted == (1 << v[2]));
}

static void options(int tick)
{
    MarketPerson p;
    assert(campaignPerson(&c, 9801, &p));
    JobPlan plan = {.building = 509001, .tools = 0xfffffff, .people = {&p}};
    assert(jobInit(&j, &plan));
    int tests = 0;
    for (int n = 0; n < lines; ++n)
        if (!strcmp(rows[n].name, "reset") && !strcmp(rows[n].key, "option") && rows[n].v[0] == tick)
        {
            int *v = rows[n].v;
            const ToolUse *u = toolUse(&j, 0, v[1], v[2]);
            assert((u ? useTicks(&j, 0, u, 0) / 3 : 0) == v[3]);
            ++tests;
        }
    assert(tests == 3);
}

static void play(const char *name, int next, int restore)
{
    scenario = name;
    prepare(next);
    if (is("reset")) options(next ? 173 : 0);
    int begin = 0;
    while (begin < lines && strcmp(rows[begin].name, name)) ++begin;
    if (next)
    {
        while (begin < lines && strcmp(rows[begin].key, "settled")) ++begin;
        while (begin < lines && strcmp(rows[begin].key, "begin")) ++begin;
    }
    last = begin;
    while (last < lines && strcmp(rows[last].key, "end")) ++last;
    assert(last < lines && !strcmp(rows[last].name, name));
    const int *end = rows[last].v;
    Campaign original = c;
    JobPlan plan = m.plan;
    plan.rng = 0;
    assert(jobInit(&j, &plan));
    while (j.crew.ticks < 950 && jobTick(&j) == CREW_RUNNING) {}
    for (int i = 0; i < plan.burglars; ++i)
    {
        assert(j.health[i] == m.people[i].health);
        for (int k = 0; k < 7; ++k) assert(!j.practice[i].uses[k]);
    }
    assert(missionFinish(&m, &c, &j, &report) == LONDON_NONE && m.ready);
    assert(!memcmp(&c, &original, sizeof c));
    assert(jobInit(&j, &m.plan)); // keep the live seed; substitute only the draw source
    assert(missionCommit(&m, &c, &j) && !missionCommit(&m, &c, &j));
    if (!campaignForced(&original)) campaignAdvance(&original, 27153);
    assert(!memcmp(&c, &original, sizeof c));
    j.plan.randomBelow = j.lookout.randomBelow = controlled;
    active = rest = resolving = 0;
    cursor = begin;
    for (int n = begin; n < last; ++n)
        if (!strcmp(rows[n].key, "begin")) profile(&m.people[slot(rows[n].v[0])], rows[n].v, 0);
    for (int t = 1; t <= end[0]; ++t)
    {
        int result = jobTick(&j);
        assert(result == (t < end[0] ? CREW_RUNNING : CREW_FINISHED));
        for (int n = begin; n < last; ++n)
            if (rows[n].v[0] == t) sample(rows[n].key, rows[n].v);
        assert(!!j.injuries == (is("injury") && t == 43));
    }
    for (int n = cursor; n < last; ++n) assert(strcmp(rows[n].key, "draw"));
    assert(active == end[1] && rest == end[2] && (int)j.lookout.deriTime == end[3] && j.crew.flags == end[4]);
    assert(j.skipped == is("ignored"));
    if (is("injury") || is("alone")) assert(!(jobState(&j, 40029) & (CREW_BUSY | CREW_UNLOCKED)));
    assert(!memcmp(&c, &original, sizeof c));
    if (!is("reset") && !is("injury")) return;
    resolving = 1;
    assert(missionFinish(&m, &c, &j, &report) == LONDON_ROOM);
    for (int n = last+1; n < lines; ++n)
    {
        const char *key = rows[n].key;
        int *v = rows[n].v;
        if (!strcmp(key, "result"))
            assert(report.escape == v[1] && report.flags == v[2] && (int)report.seconds == v[3]);
        if (!strcmp(key, "trails"))
            for (int k = 0; k < 4; ++k) assert((int)report.people[slot(v[0])].trail[k] == v[k+1]);
        if (!strcmp(key, "evidence")) profile(&m.people[slot(v[0])], v, 0);
        if (!strcmp(key, "trained"))
        {
            MarketPerson p;
            assert(campaignPerson(&c, v[0], &p) && report.people[slot(v[0])].panic == v[2]);
            profile(&p, v, 1);
        }
        if (!strcmp(key, "settled"))
        {
            assert(report.caught == v[1] && c.share == v[2]);
            break;
        }
    }
    original = c;
    assert(missionFinish(&m, &c, &j, &report) == LONDON_NONE && !memcmp(&c, &original, sizeof c));
    char code[PASSWORD_MAX+1], again[PASSWORD_MAX+1];
    unsigned size = passwordEncode(&c, code);
    assert(size && (strchr(passwordAlphabet, code[0])-passwordAlphabet)/2 == 6);
    if (restore)
    {
        memset(&c, 0xa5, sizeof c);
        assert(passwordDecode(code, &c) && passwordEncode(&c, again) == size && !strcmp(code, again));
        assert(!memcmp(c.skills, original.skills, sizeof c.skills) && original.rng == c.rng);
        assert(!memcmp(c.recognition, original.recognition, sizeof c.recognition));
        assert(!memcmp(c.carStrike, original.carStrike, sizeof c.carStrike));
    }
    if (is("reset")) options(end[0]);
    if (!next)
    {
        assert(campaignScene(&c, NARRATIVE_FIRST_JOB, LONDON_ROOM, 0) == LONDON_ROOM);
        if (is("injury"))
        {
            prepare(1);
            assert(m.people[1].health == 210 && m.people[1].panic == 160 && m.people[1].ability[6] == 61);
            assert(jobInit(&j, &m.plan) && j.tracks[1].combat == 61 && !j.practice[1].uses[6]);
        }
    }
}

// Paul works and then rests. Justin changes slots on rehire. The second
// settlement uses an empty track for each participant to isolate passive gains.
static void rehire(void)
{
    scenario = "miss";
    prepare(0);
    assert(jobInit(&j, &m.plan));
    assert(missionCommit(&m, &c, &j));
    j.plan.randomBelow = j.lookout.randomBelow = probe;
    low = 254;
    second = 0;
    while (jobTick(&j) == CREW_RUNNING) assert(j.crew.ticks < 225);
    assert(j.practice[1].uses[6] == 1 && !j.practice[0].uses[6]);
    resolving = 1;
    j.plan.randomBelow = controlled;
    assert(missionFinish(&m, &c, &j, &report) == LONDON_ROOM);
    assert(campaignScene(&c, NARRATIVE_FIRST_JOB, LONDON_ROOM, 0) == LONDON_ROOM);
    assert(campaignInvestigate(&c, 509004, 255, 0));
    uint16_t car = MARKET_CAR;
    while (marketCar(car) && marketCar(car)->seats < 3) ++car;
    assert(marketCar(car));
    marketSet(&c.shop.owned, car, 1);
    CampaignCrew crew = {509004, {9801,9802,9840}, 9840, car, 0};
    assert(missionPrepare(&m, &c, &crew));
    assert(m.people[1].ability[6] == 61 && m.people[2].ability[0] == 110);
    assert(jobInit(&j, &m.plan) && missionCommit(&m, &c, &j));
    assert(jobTick(&j) == CREW_FINISHED);
    j.plan.randomBelow = controlled;
    assert(missionFinish(&m, &c, &j, &report) == LONDON_ROOM);
    assert(campaignScene(&c, campaignPending(&c), LONDON_ROOM, 0) == LONDON_ROOM);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code));
    campaignInit(&c);
    assert(passwordDecode(code, &c));
    MarketPerson p;
    assert(campaignPerson(&c, 9802, &p) && p.ability[6] == 71 && p.ability[0] == 193);
    assert(campaignPerson(&c, 9803, &p) && p.ability[6] == 250); // absent both times
    assert(campaignPerson(&c, 9840, &p) && p.ability[0] == 121);
    assert(campaignInvestigate(&c, 509006, 255, 0));
    crew = (CampaignCrew){509006, {9801,9840}, 9840, 15, 0};
    assert(missionPrepare(&m, &c, &crew) && m.people[1].ability[0] == 121);
}

int main(void)
{
    readTrace();
    survey();
    const char *cases[] = {"injury","alone","miss","clamp","short","discount","ignored","fatigue","win","loss"};
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) play(cases[i], 0, 1);
    char uninterrupted[PASSWORD_MAX+1], restored[PASSWORD_MAX+1];
    play("reset", 0, 0);
    play("reset", 1, 0);
    assert(passwordEncode(&c, uninterrupted));
    play("reset", 0, 1);
    play("reset", 1, 1);
    assert(passwordEncode(&c, restored) && !strcmp(uninterrupted, restored));
    rehire();
    printf("D-3 SDL: %d pairs, %d injuries, %d tools, %d state samples; two-job restore identical\n",
           pairs, hazards, tools, states);
}
