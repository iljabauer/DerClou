// Play the shared resident cases in the original German Profi game.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "b3_cases.h"
#undef NDEBUG
#include <assert.h>

static uint32_t residents(void);
#define Menu(...) 0
#define PlayStory() residents()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

static const B3Case *test;
static unsigned step, used, arrival, cap, polling, inTalk, listed;
static unsigned waits, hours, draws, arrivals, limits, lists;
static int initial[Person_Pere_Ubu - Person_Matt_Stuvysunt + 1], locations[sizeof initial / sizeof *initial];

static const B3Step *current(void)
{
    assert(step < test->stepCount);
    return &b3Steps[test->firstStep + step];
}

static void checkList(LIST *list, const uint16_t expected[4])
{
    unsigned i = 0;
    for (NODE *n = LIST_HEAD(list); NODE_SUCC(n); n = NODE_SUCC(n))
    {
        if (!OL_NR(n)) continue; // Talk appends a cancel entry
        assert(i < 3 && OL_NR(n) == expected[i]);
        ++i;
    }
    assert(!expected[i]);
}

// Keep the real Say and Bubble. Acknowledge notices separately from the
// hourly input, then open and cancel the real Talk list after a wait.
#define inpWaitFor(mask) (inTalk ? INP_RBUTTONP : INP_LBUTTONP)
#include "present/interac.c"
#undef inpWaitFor

static ubyte dialogBubble(LIST *list, ubyte active, void (*fn)(ubyte), uint32_t ticks)
{
    if (inTalk)
    {
        assert(!listed);
        checkList(list, test->talk);
        listed = 1;
        ++lists;
    }
    return Bubble(list, active, fn, ticks);
}
#define Bubble dialogBubble
#include "dialog/dialog.c"
#undef Bubble

// Script only gp_app.c. AddVTime must update the clock before both draws,
// including when a draw repeats or neither person is eligible to move.
static uint32_t drawPerson(uint32_t lo, uint32_t hi)
{
    const B3Step *s = current();
    assert(lo == 9802 && hi == 9859 && used < 2);
    assert(GetDay == s->day && GetMinute == s->minute);
    uint32_t id = s->person[used++];
    assert(id >= lo && id < hi);
    ++draws;
    return id;
}
#define CalcRandomNr drawPerson
#include "gameplay/gp_app.c"
#undef CalcRandomNr

static int where(uint32_t person)
{
    hasAll(person, 0, Object_Location);
    if (LIST_EMPTY(ObjectList)) return -1;
    assert(GetNrOfNodes(ObjectList) == 1);
    uint32_t obj = OL_NR(LIST_HEAD(ObjectList));
    assert(has(obj, person));
    return ((Location)dbGetObject(obj))->LocationNr;
}

static void checkHere(const uint16_t expected[4])
{
    assert(GetLocation == test->location);
    uint32_t obj = GetObjNrOfLocation(GetLocation);
    assert(obj);
    hasAll(obj, 0, Object_Person);
    checkList(ObjectList, expected);
}

static void checkMenu(const uint16_t expected[4])
{
    // tcPersonIsHere can force a host back to the current location.
    for (unsigned i = 0; expected[i]; ++i) locations[expected[i] - Person_Matt_Stuvysunt] = GetLocation;
    checkHere(expected);
}

static void checkLocations(void)
{
    for (uint32_t p = Person_Matt_Stuvysunt; p <= Person_Pere_Ubu; ++p)
        assert(where(p) == locations[p - Person_Matt_Stuvysunt]);
}

static void checkStep(void)
{
    const B3Step *s = current();
    assert(GetDay == s->day && GetMinute == s->minute);
    assert(used == 2 && arrival == s->arrival);
    // Only the two drawn people may move. Check all other placements too.
    for (unsigned i = 0; i < 2; ++i) locations[s->person[i] - Person_Matt_Stuvysunt] = s->at[i];
    checkLocations();
    checkHere(s->here);
    printf("%s %u: day %u minute %u, %u at %d, %u at %d, arrival %u\n",
           test->name, step + 1, GetDay, GetMinute, s->person[0], s->at[0],
           s->person[1], s->at[1], arrival);
    ++step;
    used = arrival = 0;
}

