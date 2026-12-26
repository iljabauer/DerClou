// Script the original editor's menus and movement keys. Let planer.c construct
// the actions: a hand-written PLN could bypass tool, lock and capacity checks.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "planing/planer.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "kiosk.c:%d: %s\n", __LINE__, #expr); exit(2); \
} } while (0)

static uint32_t scene(void);
#define Menu(...) 0
#define PlayStory() scene()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

enum { DOOR = 20032, SAFE = 20036, TILL = 20039, BAG = 9701 };
static const uint32_t matt = Person_Matt_Stuvysunt, justin = Person_Justin_White;
enum Route { REGISTER, SAFE_ONLY, BOTH, HANDOFF, AXE, CIGARS, EMPTY };
static enum Route route;
static unsigned command, first, second, key, repeats, waitChoice;
static const char *notice = "";

static ubyte selectId(LIST *list)
{
    unsigned id = first;
    first = second;
    second = 0;
    CHECK(id);
    for (unsigned i = 0; i + 1 < GetNrOfNodes(list); ++i)
        if (OL_NR(GetNthNode(list, i)) == id) return i;
    fprintf(stderr, "Selection %u absent from %s\n", id, notice);
    exit(3);
}

static ubyte message(const char *text)
{
    notice = text;
    printf("message %s\n", text);
    return 0;
}

#define Bubble(list, ...) selectId(list)
#define Say(source, active, person, text) ((void)(person), message(text))
#include "organisa/organisa.c"
#define inpDelay(ticks) ((void)0)
#define Present(...) ((void)0)
// Account for review time without running London's unrelated NPC turns.
static unsigned reviewMinutes;
#define AddVTime(minutes) (reviewMinutes += (minutes))
#include "scenes/evidence.c"
#undef AddVTime
#undef Present
#undef inpDelay
#undef Say

static ubyte choose(const char *menu, unsigned bits);
static uint32_t press(void)
{
    if (!repeats) return INP_LBUTTONP;
    --repeats;
    return key;
}

#define Menu(menu, bits, ...) choose(__func__, bits)
#define inpWaitFor(mask) press()
#define Present(...) ((void)0)
#define plMessage(text, flags) message(text)
#include "planing/planer.c"
#undef plMessage
#undef Present
#undef inpWaitFor
#undef Menu
#undef Bubble

// Inspect the same private condition calculation used by exertion and rest.
#include "data/dataappl.c"

// Each call makes one choice in plAction, including its nested menus, then
// returns. A rejected choice must leave the track unchanged.
static void act(unsigned cmd, unsigned id, unsigned tool, unsigned ticks, const char *error)
{
    unsigned before = GetMaxTimer(plSys);
    command = cmd;
    first = id;
    second = tool;
    notice = "";
    plAction();
    unsigned after = GetMaxTimer(plSys);
    printf("plan %u %u %u %u %u %u %u %u\n", CurrentPerson, cmd, id, tool,
           livGetXPos(Planing_Name[CurrentPerson]), livGetYPos(Planing_Name[CurrentPerson]), before, after);
    CHECK(!first && !second && !repeats);
    if (cmd == PLANING_PERSON_CHANGE) { CHECK(CurrentPerson == 1 && !after); return; }
    CHECK(after == before + ticks);
    if (error) CHECK(!strcmp(notice, error));
}

static void walk(unsigned direction, unsigned steps)
{
    key = direction;
    repeats = steps;
    act(PLANING_PERSON_WALK, 0, 0, steps, NULL);
}

static void waitFor(unsigned direction, unsigned presses)
{
    waitChoice = PLANING_WAIT;
    key = direction;
    repeats = presses;
    act(PLANING_ACTION_WAIT, 0, 0, (direction == INP_UP ? 180 : 3) * presses, NULL);
}

static void force(unsigned target, unsigned tool, unsigned ticks)
{
    CHECK(plObjectInReach(CurrentPerson, target));
    act(PLANING_ACTION_OPEN, target, 0, 0, "LOCKED");
    act(PLANING_ACTION_TAKE, 0, 0, 0, "NO_OBJECTS");
    act(PLANING_ACTION_USE, target, tool, ticks, NULL);
    CHECK(CHECK_STATE(lsGetObjectState(target), Const_tcLOCK_UNLOCK_BIT));
    CHECK(CHECK_STATE(lsGetObjectState(target), Const_tcOPEN_CLOSE_BIT));
}

