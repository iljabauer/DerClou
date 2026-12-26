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
    if (slot >= BurglarsNr || !a || a->Timer != 1 || a->Type < ACTION_USE) return a;
    uint32_t person = OL_NR(GetNthNode(PersonsList, slot));
    uint32_t target = ActionData(a, struct ActionOpen *)->ItemId;
    int guard = dbIsObject(target, Object_Police) != NULL;
    uint32_t item = guard ? Item_Wache : ((LSObject)dbGetObject(target))->Type;
    uint32_t seconds;
    if (a->Type == ACTION_OPEN || a->Type == ACTION_CLOSE)
        seconds = opensGet(item, Tool_Hand);
    else if (a->Type == ACTION_TAKE)
        seconds = 3; // PLANING_TIME_TAKE in planer.c
    else if (!guard && plIsStair(target))
        seconds = 8; // PLANING_TIME_USE_STAIRS
    else
        seconds = tcGuyUsesTool(person, dbGetObject(Planing_BldId),
                                ActionData(a, struct ActionUse *)->ToolId, item);
    printf("work %u %u %u %u %u %u\n", tick, person, a->Type, target, seconds * PLANING_CORRECT_TIME,
           plObjectInReach(slot, target));
    return a;
}

// player.c tests every burglar against the displayed bitmap, even when
// another floor is active. Only an on-floor failure actually stalls a GO.
static unsigned offscreen[PLANING_NR_PERSONS];
static ubyte walk(char *name, unsigned tick, unsigned slot, unsigned direction)
{
    static int blocked;
    if (livCanWalk(name)) return 1;
    if (livWhereIs(name) != lsGetActivAreaID())
        ++offscreen[slot];
    else if (!blocked)
    {
        blocked = 1;
        unsigned x = livGetXPos(name), y = livGetYPos(name);
        printf("blocked %u %u %u %u %u %u\n", tick, slot, livWhereIs(name), x, y, direction);
        // The two sample columns for a left move (scroll.c: lsIsCollision).
        if (direction == LS_SCROLL_LEFT)
            for (unsigned col = x - 4; col < x - 2; ++col)
            {
                printf("pixels %u %u", col, y - 2);
                for (int dy = -2; dy <= 10; dy += 2)
                    printf(" %u", gfxNCH4ReadPixel(l_wrp, col, y + dy));
                puts("");
            }
    }
    return 0;
}

// For the scripted interruption run plSay itself; capture the lines and
// portrait passed to Bubble, acknowledging the modal dialogue immediately.
extern uword ActivPersonPictID;
static ubyte speech(LIST *lines, unsigned timeout)
{
    printf("speech %u %u", ActivPersonPictID, timeout);
    for (NODE *n = LIST_HEAD(lines); NODE_SUCC(n); n = (NODE *)NODE_SUCC(n))
        printf(" %s", NODE_NAME(n));
    puts("");
    return 0;
}

#define Bubble(lines, active, cb, timeout) speech(lines, timeout)
#include "planing/graphics.c"
#undef Bubble

static void message(unsigned tick, char *key, unsigned slot)
{
    printf("message %u %s %u\n", tick, key, slot);
    if (!strcmp(key, "PLAYER_ACTION_1")) plSay(key, slot);
}

#define livCanWalk(name) walk(name, PD.timer, i, ActionData(PD.action, struct ActionGo *)->Direction)
#define NextAction(sys) observe(sys, i, PD.timer)
#define plOpen(id, mode, file) openPlan(file)
#define Menu(...) replay()
#define plSay(key, person) message(PD.timer, key, person)
#include "planing/player.c"
#undef plSay
#undef Menu
#undef plOpen
#undef NextAction
#undef livCanWalk

// Acknowledge dialogue and skip wall-clock delays during flight and briefing.
static ubyte acknowledge(const char *text)
{
    printf("say %s\n", text);
    return 0;
}

// Read the actual NCH4 framebuffer and live palette, including earlier
// GFX_NO_REFRESH pictures. The repeated crops test cumulative composition.
static void actionCrop(unsigned id, unsigned left)
{
    ubyte palette[GFX_COLORTABLE_SIZE];
    gfxGetColorTableFromReg(palette);
    char name[24];
    snprintf(name, sizeof name, "%u.rgb", id);
    FILE *f = fopen(name, "wb");
    if (!f) exit(5);
    for (unsigned row = 61; row < 125; ++row)
        for (unsigned col = left; col < left + 80; ++col)
            fwrite(palette + 3 * gfxNCH4ReadPixel(l_wrp, col, row), 1, 3, f);
    fclose(f);
}

