// D-7: one SDL database, two real player runs and their investigations.
// Only this translation unit redirects user input, timing and draws.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "scenes/evidence.h"
#undef NDEBUG
#include <assert.h>

static uint32_t probe(void);
#define Menu(...) 0
#define PlayStory() probe()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// Skip wall-clock waits between palette steps on the dummy video driver.
#define inpWaitFor(mask) ((void)0)
#include "gfx/gfx.c"
#undef inpWaitFor

static unsigned jobNo, menuCount, vehicle;
static struct Inquiry
{
    unsigned active, speedDraws, checks, effectiveStrike, minutes;
    unsigned hours, carHours, caught, confessed, traitor;
    uint32_t state;
} inquiry;
static const char *variant;
static const uint32_t matt = Person_Matt_Stuvysunt, justin = Person_Justin_White;
#define MODE(name) (!strcmp(variant, name))
#define SECOND(name) (jobNo == 2 && MODE(name))
#define LOG(...) do { printf("D7 %u ", jobNo); printf(__VA_ARGS__); puts(""); } while (0)
#define HUMAN(id) ((Person)dbGetObject(id))
#define DRIVER HUMAN(justin)
#define PLAYER ((Player)dbGetObject(Player_Player_1))
#define CAR ((Car)dbGetObject(Organisation.CarID))

// Keep the SDL bounds and modulo. Script the police phase separately to
// isolate player, evidence and resident draws and test specific outcomes.
static unsigned sample(unsigned lo, unsigned hi)
{
    assert(lo < hi);
    if (!inquiry.active) return rand();
    inquiry.state = inquiry.state * 1664525u + 1013904223u;
    unsigned value = lo + ((inquiry.state >> 8) % (hi - lo));
    if (hi == 220 && (lo == 10 || lo == 20))
    {
        int positive = SECOND("seized") || SECOND("deadlock") ||
                       ((SECOND("missed") || SECOND("lowMiss")) && !inquiry.checks);
        value = positive ? lo : hi - 1;
        if (SECOND("history") || SECOND("forgotten")) value = 40;
        if (SECOND("tie")) value = 56;
    }
    if (lo == 200 && hi == 255 && (SECOND("r240") || SECOND("r241"))) value = 240;
    if (lo == 200 && hi == 255 && SECOND("lowMiss") && inquiry.checks == 2) value = 200;
    if (lo == 0 && hi == 255 && SECOND("traitor")) value = 0;
    if (lo == 100 && hi == 255) value = SECOND("fled") ? lo : hi - 1;
    if (lo == 0 && hi == 180) value = SECOND("silent") || SECOND("maxconfess") ? hi - 1 : lo;
    if (lo == 0 && hi == 10 && SECOND("patrol")) value = inquiry.speedDraws++ ? 0 : 9;
    if (lo == 0 && hi == 10 && (SECOND("fast") || SECOND("jaguar") || SECOND("cadillac")))
        value = inquiry.speedDraws++ ? 9 : 0;
    if (MODE("natural")) value = lo + rand() % (hi - lo);
    // At most one suspect is wanted on these routes.
    if (lo == 4 && hi == 7)
    {
        assert(!inquiry.hours);
        inquiry.hours = value;
    }
    if (lo == 2 && hi == 5) inquiry.carHours = value;
    LOG("draw %u %u %u", lo, hi, value);
    return value - lo;
}
#define rand() sample(l_limit, u_limit)
#include "random/random.c"
#undef rand

static ubyte answer(LIST *list)
{
    unsigned n = GetNrOfNodes(list);
    assert(n);
    if (NODE_NAME(LIST_HEAD(list))[0] != '*') return 0;
    assert(jobNo == 1 && n == 2 && !menuCount);
    ++menuCount;
    unsigned reply = MODE("sailor0") ? 0 : 1;
    LOG("sailor %u", reply);
    return reply;
}
#define Bubble(list,...) answer(list)
#include "dialog/dialog.c"
#undef Bubble

static ubyte say(const char *caller, uint32_t src, ubyte active, uword portrait, char *key)
{
    LOG("say %s", key);
    if (!strcmp(key, "ER_GESTEHT")) inquiry.confessed = 1;
    // The only possible informant in this two-person crew is Justin.
    if (!strcmp(caller, "tcATraitor")) inquiry.traitor = justin;
    return Say(src, active, portrait, key);
}

// Read the private TeamMood used in tcGetTrail.
#include "data/dataappl.c"

