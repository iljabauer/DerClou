// German Profi SDL: run the real work calculations and player with controlled draws.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#undef NDEBUG
#include <assert.h>

static uint32_t scene(void);
#define Menu(...) 0
#define PlayStory() scene()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

#define TRACE(...) do { printf("D3\t"); printf(__VA_ARGS__); puts(""); } while (0)
enum { M = Person_Matt_Stuvysunt, J = Person_Justin_White, A = Person_Mohammed_Abdula,
       P = Person_Paul_O_Conner, S = Person_Marc_Smith };
static const char *test;
static unsigned tick, roll, fatigue, recovery, danger = 254, wound, timeGate, timeRoll;
static unsigned live, activeDraws, restDraws, samples;
static int is(const char *name) { return !strcmp(test, name); }

// Inject the raw rand value, retaining SDL's modulo and half-open bounds.
static int controlled;
#define rand() (controlled ? roll : (unsigned)rand())
#include "random/random.c"
#undef rand

static unsigned draw(const char *where, unsigned lo, unsigned hi)
{
    assert(hi > lo);
    unsigned value = hi - 1;
    int trace = live;
    if (!strcmp(where, "tcGuyInAction"))
    {
        assert(!lo && hi == 15);
        value = fatigue;
        ++activeDraws;
        trace = 0;
    }
    else if (!strcmp(where, "tcGuyIsWaiting"))
    {
        assert(!lo && hi == 4);
        value = recovery;
        ++restDraws;
        trace = 0;
    }
    else if (!strcmp(where, "tcGetDanger"))
    {
        assert((lo == 40 && hi == 255) || (!lo && hi == 10));
        value = lo ? danger : wound;
    }
    else if (!strcmp(where, "tcGuyUsesToolInPlayer"))
    {
        assert(!lo);
        value = hi == 230 ? timeGate : timeRoll;
    }
    else if (!strcmp(where, "tcPersonLearns")) value = lo;
    else trace = 0;
    assert(lo <= value && value < hi);
    controlled = 1;
    roll = value - lo;
    unsigned result = CalcRandomNr(lo, hi);
    controlled = 0;
    if (trace) TRACE("draw\t%u\t%s\t%u\t%u\t%u", tick, where, lo, hi, result);
    ++samples;
    return result;
}

#include "planing/planer.c"
#define CalcRandomNr(lo, hi) draw(__func__, lo, hi)
#include "data/dataappl.c"

static int hazard(unsigned id, unsigned tool, unsigned item)
{
    int amount = tcGetDanger(id, tool, item);
    TRACE("danger\t%u\t%u\t%d\t%u", tick, id, amount, ((Person)dbGetObject(id))->Health);
    return amount;
}

static unsigned duration(unsigned id, Building b, unsigned tool, unsigned item, unsigned need)
{
    unsigned actual = tcGuyUsesToolInPlayer(id, b, tool, item, need);
    TRACE("duration\t%u\t%u\t%u\t%u", tick, id, need, actual);
    return actual;
}

static ubyte replay(void);
static struct Action *observe(struct System *sys, unsigned slot)
{
    struct Action *a = NextAction(sys);
    if (slot < BurglarsNr && a && a->Timer == 1 && a->Type == ACTION_USE)
    {
        unsigned id = OL_NR(GetNthNode(PersonsList, slot));
        unsigned target = ActionData(a, struct ActionUse *)->ItemId;
        unsigned tool = ActionData(a, struct ActionUse *)->ToolId;
        unsigned item = dbIsObject(target, Object_Police) ? Item_Wache : ((LSObject)dbGetObject(target))->Type;
        unsigned planned = 3 * tcGuyUsesTool(id, dbGetObject(Planing_BldId), tool, item);
        assert(plObjectInReach(slot, target));
        assert(planned == a->TimeNeeded || is("short") || is("discount"));
        TRACE("start\t%u\t%u\t%u\t%u\t%u\t%u\t%u", tick, id, target, item, tool, a->TimeNeeded, planned);
    }
    return a;
}