static void take(unsigned source, unsigned loot, unsigned value)
{
    CHECK(GetP(dbGetObject(source), hasLoot(CurrentPerson), dbGetObject(loot)) == value);
    act(PLANING_ACTION_TAKE, loot, 0, 9, NULL);
    CHECK(ActionData(CurrentAction(plSys), struct ActionTake *)->ItemId == source);
    CHECK(!Ask(dbGetObject(source), hasLoot(CurrentPerson), dbGetObject(loot)));
}

// Visible tools alone are insufficient: the actor must qualify and the
// target has to support the tool. Report every break relation, including
// options that are unavailable at this point in the story.
static void tools(unsigned target)
{
    unsigned item = ((LSObject)dbGetObject(target))->Type;
    breakAll(item, OLF_PRIVATE_LIST, Object_Tool);
    LIST *options = ObjectListPrivate;
    for (NODE *n = LIST_HEAD(options); NODE_SUCC(n); n = NODE_SUCC(n))
    {
        unsigned id = OL_NR(n);
        Tool tool = dbGetObject(id);
        unsigned stock = !!has(Person_Mary_Bolton, id);
        printf("tool %u %u price %u stock %u noise %u", target, id, tool->Value, stock, soundGet(item, id));
        for (unsigned i = 0; i < BurglarsNr; ++i)
        {
            unsigned person = OL_NR(GetNthNode(BurglarsList, i));
            int legal = (stock || has(matt, id)) && plCheckAbilities(person, id) && plCheckRequiredTools(id);
            unsigned ticks = legal ? tcGuyUsesTool(person, dbGetObject(Building_Kiosk), id, item) * 3 : 0;
            printf(" %u:%u", person, ticks);
        }
        puts("");
    }
    RemoveList(options);
}

static void closeAndReopen(unsigned target)
{
    act(PLANING_ACTION_CLOSE, target, 0, 9, NULL);
    CHECK(!CHECK_STATE(lsGetObjectState(target), Const_tcOPEN_CLOSE_BIT));
    act(PLANING_ACTION_OPEN, target, 0, 9, NULL);
    CHECK(CHECK_STATE(lsGetObjectState(target), Const_tcOPEN_CLOSE_BIT));
}

static void burgle(void)
{
    unsigned across = CurrentPerson ? 13 : 23;
    walk(INP_RIGHT, across);
    walk(INP_UP, 5);
    act(PLANING_ACTION_USE, DOOR, Tool_Hand, 0, "WRONG_ABILITY");
    act(PLANING_ACTION_USE, DOOR, Tool_Fusz, 0, "WRONG_ABILITY");
    force(DOOR, route == AXE ? Tool_Axt : Tool_Brecheisen, route == AXE ? 93 : 45);
    if (route == AXE) closeAndReopen(DOOR);
    if (route == SAFE_ONLY || route == BOTH || route == HANDOFF || route == CIGARS)
    {
        walk(INP_UP, 39);
        force(SAFE, Tool_Brecheisen, 24);
        if (route == SAFE_ONLY) take(SAFE, Loot_Zigarren, 100);
        if (route != CIGARS) take(SAFE, Loot_Geld, 90);
        if (route != SAFE_ONLY) take(SAFE, Loot_Zigarren, 100);
        if (route == HANDOFF) closeAndReopen(SAFE);
        if (route != CIGARS) act(PLANING_ACTION_TAKE, 0, 0, 0, "NO_OBJECTS");
        walk(INP_DOWN, 7);
    }
    else walk(INP_UP, 32);
    if (route != SAFE_ONLY && route != CIGARS)
    {
        walk(INP_RIGHT, 5);
        if (route == AXE) act(PLANING_ACTION_USE, TILL, Tool_Axt, 0, "DOES_NOT_WORK");
        force(TILL, route == AXE ? Tool_Hammer : Tool_Brecheisen, route == AXE ? 45 : 30);
        if (route == AXE) closeAndReopen(TILL);
        take(TILL, Loot_Geld, 190);
        if (route == HANDOFF)
        {
            act(PLANING_ACTION_DROP, Loot_Geld, 0, 9, NULL);
            // A bag's exact item rectangle is a point. Still facing right
            // at (100,100), Matt cannot immediately pick it back up.
            CHECK(!plObjectInReach(CurrentPerson, BAG));
            act(PLANING_ACTION_TAKE, 0, 0, 0, "NO_OBJECTS");
        }
        walk(INP_LEFT, 5);
    }
    walk(INP_DOWN, 37);
    walk(INP_LEFT, across);
}