static int32_t waitInput(int32_t mask)
{
    assert(mask == (INP_TIME | INP_LBUTTONP | INP_RBUTTONP | INP_ESC));
    assert(polling);
    checkStep();
    ++hours;
    if (step < test->stepCount || test->stop == 'T') return INP_TIME;
    assert(test->stop == 'L' || test->stop == 'R');
    return test->stop == 'L' ? INP_LBUTTONP : INP_RBUTTONP;
}

static ubyte waitSay(uint32_t text, ubyte active, uword portrait, char *key)
{
    assert(text == THECLOU_TXT && portrait == MATT_PICTID && polling);
    if (!strcmp(key, "NEW_PEOPLE"))
    {
        assert(used == 2 && !arrival && current()->arrival);
        arrival = 1;
        ++arrivals;
    }
    else
    {
        // tcWait announces the limit after the last input, even if a new
        // arrival was announced before that same input.
        assert(!strcmp(key, "WURZEL_SEPP") && !cap && step == 16);
        cap = 1;
        ++limits;
    }
    return Say(text, active, portrait, key);
}

static void waitTicks(int32_t ticks)
{
    assert(ticks == (polling ? 0 : 60));
    polling = ticks != 0;
    inpSetWaitTicks(ticks);
}

#define inpSetWaitTicks waitTicks
#define inpWaitFor waitInput
#define Say waitSay
#include "scenes/scenes.c"
#undef Say
#undef inpWaitFor
#undef inpSetWaitTicks

static void runCase(void)
{
    printf("case %s\n", test->name);
    fflush(stdout);
    memcpy(locations, initial, sizeof initial);
    step = used = arrival = cap = listed = 0;
    SetDay(test->day);
    SetMinute(test->minute);
    SetLocation(test->location);
    SetCurrentScene(GetLocScene(GetLocation));
    if (test->firstJob) tcDone1stBurglary();

    // StdDone calls tcPersonIsHere before each menu, never between hours.
    tcPersonIsHere();
    checkMenu(test->start);
    checkLocations();
    if (test->advance < 0)
    {
        assert(GetCurrentScene()->Moeglichkeiten & WAIT);
        assert(!StdHandle(WAIT));
        ++waits;
    }
    else
    {
        AddVTime(test->advance);
        checkStep();
    }
    assert(step == test->stepCount && !used && !polling);
    const B3Step *last = &b3Steps[test->firstStep + step - 1];
    assert(cap == last->cap && GetDay == last->day && GetMinute == last->minute);
    int present = tcPersonIsHere();
    checkMenu(test->talk);
    checkLocations();
    assert(!!present == !!test->talk[0]);
    if (present)
    {
        inTalk = 1;
        assert(!Talk()); // inspect eligibility without charging for a conversation
        inTalk = 0;
        assert(listed);
    }
}

static uint32_t residents(void)
{
    assert(bProfidisk && !GamePlayMode);
    Config.VoiceVolume = 0;
    unsigned roaming = 0, placed = 0, likes = 0;
    for (uint32_t p = Person_Matt_Stuvysunt; p <= Person_Pere_Ubu; ++p)
    {
        int loc = where(p), resident = !!livesIn(London_London_1, p);
        initial[p - Person_Matt_Stuvysunt] = loc;
        roaming += resident;
        placed += loc >= 0;
        likes_to_beAll(p, 0, Object_Location);
        likes += GetNrOfNodes(ObjectList);
        printf("person %u %d %d", p, resident, loc);
        for (NODE *n = LIST_HEAD(ObjectList); NODE_SUCC(n); n = NODE_SUCC(n))
            printf(" %u", ((Location)dbGetObject(OL_NR(n)))->LocationNr);
        puts("");
    }
    assert(roaming == 18 && placed == 12 && likes == 138);
    for (unsigned i = 0; i < B3_CASE_COUNT; ++i)
    {
        if (i) { CloseData(); InitData(); }
        test = &b3Cases[i];
        runCase();
    }
    assert(B3_CASE_COUNT == 29 && waits == 17 && hours == 43 && draws == 110);
    assert(arrivals == 7 && limits == 1 && lists == 28);
    printf("Residents: %zu Profi SDL cases, %u waits, %u hours, %u draws, "
           "%u arrivals, %u limit, %u Talk lists matched\n",
           B3_CASE_COUNT, waits, hours, draws, arrivals, limits, lists);
    return SCENE_THE_END;
}