// For the paired review cases, use the actual German Present loop, scroll to
// the bottom and back, and choose opposite mouse buttons. No state is mocked.
static unsigned scrollSheet(LIST *items, unsigned top);
#define inpWaitFor(...) scrollSheet(presentationData, firstVis)
#include "present/present.c"
#undef inpWaitFor

static unsigned scrollSheet(LIST *items, unsigned top)
{
    static unsigned step;
    unsigned n = GetNrOfNodes(items);
    assert(n == 9);
    if (!step)
    {
        Evidence e = dbGetObject(Evidence_Evidence_1);
        unsigned bars[] = {e->Recognition, e->WalkTrail, e->WaitTrail, e->WorkTrail,
                           e->KillTrail, e->CallTrail, e->FotoTrail, e->PaperTrail};
        for (unsigned i = 1; i < n; ++i)
        {
            struct presentationInfo *item = (struct presentationInfo *)GetNthNode(items, i);
            assert(item->presentHow == PRESENT_AS_BAR && item->extendedNr == bars[i - 1]);
        }
    }
    unsigned bottom = n - NRBLINES;
    assert(top == (step < bottom ? step : 2 * bottom - step));
    if (step++ < bottom) return INP_DOWN;
    if (top) return INP_UP;
    step = 0;
    return MODE("dismiss") ? INP_RBUTTONP : INP_LBUTTONP;
}

static void recordTrails(uint32_t id, const int32_t *t)
{
    LOG("trail %u %d %d %d %d %d %d %d", id, t[0], t[1], t[2], t[3], t[4], t[5], t[6]);
    tcPersonLearns(id);
}

static void advance(unsigned minutes)
{
    inquiry.minutes += minutes;
    LOG("clock %u", minutes);
    AddVTime(minutes);
}

static int recognized(Car c, int time)
{
    int result = tcIsCarRecognised(c, time);
    // The original returns only a boolean. Recreate its intermediate
    // strike using the same SDL helpers for comparison with the report.
    int base = tcGetCarStrike(c);
    inquiry.effectiveStrike = CalcValue(base, 0, 255, 127 + CalcValue(time / 8, 0, 127, 0, 0), 100);
    ++inquiry.checks;
    LOG("check %d %d", time, result);
    return result;
}

#define Say(...) say(__func__, __VA_ARGS__)
#define Bubble(list,...) answer(list)
#define inpDelay(ticks) ((void)0)
#define tcPersonLearns(id) recordTrails(id, MyEvidence[i])
#define Present(id, key, init) do { \
    LOG("sheet %u %u %u", evidence->pers, evidenceNr, evidence->Recognition); \
    if (MODE("normal") || MODE("dismiss") || MODE("all")) { \
        unsigned value = Present(id, key, init); \
        assert(value == (MODE("dismiss") ? GET_OUT : 1)); \
    } \
} while (0)
#define AddVTime(minutes) advance(minutes)
#define tcIsCarRecognised(c, t) recognized(c, t)
// The sound cue occurs immediately before the chase loop. SDL's quiet
// head start uses signed overflow; only compare it when police are moving.
#define sndPlayFX(fx) LOG("chase %d %d %d %d", unrealSpeed, policeSpeed[wayType], \
                          !!Search.TimeOfAlarm, Search.TimeOfAlarm ? i : 0)
#include "scenes/evidence.c"
#undef sndPlayFX
#undef tcIsCarRecognised
#undef AddVTime
#undef Present
#undef tcPersonLearns
#define tcStartEvidence() (inquiry.caught = tcStartEvidence())
#include "scenes/done.c"
#undef tcStartEvidence
#include "story/story.c"
#include "gameplay/gp_app.c"
#undef inpDelay
#undef Bubble
#undef Say

static int32_t leave(uint32_t bits)
{
    inquiry.active = 1;
    int32_t seconds = tcEscapeFromBuilding(bits);
    LOG("escape %u %u %d", Search.TimeOfBurglary, bits, seconds);
    return seconds;
}

static uint32_t playerDraw(uint32_t a, uint32_t b, uint32_t tick)
{
    uint32_t v = CalcRandomNr(a, b);
    if (!a && b >= 4200 && tick >= 90 && tick <= 99 &&
        (SECOND("patrol") || SECOND("fast") || SECOND("surrounded") || SECOND("jaguar") || SECOND("cadillac")))
    {
        LOG("patrol %u", tick);
        return 0;
    }
    return v;
}