static char *path = "job.pln";
#define tcGuyUsesToolInPlayer duration
#define tcGetDanger hazard
#define NextAction(sys) observe(sys, i)
#define plOpen(id, mode, file) (*(file) = dskOpen(path, "r", 0), PLANING_OPEN_OK)
#define Menu(...) replay()
#define plSay(message, person) TRACE("say\t%u\t%s\t%u", PD.timer, message, (unsigned)(person))
#include "planing/player.c"
#undef plSay
#undef Menu
#undef plOpen
#undef NextAction
#undef tcGuyUsesToolInPlayer
#undef tcGetDanger

static void profile(const char *label, unsigned id);
static void settle(unsigned id, int32_t *traces)
{
    TRACE("trails\t%u\t%d\t%d\t%d\t%d", id, traces[0], traces[1], traces[2], traces[3]);
    profile("evidence", id);
    tcPersonLearns(id);
    profile("trained", id);
}

#define tcPersonLearns(id) settle(id, MyEvidence[i])
#define Say(...) 0
#define inpDelay(ticks) ((void)0)
#define Present(...) ((void)0)
#include "scenes/evidence.c"
#undef Present
#undef inpDelay
#undef Say
#undef tcPersonLearns
#undef CalcRandomNr
#include "story/story.c"

static void profile(const char *label, unsigned id)
{
    Person p = dbGetObject(id);
    printf("D3\t%s\t%u\t%u\t%u\t%d", label, id, p->Health, p->Panic, tcGetGuyState(id));
    for (unsigned skill = 173; skill <= 179; ++skill)
        printf("\t%d", (int)hasGet(id, skill));
    puts("");
}

// Select actors that have the required skill. Exercise both knowledge
// extremes, the timing clamp, and one controlled hazard check per pair.
static void pair(unsigned item, unsigned tool)
{
    unsigned id = M;
    switch (tool)
    {
        case 9501: case 9509: case 9525: id = P; break;
        case 9502: case 9512: case 9513: id = 9830; break;
        case 9505: case 9511: case 9515: case 9516: case 9517: case 9523: id = 9808; break;
        case 9522: id = 9827; break;
    }
    Person p = dbGetObject(id);
    struct _Person saved = *p;
    Building b = dbGetObject(Building_Tante_Emma_Laden);
    unsigned ability = tcGetNecessaryAbility(id, tool);
    b->Exactlyness = 255;
    unsigned known = tcGuyUsesTool(id, b, tool, item);
    b->Exactlyness = 0;
    unsigned plan = tcGuyUsesTool(id, b, tool, item);
    timeGate = 229;
    timeRoll = ability >= 40;
    samples = 0;
    unsigned actual = tcGuyUsesToolInPlayer(id, b, tool, item, plan);
    assert(actual == plan && samples == 1u + (ability < 229));
    unsigned draws = samples;
    unsigned unclamped = tcGuyUsesToolInPlayer(id, b, tool, item, 0);
    assert(unclamped <= plan && tcGuyUsesToolInPlayer(id, b, tool, item, plan + 1) == plan + 1);
    danger = 40;
    wound = 1;
    int amount = item == Item_Wache ? -1 : tcGetDanger(id, tool, item);
    fatigue = recovery = 1;
    int exert = tcGuyInAction(id, 100), rest = tcGuyIsWaiting(id, 100);
    TRACE("pair\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%u\t%d\t%d\t%d", item, tool,
          breakGet(item, tool), hurtGet(item, tool), soundGet(item, tool), id, ability,
          known, plan, draws, unclamped, amount, p->Health, tcGetGuyState(id), exert, rest);
    if (amount > 0)
    {
        *p = saved;
        danger = amount;
        samples = 0;
        assert(!tcGetDanger(id, tool, item) && samples == 1);
        --danger;
        wound = 0;
        samples = 0;
        assert(!tcGetDanger(id, tool, item) && samples == 2);
        wound = 1;
        assert(tcGetDanger(id, tool, item) == amount);
    }
    *p = saved;
}