static void record(void)
{
    CHECK(lsGetActivAreaID() == 508001 && BurglarsNr == 2 && PersonsNr == 2);
    LIST *targets = lsGetObjectsByList(0, 0, 640, 256, 1, 0);
    CHECK(GetNrOfNodes(targets) == 3 && dbHasObjectNode(targets, DOOR) &&
          dbHasObjectNode(targets, SAFE) && dbHasObjectNode(targets, TILL));
    RemoveList(targets);
    tools(DOOR);
    tools(SAFE);
    tools(TILL);
    act(PLANING_ACTION_RADIO, 0, 0, 0, "NO_RADIO");
    waitChoice = PLANING_WAIT_RADIO;
    act(PLANING_ACTION_WAIT, 0, 0, 0, "NO_RADIO");
    act(PLANING_ACTION_DROP, 0, 0, 0, "DROP_1");

    // Either member can do the burglary. Wait durations are whole seconds.
    int driver = route == SAFE_ONLY || route == AXE;
    if (route == EMPTY) waitFor(INP_RIGHT, 1);
    else if (driver) waitFor(INP_UP, 1);
    else burgle();
    act(PLANING_PERSON_CHANGE, 0, 0, 0, NULL);
    if (driver) burgle();
    else if (route != REGISTER && route != EMPTY) waitFor(INP_UP, 1);
    if (route == HANDOFF)
    {
        walk(INP_RIGHT, 13);
        walk(INP_UP, 33);
        CHECK(!plObjectInReach(CurrentPerson, BAG));
        waitFor(INP_RIGHT, 3);
        take(BAG, Loot_Geld, 280);
        walk(INP_DOWN, 33);
        walk(INP_LEFT, 13);
    }
    CHECK(plAllInCar(Building_Kiosk));
    FILE *file = dskOpen("job.pln", "w", 0);
    CHECK(file);
    SaveSystem(file, plSys);
    plSaveTools(file);
    SaveHandler(file, plSys, matt);
    SaveHandler(file, plSys, justin);
    dskClose(file);
    PlanChanged = 0;
}

static ubyte choose(const char *menu, unsigned bits)
{
    unsigned choice;
    if (!strcmp(menu, "plPlaner"))
    {
        record();
        return PLANING_RETURN;
    }
    if (!strcmp(menu, "plActionWait"))
    {
        choice = waitChoice;
        waitChoice = PLANING_WAIT_RETURN;
    }
    else
    {
        CHECK(!strcmp(menu, "plAction"));
        choice = command;
        command = PLANING_ACTION_RETURN;
    }
    CHECK(bits & BIT(choice));
    return choice;
}

static ubyte replay(unsigned bits);
static unsigned scoreChanges;
static void recordScore(char *name, unsigned tick, unsigned duration)
{
    static const char *const names[] = {"bruch1.bk", "bruch2.bk", "ok.bk"};
    CHECK(scoreChanges < 3 && !strcasecmp(name, names[scoreChanges]));
    if (scoreChanges == 1) CHECK(tick == duration / 5 + 1);
    ++scoreChanges;
    sndPlaySound(name, 0);
}
static int tracing;
static uint32_t useTool(unsigned tick, unsigned target, uint32_t person, Building building,
                        uint32_t tool, uint32_t item, uint32_t seconds)
{
    uint32_t actual = tcGuyUsesToolInPlayer(person, building, tool, item, seconds);
    if (tracing) printf("use %u %u %u %u %u %u\n", tick, person, target, tool, actual * 3, item);
    return actual;
}

#define tcGuyUsesToolInPlayer(...) useTool(PD.timer, ActionData(PD.action, struct ActionUse *)->ItemId, __VA_ARGS__)
#define sndPlaySound(name, mode) recordScore(name, PD.timer, PD.maxTimer)
#define sndPlayFX(name) CHECK(0 && name) // no player.c tools, doors, register or loot
#define plOpen(id, mode, file) (*(file) = dskOpen("job.pln", "r", 0), PLANING_OPEN_OK)
#define Menu(menu, bits, ...) replay(bits)
#define plSay(text, person) message(text)
#include "planing/player.c"
#undef sndPlayFX
#undef plSay
#undef Menu
#undef plOpen
#undef tcGuyUsesToolInPlayer