static void escapeShow(uword id, uint32_t mode, int32_t delay, int32_t x, int32_t y)
{
    gfxShow(id, mode, delay, x, y);
    if (PD.bldId != Building_Seniorenheim || (id != 211 && id != 213 && id != 215)) return;
    printf("action %u %u %u\n", PD.timer, id, gfxNCH4GetCurrScrollOffset() - GFX_NCH4_SCROLLOFFSET);
    actionCrop(id, id == 213 ? 20 : id == 215 ? 220 : 120);
    if (id == 211 && (Search.EscapeBits & FAHN_ESCAPE))
    {
        actionCrop(1213, 20);
        actionCrop(1215, 220);
    }
}

#define Say(source, active, person, text) ((void)(person), acknowledge(text))
#define inpDelay(ticks) do { if ((ticks) == 80 || (ticks) == 120) printf("delay %u\n", (unsigned)(ticks)); } while (0)
#define gfxShow escapeShow
#ifdef TRACE_SENIORENHEIM
#define Present(...) ((void)0)
#endif
#ifdef TRACE_SPOTS
// Stop at the end of the calculation, before the interactive review.
#define tcPersonLearns(id) do { \
    printf("evidence %u %u", (unsigned)(id), Search.SpotTouchCount[i]); \
    for (unsigned k = 0; k < 7; ++k) printf(" %d", MyEvidence[i][k]); \
    puts(""); \
    tcPersonLearns(id); \
    if (i + 1 == guyCount) { RemoveList(spuren); RemoveList(guys); return 0; } \
} while (0)
#endif
#include "scenes/evidence.c"
#undef gfxShow
#undef inpDelay
#define inpDelay(ticks) ((void)0)
#undef tcPersonLearns
#undef Present
static int burglaryResult;
#define plPlayer(...) (burglaryResult = plPlayer(__VA_ARGS__))
#include "gameplay/gp_app.c"
#undef plPlayer

static void show(uword id, uint32_t mode, int32_t delay, int32_t x, int32_t y)
{
    gfxShow(id, mode, delay, x, y);
    if (PD.bldId != Building_Seniorenheim || id != 217) return;
    printf("picture %u %u %u %u\n", PD.timer, PD.realTime, id,
           gfxNCH4GetCurrScrollOffset() - GFX_NCH4_SCROLLOFFSET);
    actionCrop(217, 20);
}

#define gfxShow show
#include "story/story.c"
#undef gfxShow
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
#ifdef TRACE_SPOTS
    LIST *spots = lsGetSpotList();
    printf("dark %u\n", PD.isItDark);
    for (struct Spot *s = (struct Spot *)LIST_HEAD(spots); NODE_SUCC(s); s = (struct Spot *)NODE_SUCC(s))
    {
        printf("spot %u %u %u %u %u", s->ul_CtrlObjId, s->ul_AreaId, s->us_Size, s->us_Speed, s->us_PosCount);
        for (unsigned k = 0; k < s->us_PosCount; ++k)
        {
            struct SpotPosition *p = (struct SpotPosition *)GetNthNode(s->p_positions, k);
            printf(" %u %u", p->us_XPos, p->us_YPos);
        }
        puts("");
    }