static void survey(void)
{
    for (unsigned id = 9801; id <= 9858; ++id)
    {
        assert(dbIsObject(id, Object_Person));
        profile("person", id);
        fatigue = recovery = 1;
        int exert = tcGuyInAction(id, 100), rest = tcGuyIsWaiting(id, 100);
        assert(tcGuyInAction(id, 255) == 255 && !tcGuyIsWaiting(id, 5));
        fatigue = recovery = 0;
        assert(tcGuyInAction(id, 100) == 100 && tcGuyIsWaiting(id, 100) == 90);
        TRACE("fatigue\t%u\t%d\t%d", id, exert, rest);
    }
    for (unsigned item = 9201; item <= 9400; ++item)
    {
        if (!dbGetObject(item)) continue;
        for (unsigned tool = 9501; tool <= 9528; ++tool)
        {
            if (!dbGetObject(tool) || breakGet(item, tool) == NO_PARAMETER) continue;
            pair(item, tool);
        }
    }
}

static void skills(void)
{
    for (unsigned tool = 9501; tool <= 9528; ++tool)
    {
        plPersonLearns(M, tool);
        unsigned trained = 0;
        for (unsigned skill = 173; skill <= 179; ++skill)
            if (learned(M, skill))
            {
                assert(!trained && learnedGet(M, skill) == 1);
                trained = skill;
                learnedUnSet(M, skill);
            }
        TRACE("tool\t%u\t%u\t%u", tool, trained, tcGetNecessaryAbility(M, tool));
    }
    // Not all tools that grant practice require an existing skill.
    plPersonLearns(J, Tool_Brecheisen);
    tcPersonLearns(J);
    assert(!has(J, Ability_Schloesser) && learnedGet(J, Ability_Schloesser) == 1);
    profile("missing", J);
    for (unsigned n = 0; n < 65; ++n) plPersonLearns(M, Tool_Brecheisen);
    tcPersonLearns(M);
    assert(hasGet(M, Ability_Schloesser) == 255 && !learned(M, Ability_Schloesser));
    profile("cap", M);
}

static void counts(unsigned id)
{
    printf("D3\tcounts\t%u\t%u", tick, id);
    for (unsigned skill = 173; skill <= 179; ++skill)
        printf("\t%u", learned(id, skill) ? learnedGet(id, skill) : 0);
    puts("");
}

static ubyte replay(void)
{
    tick = activeDraws = restDraws = 0;
    assert(BurglarsNr <= 4);
    for (unsigned i = 0; i < BurglarsNr; ++i) profile("begin", OL_NR(GetNthNode(PersonsList, i)));
    while (!PD.ende)
    {
        assert(PD.timer < 3000);
        tick = PD.timer + 1;
        unsigned guards = PD.guardKO[1], changes = PD.changeCount;
        unsigned ended[4], work[4];
        for (unsigned i = 0; i < BurglarsNr; ++i)
        {
            ended[i] = PD.handlerEnded[i];
            work[i] = Search.WorkTime[i];
        }
        plPlayerAction();
        for (unsigned i = 0; i < BurglarsNr; ++i)
        {
            unsigned id = OL_NR(GetNthNode(PersonsList, i));
            if ((!work[i] && Search.WorkTime[i]) || (!ended[i] && PD.handlerEnded[i]) ||
                (id == A && guards != PD.guardKO[1]) || (id == S && is("fatigue") && tick >= 120 && tick <= 123))
            {
                TRACE("state\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%u\t%u", tick, id, PD.handlerEnded[i],
                      PD.guardKO[1], Search.WalkTime[i], Search.WaitTime[i], Search.WorkTime[i], Search.KillTime[i],
                      Search.Exhaust[i], tcGetGuyState(id), ((Person)dbGetObject(id))->Health, Search.DeriTime);
                counts(id);
            }
        }
        if (changes != PD.changeCount) TRACE("changes\t%u\t%u", tick, PD.changeCount);
    }
    TRACE("end\t%u\t%u\t%u\t%u\t%u", tick, activeDraws, restDraws, Search.DeriTime, Search.EscapeBits);
    return GET_OUT;
}