static ubyte replay(unsigned mask);
#define plOpen(id, mode, file) (*(file) = dskOpen(jobNo == 1 ? "one.pln" : "two.pln", "r", 0), PLANING_OPEN_OK)
#define Menu(menu, bits, ...) replay(bits)
#define plSay(message, person) LOG("message %u %s", PD.timer, message)
#define tcEscapeFromBuilding(bits) leave(bits)
#define CalcRandomNr(a, b) playerDraw(a, b, PD.timer)
#include "planing/player.c"
#undef CalcRandomNr
#undef tcEscapeFromBuilding
#undef plSay
#undef Menu
#undef plOpen

static ubyte replay(unsigned mask)
{
    while (!PD.ende)
    {
        assert(PD.timer < 5000);
        plPlayerAction();
        if ((SECOND("flight") && PD.timer == 105) ||
            (jobNo == 1 && (MODE("history") || MODE("forgotten")) && PD.timer == 214))
        {
            assert(mask & BIT(PLANING_PLAYER_ESCAPE));
            LOG("flight %u", PD.timer);
            return PLANING_PLAYER_ESCAPE;
        }
    }
    return GET_OUT;
}

// Synthetic evidence inputs for branches the kiosk and grocery floors lack.
// The current plan has already been played and the escape resolved.
static void addEvidence(Building b)
{
    if (SECOND("confessed") || SECOND("silent") || SECOND("fled") || SECOND("matt") ||
        SECOND("maxconfess") || SECOND("mask") || SECOND("all") || SECOND("r240") || SECOND("r241"))
    {
        Search.SpotTouchCount[SECOND("matt") ? 0 : 1] = 1;
        if (SECOND("mask")) hasSet(matt, Tool_Maske);
    }
    if (SECOND("r240") || SECOND("r241"))
    {
        Search.WaitTime[1] = 0;
        Search.CallCount = 5;
        b->RadioGuarding = SECOND("r240") ? 150 : 153;
    }
    if (SECOND("all"))
    {
        Search.CallCount = 2;
        Search.KillTime[1] = 1;
        Search.WorkTime[1] = 3;
        Search.WalkTime[1] = 6;
        b->RadioGuarding = 100;
    }
}

static unsigned investigate(unsigned id)
{
    ++jobNo;
    inquiry = (struct Inquiry){.state = 0xD700 + jobNo};
    srand(1);
    SetCurrentScene(GetLocScene(3));
    SetLocation(3);
    Organisation.BuildingID = id;
    Organisation.CarID = vehicle;
    Organisation.GuyCount = 2;
    Organisation.DriverID = justin;
    assert(has(matt, Organisation.CarID));
    hasSet(matt, id);
    Building b = dbGetObject(id);
    b->Exactlyness = 255;
    b->Strike = jobNo == 1 ? 5 : 255;
    joined_bySet(matt, matt);
    joinSet(matt, justin);
    joined_bySet(matt, justin);
    PLAYER->JobOfferCount = SECOND("traitor") ? 71 : jobNo;
    if (SECOND("hot")) CAR->Strike = 210;
    unsigned oldStrike = CAR->Strike;
    unsigned oldRecognition[] = {HUMAN(matt)->KnownToPolice, DRIVER->KnownToPolice};
    unsigned next = tcBurglary(id);
    assert(next == SCENE_FAHNDUNG || next == SCENE_PRISON);
    assert(!has(matt, id));
    LOG("play %u %u", PD.timer, hasGet(matt, Loot_Geld));
    addEvidence(b);
    // d7_host.c consumes job, actor (twice), then the entire draw stream.
    // Leave the standard escape flag for the portable resolver to set.
    LOG("job %u %u %u %u %u %u %u %u %u %u %u %u %u", id, vehicle, oldStrike,
        tcRGetCarAge(CAR), b->Strike, TeamMood, PLAYER->JobOfferCount, !!has(matt, Tool_Maske),
        b->RadioGuarding, PD.timer, (unsigned)(Search.EscapeBits & ~(FAHN_STD_ESCAPE)),
        Search.TimeOfAlarm, Search.CallCount);
    for (unsigned k = 0; k < 2; ++k)
    {
        uint32_t who = k ? justin : matt;
        Person p = HUMAN(who);
        LOG("actor %u %u %u %u %u %u %u %d %d %d %u %u %u %u %u", who, oldRecognition[k],
            p->Known, p->Panic, p->Health, p->Popularity, p->Loyality, (int)hasGet(who, Ability_Autos),
            Search.GuyXPos[k], Search.GuyYPos[k], Search.WalkTime[k], Search.WaitTime[k],
            Search.WorkTime[k], Search.KillTime[k], Search.SpotTouchCount[k]);
    }
    SetCurrentScene(GetScene(next));
    if (next == SCENE_FAHNDUNG)
    {
        tcInitFahndung();
        tcDoneFahndung();
        for (unsigned k = 0; k < 2; ++k)
        {
            uint32_t who = k ? justin : matt;
            Person p = HUMAN(who);
            int fled = !!livesIn(London_Escape, who), jailed = !!livesIn(London_Jail, who);
            LOG("person %u %u %u %u %u %d %d %u", who, oldRecognition[k], p->KnownToPolice,
                p->Known, p->Panic, fled + 2 * jailed, k && inquiry.confessed,
                fled || jailed ? inquiry.hours : 0);
        }
    }
    else
    {
        tcInitPrison();
        tcDonePrison();
        inquiry.caught = 1;
        assert(oldRecognition[0] == HUMAN(matt)->KnownToPolice && oldRecognition[1] == DRIVER->KnownToPolice);
    }
    int escaped = next == SCENE_FAHNDUNG;
    assert(!has(Person_Marc_Smith, vehicle));
    assert(PLAYER->NrOfBurglaries == jobNo - 1 + escaped);
    assert(GetScene(next)->Dauer == (escaped ? 47 : 1));
    LOG("car %u %u %d %d %u %u", oldStrike, CAR->Strike, !has(matt, vehicle),
        escaped && !inquiry.checks, inquiry.effectiveStrike, inquiry.carHours);
    LOG("result %d %u %u %u", escaped ? FAHN_ESCAPED : FAHN_NOT_ESCAPED, inquiry.caught,
        inquiry.traitor, inquiry.minutes);
    inquiry.active = 0;
    AddVTime(GetScene(next)->Dauer);
    return SceneArgs.ReturnValue;
}