#endif
    uint32_t panel = 0;
    int crown = 0;
    while (!PD.ende)
    {
        if (PD.timer > 8000)
        {
            positions("stalled");
            exit(3);
        }
        uint32_t flags = Search.EscapeBits;
        uint32_t area = lsGetActivAreaID();
        unsigned patrols = PD.patrolCount;
#ifdef TRACE_SPOTS
        unsigned x = livGetXPos(Planing_Name[0]), y = livGetYPos(Planing_Name[0]);
#endif
        plPlayerAction();
#ifdef TRACE_SPOTS
        if (!(PD.timer % 3))
        {
            struct Spot *s = (struct Spot *)GetNthNode(spots, PD.bldId == Building_Tate_Gallery ? 5 : 0);
            printf("light %u %u %u %u %u %u %u %u\n", PD.timer, x, y, s->us_OldXPos, s->us_OldYPos,
                   s->uch_Status, Search.SpotTouchCount[0], Search.SpotTouchCount[1]);
        }
#endif
        if (PD.patrolCount != patrols)
            printf("patrol %u %u %u %u\n", PD.timer, PD.patrolCount, PD.changeCount, PD.totalCount);
        if (Search.EscapeBits != flags) printf("flags %u %u\n", PD.timer, Search.EscapeBits);
        if (lsGetActivAreaID() != area) printf("floor %u %u\n", PD.timer, lsGetActivAreaID());
        if (PD.bldId == Building_Tower_of_London)
        {
            uint32_t bits = lsGetObjectState(430188) & (BIT(Const_tcON_OFF) | BIT(Const_tcOPEN_CLOSE_BIT));
            if (bits != panel) printf("panel %u %u\n", PD.timer, bits);
            panel = bits;
            if (!crown && Ask(dbGetObject(Person_Matt_Stuvysunt), take_RelId, dbGetObject(Loot_Kronjuwelen)))
            {
                crown = 1;
                printf("pickup %u %u %u %u\n", PD.timer, livWhereIs(Planing_Name[0]),
                       livGetXPos(Planing_Name[0]), livGetYPos(Planing_Name[0]));
            }
        }
    }
    if (PD.bldId == Building_Tower_of_London)
    {
        printf("security %u %u %u %u\n", PD.guardKO[0], PD.guardKO[1], PD.alarmTimer, ClockTimerGet(420155, 420155));
        printf("vault %u %u %u\n", !!CHECK_STATE(lsGetObjectState(450158), Const_tcOPEN_CLOSE_BIT),
               !!CHECK_STATE(lsGetObjectState(450167), Const_tcON_OFF),
               !!CHECK_STATE(lsGetObjectState(450168), Const_tcON_OFF));
        if (crown)
            for (unsigned i = 0; i < BurglarsNr; ++i)
            {
                uint32_t id = OL_NR(GetNthNode(PersonsList, i));
                printf("practice %u %u %u", id, Search.KillTime[i], ((Person)dbGetObject(id))->Health);
                for (unsigned skill = 173; skill <= 179; ++skill)
                    printf(" %u", learned(id, skill) ? learnedGet(id, skill) : 0);
                puts("");
            }
    }
    positions("end");
    for (unsigned i = 0; i < BurglarsNr; ++i)
    {
        if (offscreen[i]) printf("offscreen %u %u\n", OL_NR(GetNthNode(PersonsList, i)), offscreen[i]);
        printf("times %u %u %u %u\n", OL_NR(GetNthNode(PersonsList, i)),
               Search.WalkTime[i], Search.WaitTime[i], Search.WorkTime[i]);
    }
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
#ifdef TRACE_SENIORENHEIM
    ((Building)dbGetObject(id))->Strike = 255; // full watch at Seniorenheim
#endif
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
#ifdef TRACE_SPOTS
        hasSet(matt, Tool_Batterie);
        hasSet(matt, Tool_Elektroset);
        if (getenv("SPOT_MASK")) hasSet(matt, Tool_Maske);
#endif
        joined_bySet(matt, matt);
        joined_bySet(matt, Person_Justin_White);
        if (id == Building_Seniorenheim)
        {
            uint32_t next = tcBurglary(id);
            printf("inquiry %u %u\n", next == SCENE_FAHNDUNG, !!has(matt, id));
            result = burglaryResult;
        }
        else result = plPlayer(id, 0, NULL);
    }
    printf("result %d %u %u %u %u\n", result, Search.EscapeBits, Search.TimeOfBurglary,
           Search.TimeOfAlarm, Search.CallCount);
#ifdef TRACE_SPOTS
    if (id == Building_Madame_Tussaud || id == Building_Tate_Gallery) tcStartEvidence();
#endif
#ifdef TRACE_SENIORENHEIM
    printf("practice %u\n", learnedGet(matt, Ability_Schloesser));
    unsigned caught = tcStartEvidence();
    printf("training %u %u %u %u %u %u %u\n", caught,
           hasGet(matt, Ability_Schloesser), hasGet(matt, Ability_Safes),
           hasGet(matt, Ability_Elektronik), hasGet(matt, Ability_Aufpassen),
           hasGet(Person_Justin_White, Ability_Autos), ((Player)dbGetObject(Player_Player_1))->MattsPart);
#endif
    hasAll(matt, OLF_NORMAL, Object_Loot);
    for (NODE *n = LIST_HEAD(ObjectList); NODE_SUCC(n); n = (NODE *)NODE_SUCC(n))
        printf("loot %u %u\n", OL_NR(n), hasGet(matt, OL_NR(n)));
    return SCENE_THE_END;
}