// Keep the ordinary srand(1) reference intact. During the optional controlled
// replay, bound and tick determine the result, independent of call order.
#define CalcRandomNr originalDraw
#include "random/random.c"
#undef CalcRandomNr
uint32_t CalcRandomNr(uint32_t lo, uint32_t hi)
{
    if (!tracing) return originalDraw(lo, hi);
    CHECK(hi > lo);
    unsigned value = hi - 1;
    if (!lo && (hi == 15 || hi == 4)) value = PD.timer % hi;
    printf("%s %u %u %u %u\n", tracing == 1 ? "draw" : "review", PD.timer, lo, hi, value);
    return value;
}

static unsigned held(unsigned person, unsigned loot)
{
    void *owner = dbGetObject(person), *item = dbGetObject(loot);
    return Ask(owner, take_RelId, item) ? GetP(owner, take_RelId, item) : 0;
}

static void snapshot(void)
{
    printf("state %u", PD.timer);
    for (unsigned i = 0; i < 2; ++i)
    {
        unsigned id = OL_NR(GetNthNode(PersonsList, i));
        printf(" %u %u %u %u %u %u %u %u %u %u", id, livWhereIs(Planing_Name[i]),
               livGetXPos(Planing_Name[i]), livGetYPos(Planing_Name[i]),
               Search.WalkTime[i], Search.WaitTime[i], Search.WorkTime[i], Search.Exhaust[i],
                held(id, Loot_Geld), held(id, Loot_Zigarren));
        printf(" %u %d", ((Person)dbGetObject(id))->Health, tcGetGuyState(id));
        for (unsigned skill = 173; skill <= 179; ++skill)
            printf(" %u", learned(id, skill) ? learnedGet(id, skill) : 0);
    }
    printf(" %u %u %u\n", !!CHECK_STATE(lsGetObjectState(DOOR), Const_tcOPEN_CLOSE_BIT),
           !!CHECK_STATE(lsGetObjectState(SAFE), Const_tcOPEN_CLOSE_BIT),
           !!CHECK_STATE(lsGetObjectState(TILL), Const_tcOPEN_CLOSE_BIT));
}

// Keep tcBurglary's actual successor and removal of access, up to the
// investigation. Capture the player's result before tcBurglary translates it.
static int playerResult;
#define plPlayer(...) (playerResult = plPlayer(__VA_ARGS__))
#define inpDelay(ticks) ((void)0)
#include "gameplay/gp_app.c"
#undef sndPlaySound
#undef inpDelay
#undef plPlayer

static ubyte replay(unsigned bits)
{
    CHECK(bits == (BIT(PLANING_PLAYER_PERSON_CHANGE) | BIT(PLANING_PLAYER_ESCAPE)));
    tracing = getenv("C2_TRACE") != NULL;
    if (tracing) snapshot();
    while (!PD.ende)
    {
        CHECK(PD.timer < 500);
        plPlayerAction();
        if (tracing) snapshot();
        if (route == HANDOFF && PD.timer == 232)
        {
            CHECK(GetP(dbGetObject(BAG), hasLoot(0), dbGetObject(Loot_Geld)) == 280);
            CHECK(!plObjectInReach(0, BAG) && plObjectInReach(1, BAG));
        }
    }
    if (tracing) tracing = 2; // plPlayer still has to resolve the chase
    for (unsigned i = 0; i < 2; ++i)
    {
        printf("end %u %u %u walk %u wait %u work %u\n", i, livGetXPos(Planing_Name[i]),
               livGetYPos(Planing_Name[i]), Search.WalkTime[i], Search.WaitTime[i], Search.WorkTime[i]);
        CHECK(livGetXPos(Planing_Name[i]) == 44 + 20 * i && livGetYPos(Planing_Name[i]) == 174);
    }
    if (route == HANDOFF) CHECK(GetP(dbGetObject(justin), take_RelId, dbGetObject(Loot_Geld)) == 280);
    return GET_OUT;
}