static uint32_t probe(void)
{
    setbuf(stdout, NULL);
    variant = getenv("D7");
    assert(variant && bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    SetDay(712878);
    SetMinute(819);
    vehicle = MODE("jaguar") ? Car_Jaguar_XK_1950 :
              MODE("cadillac") ? Car_Cadillac_Club_1952 : Car_Fiat_Topolino_1940;
    hasSet(matt, vehicle);
    hasUnSet(Person_Marc_Smith, vehicle);
    hasSet(matt, Tool_Brecheisen);
    tcGetPlayerMoney = MODE("deadlock") ? 0 : 5000;
    if (MODE("cadillac")) ((Car)dbGetObject(vehicle))->Strike = 40;
    if (MODE("silent")) DRIVER->Known = 100;
    ubyte panic0[2], health0[2], recognition0[2];
    for (unsigned i = 0; i < 2; ++i)
    {
        Person p = HUMAN(i ? justin : matt);
        panic0[i] = p->Panic;
        health0[i] = p->Health;
        recognition0[i] = p->KnownToPolice;
    }
    ubyte strike0 = ((Car)dbGetObject(vehicle))->Strike;
    unsigned next = investigate(Building_Kiosk);
    assert(next == SCENE_HOTEL_ROOM);
    assert(!joined_by(matt, justin) && !join(matt, justin));
    SetLocation(3);
    tcDone1stBurglary();
    SetCurrentScene(GetScene(SCENE_GLUDO_SAILOR));
    tcDoneGludoAsSailor();
    assert(menuCount == 1 && knows(matt, Person_John_Gludo));
    if (!MODE("sailor0"))
    {
        assert(SceneArgs.ReturnValue == SCENE_HOLLAND_STR);
        AddVTime(27153);
        if (MODE("d35") || MODE("history") || MODE("forgotten"))
        {
            for (unsigned i = 0; i < 2; ++i)
            {
                Person p = HUMAN(i ? justin : matt);
                p->Panic = panic0[i];
                p->Health = health0[i];
                if (MODE("forgotten")) p->KnownToPolice = recognition0[i];
            }
            if (MODE("forgotten")) CAR->Strike = strike0;
        }
        next = investigate(Building_Tante_Emma_Laden);
        assert(next == ((inquiry.caught || MODE("deadlock")) ? SCENE_NEW_GAME : SCENE_HOTEL_ROOM));
    }
    else assert(SceneArgs.ReturnValue == SCENE_NEW_GAME);
    LOG("pass");
    return SCENE_THE_END;
}