// Check ability gates separately from possession and power requirements.
static void options(void)
{
    unsigned tools[] = {Tool_Bohrwinde, Tool_Bohrmaschine, Tool_Elektroset};
    Building b = dbGetObject(Building_Tante_Emma_Laden);
    b->Exactlyness = 255;
    for (unsigned i = 0; i < 3; ++i)
    {
        unsigned tool = tools[i], item = i == 2 ? 9212 : 9202;
        unsigned seconds = plCheckAbilities(M, tool) ? tcGuyUsesTool(M, b, tool, item) : 0;
        TRACE("option\t%u\t%u\t%u\t%u", tick, item, tool, seconds);
    }
}

static void job(unsigned id, unsigned driver)
{
    hasSet(M, id);
    Building b = dbGetObject(id);
    b->Exactlyness = 255;
    if (id == Building_Tower_of_London)
    {
        tcInitTowerBurglary();
        b->Exactlyness = 0;
        assert(b->GuardStrength > 1);
        hasSetP(A, Ability_Kampf, b->GuardStrength - is("loss"));
        TRACE("combat\t%u\t%u", b->GuardStrength, hasGet(A, Ability_Kampf));
    }
    else
    {
        Organisation.CarID = Car_Fiat_Topolino_1940;
        Organisation.DriverID = driver;
        Organisation.BuildingID = id;
        Organisation.GuyCount = 2;
        hasSet(M, Organisation.CarID);
        hasSet(M, Tool_Brecheisen);
        joined_bySet(M, M);
        joined_bySet(M, driver);
    }
    int result = plPlayer(id, 0, NULL);
    TRACE("result\t%u\t%d\t%u\t%u", id, result, Search.EscapeBits, Search.TimeOfBurglary);
    assert(result && PD.timer == tick && tick);
    if (is("jobs") || is("reset") || is("injury"))
    {
        assert(result == FAHN_ESCAPED);
        unsigned caught = tcStartEvidence();
        TRACE("settled\t%u\t%u\t%u", id, caught, ((Player)dbGetObject(Player_Player_1))->MattsPart);
        counts(M);
        counts(driver);
        assert(!caught);
    }
}

static uint32_t scene(void)
{
    setbuf(stdout, NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    test = getenv("CASE");
    SetDay(712897);
    SetMinute(1029);
    srand(1);
    live = !is("survey");
    if (is("survey")) survey();
    else if (is("skills")) skills();
    else if (is("jobs") || is("reset"))
    {
        Person matt = dbGetObject(M), justin = dbGetObject(J);
        unsigned mp = matt->Panic, jp = justin->Panic;
        options();
        unsigned buildings[] = {Building_Tante_Emma_Laden, Building_Pink_Villa};
        for (unsigned n = 0; n < 2; ++n)
        {
            if (n)
            {
                path = "next.pln";
                SetMinute(1228);
            }
            job(buildings[n], J);
            if (is("reset")) // D35 counterfactual, separate from stock SDL
            {
                matt->Panic = mp;
                justin->Panic = jp;
            }
            options();
        }
    }
    else if (is("win") || is("loss"))
    {
        fatigue = 1;
        job(Building_Tower_of_London, 0);
    }
    else if (is("ignored")) job(Building_Tante_Emma_Laden, J);
    else if (is("fatigue"))
    {
        fatigue = 1;
        job(Building_Tante_Emma_Laden, S);
    }
    else
    {
        danger = 40;
        fatigue = 1;
        wound = is("injury") || is("alone");
        timeGate = 229;
        timeRoll = is("discount") || is("clamp");
        job(Building_Tante_Emma_Laden, P);
    }
    return SCENE_THE_END;
}
