// Headless desktop game. Include the relevant modules to access static scene
// functions and redirect only the interactive calls in these translation units.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"

static uint32_t scene(void);
static ubyte replay(void);

// Select New Game; tcDo still calls InitStory, InitData and the cleanup code.
#define Menu(...) 0
#define PlayStory() scene()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// The only user plan is the one exported by capture.py. plPlayer still loads
// all handlers, tools and real .GUA files and runs its normal escape code.
static ubyte openPlan(FILE **file)
{
    *file = dskOpen("job.pln", "r", 0);
    return PLANING_OPEN_OK;
}

// Desktop playback trusts parts of a saved plan (notably reach for USE and
// duration minima). Query the planner's object list and timing separately,
// before the first tick of each interaction changes the scene.
static struct Action *observe(struct System *sys, unsigned slot, unsigned tick)
{
    struct Action *a = NextAction(sys);
    if (slot || !a || a->Timer != 1 || a->Type < ACTION_USE) return a;
    uint32_t target = ActionData(a, struct ActionOpen *)->ItemId;
    uint32_t item = ((LSObject)dbGetObject(target))->Type;
    uint32_t seconds;
    if (a->Type == ACTION_OPEN || a->Type == ACTION_CLOSE)
        seconds = opensGet(item, Tool_Hand);
    else if (a->Type == ACTION_TAKE)
        seconds = 3; // PLANING_TIME_TAKE in planer.c
    else if (plIsStair(target))
        seconds = 8; // PLANING_TIME_USE_STAIRS
    else
        seconds = tcGuyUsesTool(Person_Matt_Stuvysunt, dbGetObject(Planing_BldId),
                                ActionData(a, struct ActionUse *)->ToolId, item);
    printf("work %u %u %u %u %u\n", tick, a->Type, target, seconds * PLANING_CORRECT_TIME,
           plObjectInReach(slot, target));
    return a;
}

#define NextAction(sys) observe(sys, i, PD.timer)
#define plOpen(id, mode, file) openPlan(file)
#define Menu(...) replay()
#define plSay(message, person) printf("message %u %s %u\n", PD.timer, message, (unsigned)(person))
#include "planing/player.c"
#undef plSay
#undef Menu
#undef plOpen
#undef NextAction

// Acknowledge dialogue and skip wall-clock delays during flight and briefing.
static ubyte acknowledge(const char *text)
{
    printf("say %s\n", text);
    return 0;
}

#define Say(source, active, person, text) ((void)(person), acknowledge(text))
#define inpDelay(ticks) ((void)0)
#include "scenes/evidence.c"
#include "gameplay/gp_app.c"
#include "story/story.c"
#undef inpDelay
#undef Say

static void positions(const char *label)
{
    for (unsigned i = 0; i < PersonsNr; ++i)
        printf("%s %u %u %u %u\n", label, OL_NR(GetNthNode(PersonsList, i)),
               livWhereIs(Planing_Name[i]), livGetXPos(Planing_Name[i]), livGetYPos(Planing_Name[i]));
}

static ubyte replay(void)
{
    positions("start");
    uint32_t panel = 0;
    while (!PD.ende)
    {
        if (PD.timer > 5000)
        {
            positions("stalled");
            exit(3);
        }
        uint32_t flags = Search.EscapeBits;
        uint32_t area = lsGetActivAreaID();
        plPlayerAction();
        if (Search.EscapeBits != flags) printf("flags %u %u\n", PD.timer, Search.EscapeBits);
        if (lsGetActivAreaID() != area) printf("floor %u %u\n", PD.timer, lsGetActivAreaID());
        if (PD.bldId == Building_Tower_of_London)
        {
            uint32_t bits = lsGetObjectState(430188) & (BIT(Const_tcON_OFF) | BIT(Const_tcOPEN_CLOSE_BIT));
            if (bits != panel) printf("panel %u %u\n", PD.timer, bits);
            panel = bits;
        }
    }
    positions("end");
    for (unsigned i = 0; i < BurglarsNr; ++i)
        printf("times %u %u %u %u\n", OL_NR(GetNthNode(PersonsList, i)),
               Search.WalkTime[i], Search.WaitTime[i], Search.WorkTime[i]);
    printf("ticks %u\n", PD.timer);
    printf("terminal %u\n", Search.EscapeBits);
    printf("warnings %u %u\n", Search.WarningCount, Search.DeriTime);
    return GET_OUT;
}

static uint32_t scene(void)
{
    uint32_t id = strtoul(getenv("BUILDING"), NULL, 10);
    const uint32_t matt = Person_Matt_Stuvysunt;
    int result;
    if (!bProfidisk || GamePlayMode) exit(4);
    SetDay(strtoul(getenv("DAY"), NULL, 10));
    SetMinute(strtoul(getenv("MINUTE"), NULL, 10));
    srand(strtoul(getenv("SEED"), NULL, 10));
    hasSet(matt, id);
    ((Building)dbGetObject(id))->Exactlyness = strtoul(getenv("KNOWLEDGE"), NULL, 10);
    if (id == Building_Tower_of_London)
    {
        result = tcDoTowerBurglary(); // includes tcInitTowerBurglary and dialogue
    }
    else
    {
        Organisation.CarID = id == Building_Old_Curiosity_Shop ? Car_Jaguar_XK_1950 : Car_Fiat_Topolino_1940;
        Organisation.DriverID = Person_Justin_White;
        Organisation.BuildingID = id;
        Organisation.GuyCount = 2;
        hasSet(matt, Organisation.CarID);
        hasSet(matt, Tool_Brecheisen);
        joined_bySet(matt, matt);
        joined_bySet(matt, Person_Justin_White);
        result = id == Building_Seniorenheim ? plPlayer(id, 200, tcKarateOpa) : plPlayer(id, 0, NULL);
    }
    printf("result %d %u %u %u %u\n", result, Search.EscapeBits, Search.TimeOfBurglary,
           Search.TimeOfAlarm, Search.CallCount);
    hasAll(matt, OLF_NORMAL, Object_Loot);
    for (NODE *n = LIST_HEAD(ObjectList); NODE_SUCC(n); n = (NODE *)NODE_SUCC(n))
        printf("loot %u %u\n", OL_NR(n), hasGet(matt, OL_NR(n)));
    return SCENE_THE_END;
}