static uint32_t scene(void)
{
    setbuf(stdout, NULL);
    static const struct { const char *name; unsigned ticks, cash, cigars; } cases[] = {
        [REGISTER] = {"register", 215, 190, 0}, [SAFE_ONLY] = {"safe", 202, 90, 100},
        [BOTH] = {"both", 271, 280, 100}, [HANDOFF] = {"handoff", 298, 280, 100},
        [AXE] = {"axe", 294, 190, 0}, [CIGARS] = {"cigars", 213, 0, 100},
        [EMPTY] = {"empty", 4, 0, 0}
    };
    const char *name = getenv("ROUTE");
    CHECK(bProfidisk && !GamePlayMode && name);
    for (route = REGISTER; route <= EMPTY && strcmp(name, cases[route].name); ++route) {}
    CHECK(route <= EMPTY);
    SetDay(712878);
    SetMinute(819);
    hasSet(matt, Building_Kiosk);
    hasSet(matt, Car_Fiat_Topolino_1940);
    Building kiosk = dbGetObject(Building_Kiosk);
    tcAddBuildExactlyness(kiosk, 255);
    tcAddBuildStrike(kiosk, 5);
    tcOrganisationSetBuilding();
    tcOrganisationSetCar();
    CHECK(Organisation.BuildingID == Building_Kiosk && Organisation.PlacesInCar == 2);
    first = matt;
    CHECK(!tcChooseDriver(0) && !strcmp(notice, "PLAN_CANT_DRIVE"));
    CHECK(!tcCheckOrganisation() && !strcmp(notice, "PLAN_NO_DRIVER"));
    joined_bySet(matt, justin);
    Organisation.GuyCount = 2;
    first = justin;
    Organisation.DriverID = tcChooseDriver(0);
    CHECK(Organisation.DriverID == justin && tcCheckOrganisation());
    CHECK(!has(matt, Tool_Brecheisen) && !has(Person_Mary_Bolton, Tool_Funkgeraet));
    CHECK(!has(Person_Mary_Bolton, Tool_Dietrich) && !has(Person_Mary_Bolton, Tool_Schloszstecher));
    if (route == AXE)
    {
        CHECK(has(Person_Mary_Bolton, Tool_Hammer) && has(Person_Mary_Bolton, Tool_Axt));
        hasSet(matt, Tool_Hammer);
        hasSet(matt, Tool_Axt);
    }
    else if (route != EMPTY)
    {
        CHECK(has(Person_Mary_Bolton, Tool_Brecheisen));
        hasSet(matt, Tool_Brecheisen);
    }
    srand(1);
    plPlaner(Building_Kiosk);
    CHECK(tcBurglary(Building_Kiosk) == SCENE_FAHNDUNG);
    CHECK(scoreChanges == 3);
    CHECK(!has(matt, Building_Kiosk));
    unsigned cash = has(matt, Loot_Geld) ? hasGet(matt, Loot_Geld) : 0;
    unsigned cigars = has(matt, Loot_Zigarren) ? hasGet(matt, Loot_Zigarren) : 0;
    printf("result %d flags %u ticks %u cash %u cigars %u\n", playerResult, Search.EscapeBits, PD.timer, cash, cigars);
    CHECK(playerResult == FAHN_ESCAPED && Search.EscapeBits == FAHN_STD_ESCAPE && !Search.CallCount);
    CHECK(!strcmp(notice, "I_ESCAPED"));
    CHECK(PD.timer == cases[route].ticks && Search.TimeOfBurglary == PD.timer / 3);
    CHECK(cash == cases[route].cash && cigars == cases[route].cigars);
    RemoveList(tcMakeLootList(matt, Relation_has));
    CompleteLoot inventory = dbGetObject(CompleteLoot_LastLoot);
    CHECK(inventory->Geld == cash && inventory->Delikates == cigars);
    if (tracing)
    {
        CHECK(!tcStartEvidence());
        tracing = 0;
        for (unsigned i = 0; i < 2; ++i)
        {
            unsigned id = i ? justin : matt;
            Person p = dbGetObject(id);
            printf("trained %u %u %u %u", id, p->Known, p->Panic, p->KnownToPolice);
            for (unsigned skill = 173; skill <= 179; ++skill)
                printf(" %u", has(id, skill) ? hasGet(id, skill) : 0);
            puts("");
        }
        printf("settled %u %u\n", ((Player)dbGetObject(Player_Player_1))->MattsPart, reviewMinutes);
    }
    printf("Kiosk: %s, %u ticks, cash %u, cigars %u\n", name, PD.timer, cash, cigars);
    return SCENE_THE_END;
}
