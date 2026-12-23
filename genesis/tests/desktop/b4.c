// German Profi SDL, scripted selections at Bubble and Menu. Build via desktop/compare.py.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "present/present_p.h"
#undef NDEBUG
#include <assert.h>

static uint32_t probe(void);
extern void EventDidHappen(uint32_t);
extern int32_t CheckConditions(struct Scene *);
#define Menu(...) 0
#define PlayStory() probe()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

#define M Person_Matt_Stuvysunt
#define L Person_Luthmilla_Nervesaw
#define J Person_Justin_White
#define G Building_Grab_von_Karl_Marx
#define P(id) ((Person)dbGetObject(id))
#define PLAYER ((Player)dbGetObject(Player_Player_1))
#define TRACE(...) do { printf("B4\t"); printf(__VA_ARGS__); puts(""); } while (0)

// Keep real CalcRandomNr bounds and modulo. Avoid dependence on host libc rand.
static unsigned seed = 1, arrivals, waitHours, wording;
static unsigned draw(unsigned lo, unsigned hi)
{
    assert(lo < hi);
    if (lo == 9802 && hi == 9859)
    {
        unsigned id = arrivals == 2 ? L : arrivals == 1 ? J : Person_Ken_Addison;
        if (arrivals) --arrivals;
        return id - lo;
    }
    seed = seed * 1664525u + 1013904223u;
    return seed >> 1;
}
#define rand() draw(l_limit, u_limit)
#include "random/random.c"
#undef rand

static const char **script;
static unsigned which, exitIndex;
static ubyte selectBubble(LIST *list)
{
    unsigned n = GetNrOfNodes(list);
    assert(n);
    int menu = NODE_NAME(LIST_HEAD(list))[0] == '*';
    const char *pick = menu ? script[which++] : NULL;
    if (menu) assert(pick);
    unsigned choice = menu ? n : 0;
    printf("B4\t%s", menu ? "menu" : "text");
    for (unsigned i = 0; i < n; ++i)
    {
        char *line = NODE_NAME(GetNthNode(list, i));
        printf("\t%s", line);
        if (pick && strstr(line, pick)) choice = i;
    }
    puts("");
    if (menu)
    {
        if (!strcmp(pick, "ESC")) choice = GET_OUT;
        else if (choice >= n) { fprintf(stderr, "missing option %s\n", pick); abort(); }
        TRACE("pick\t%u", choice);
    }
    return choice;
}

static ubyte sheet(uint32_t id, const char *key, void (*init)(uint32_t, LIST *, LIST *))
{
    LIST *labels = txtGoKey(PRESENT_TXT, (char *)key), *data = CreateList(0);
    init(id, data, labels);
    for (NODE *n = LIST_HEAD(data); NODE_SUCC(n); n = (NODE *)NODE_SUCC(n))
    {
        struct presentationInfo *item = (struct presentationInfo *)n;
        if (item->presentHow == PRESENT_AS_BAR)
            TRACE("bar\t%s\t%u\t%u", NODE_NAME(n), item->extendedNr, item->maxNr);
        else TRACE("field\t%s\t%s", NODE_NAME(n), item->extendedText);
    }
    RemoveList(data);
    RemoveList(labels);
    return 1;
}

static unsigned waitKey(void)
{
    assert(waitHours);
    if (--waitHours == 1) arrivals = 2;
    return waitHours ? INP_TIME : INP_LBUTTONP;
}

static unsigned townCount;
static ubyte townMenu(unsigned choices)
{
    assert(GetLocation == 23 && townCount <= 2 && (choices & BUSINESS_TALK));
    TRACE("town\t%u\t%u\t%u", GetMinute, choices, townCount);
    return townCount++ < 2 ? 2 : 0;
}

// Keep the full SDL survey, dismiss the report when knowledge reaches 255.
static void surveyLine(LIST *lines, unsigned active, unsigned ticks)
{
    if (ticks) TRACE("watch\t%u\t%s", GetMinute, NODE_NAME(GetNthNode(lines,active)));
}
#define Bubble(lines, active, func, ticks) surveyLine(lines, active, ticks)
#define inpWaitFor(...) (((Building)dbGetObject(G))->Exactlyness == 255 ? INP_LBUTTONP : INP_TIME)
#define GetExtBubbleActionInfo() 0
#define Present(...) ((void)0)
#include "scenes/invest.c"
#undef Present
#undef GetExtBubbleActionInfo
#undef inpWaitFor
#undef Bubble

#define Bubble(list, ...) selectBubble(list)
#define Present(id, key, init) sheet(id, key, init)
#define inpWaitFor(...) waitKey()
#define Menu(...) exitIndex
#include "scenes/scenes.c"
#undef Menu
#undef inpWaitFor
#undef Present
#define CalcRandomNr(lo, hi) (assert((lo)==0 && (hi)==6), wording++ % 6)
#include "dialog/dialog.c"
#undef CalcRandomNr
#include "dialog/talkappl.c"
#define inpDelay(...) ((void)0)
#include "story/story.c"
#define tcOrganisation() Organisation.BuildingID
#define Menu(menu, mask, ...) townMenu(mask)
#include "gameplay/gp_app.c"
#undef Menu
#undef tcOrganisation
#define StdDone() ((void)0)
#include "scenes/done.c"
#undef StdDone
#define Present(...) ((void)0)
#include "scenes/evidence.c"
#undef Present
#undef inpDelay
#undef Bubble

static ubyte playGrave(void);
static struct Action *checkAction(struct System *sys, unsigned slot, unsigned tick)
{
    struct Action *a = NextAction(sys);
    if (slot || !a || a->Timer != 1 || a->Type < ACTION_USE) return a;
    unsigned target = ActionData(a, struct ActionOpen *)->ItemId;
    unsigned item = target == 508500 ? Item_Wache : ((LSObject)dbGetObject(target))->Type;
    unsigned tool = a->Type == ACTION_USE ? ActionData(a, struct ActionUse *)->ToolId : 0;
    unsigned ticks = tool ? tcGuyUsesTool(M, dbGetObject(G), tool, item) * PLANING_CORRECT_TIME : 9;
    TRACE("work\t%u\t%u\t%u\t%u\t%u\t%u", tick, target, tool, ticks,
          livGetXPos(Planing_Name[slot]), livGetYPos(Planing_Name[slot]));
    assert(plObjectInReach(slot, target) && ticks == a->TimeNeeded);
    return a;
}
#define NextAction(sys) checkAction(sys, i, PD.timer)
#define plOpen(id, mode, file) ((*(file) = dskOpen("job.pln", "r", 0)), PLANING_OPEN_OK)
#define Menu(...) playGrave()
#define plSay(message, person) TRACE("player\t%u\t%s", PD.timer, message)
#include "planing/player.c"
#undef plSay
#undef Menu
#undef plOpen
#undef NextAction
static ubyte playGrave(void)
{
    while (!PD.ende) { assert(PD.timer < 1400); plPlayerAction(); }
    TRACE("replay\t%u\t%u\t%u\t%u\t%u\t%u", PD.timer, Search.EscapeBits,
          Search.WalkTime[0], Search.WaitTime[0], Search.WorkTime[0], PD.guardKO[0]);
    assert(PD.timer == 1125 && !Search.EscapeBits && !Search.DeriTime && !Search.WarningCount);
    return GET_OUT;
}

static void place(unsigned nr)
{
    SetCurrentScene(GetLocScene(nr));
    SetLocation(nr);
    SceneArgs.Moeglichkeiten = GetCurrentScene()->Moeglichkeiten & film->EnabledChoices;
    if (tcPersonIsHere()) SceneArgs.Moeglichkeiten |= BUSINESS_TALK & film->EnabledChoices;
}

static void go(unsigned index, unsigned to)
{
    exitIndex = index;
    unsigned from = GetLocation, minutes = GetCurrentScene()->Dauer;
    assert(StdHandle(GO) == GetLocScene(to)->EventNr);
    AddVTime(minutes);
    place(to);
    TRACE("go\t%u\t%u\t%u\t%u", from, to, minutes, GetMinute);
}

static void cab(unsigned to, const char *name)
{
    assert(GetLocation == 8);
    script = (const char *[]){name,NULL};
    which = 0;
    DoneTaxi();
    assert(which == 1 && SceneArgs.ReturnValue == GetLocScene(to)->EventNr);
    script = NULL;
    unsigned minutes = GetCurrentScene()->Dauer;
    AddVTime(minutes);
    place(to);
    TRACE("taxi\t%u\t%u\t%u", to, minutes, GetMinute);
}

static void status(unsigned id)
{
    TRACE("person\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u", id,
          !!knows(M,id), !!has(M,id), !!join(M,id), P(id)->Known, P(id)->TalkBits,
          P(M)->Popularity, PLAYER->JobOfferCount, !!livesIn(London_London_1,id));
}

static void act(unsigned cmd, const char **choices)
{
    script = choices;
    which = 0;
    unsigned start = GetMinute;
    assert(SceneArgs.Moeglichkeiten & cmd);
    TRACE("action\t%u\t%u\t%u", GetLocation, cmd, start);
    assert(!StdHandle(cmd));
    assert(!script[which]);
    unsigned cost = (GetMinute + 1440 - start) % 1440;
    TRACE("elapsed\t%u\t%u", cost, GetMinute);
    assert(cost == (cmd == LOOK ? 1 : cmd == WAIT ? 120 : 7));
    tcPersonIsHere();
}
#define ACT(cmd, ...) act(cmd, (const char *[]){__VA_ARGS__, NULL})

static void hotel(int sale)
{
    assert(GetLocation == 3 && GetCurrentScene()->Done == DoneHotelRoom);
    unsigned minute = GetMinute, cash = PLAYER->Money, total = PLAYER->StolenMoney;
    unsigned net = PLAYER->MyStolenMoney, payout = sale ? 20 * PLAYER->MattsPart : 0;
    int bones = !!has(M, Loot_Gebeine);
    DoneHotelRoom();
    TRACE("hotel\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",
          minute, PLAYER->MattsPart, bones, !!knows(M,L), PLAYER->Money - cash,
          PLAYER->StolenMoney - total, PLAYER->MyStolenMoney - net, !!has(M,Loot_Gebeine),
          !!livesIn(London_London_1,L), !!has(L,Location_Nirvana));
    assert(minute == GetMinute && PLAYER->Money == cash + payout &&
           PLAYER->StolenMoney == total + sale * 2000 && PLAYER->MyStolenMoney == net + payout);
    assert(!!has(M,Loot_Gebeine) == (bones && !sale));
    if (sale) assert(knows(M,L) && !livesIn(London_London_1,L) && has(L,Location_Nirvana)
                     && has(Location_Nirvana,L) && !has(GetObjNrOfLocation(4),L));
}

static void grave(void)
{
    go(0,0); go(1,8); cab(22,"Highgate"); go(0,23);
    Building grave = dbGetObject(G);
    assert(!has(M,G) && !grave->Exactlyness);
    TRACE("survey\t%u\t%u", GetDay, GetMinute);
    assert(!StdHandle(INVESTIGATE));
    TRACE("survey-end\t%u\t%u\t%u\t%u", GetDay, GetMinute, grave->Exactlyness, grave->Strike);
    assert(has(M,G) && grave->Exactlyness == 255);
    go(0,22); go(1,8); cab(0,"Holland"); go(0,48); go(0,3);
    hotel(0);
    // Fixture for the organization choices, as in desktop/play.c.
    seed = 1;
    Organisation.CarID = Car_Fiat_Topolino_1940;
    Organisation.DriverID = J;
    Organisation.BuildingID = G;
    Organisation.GuyCount = 2;
    hasSet(M,Organisation.CarID);
    hasSet(M,Tool_Brecheisen);
    assert(join(M,J));
    joined_bySet(M,J);
    TRACE("job\t%u\t%u\t%u", GetDay, GetMinute, tcCalcMattsPart());
    assert(StdHandle(PLAN) == SCENE_FAHNDUNG);
    assert(!taxi(M,GetObjNrOfLocation(22)) && !has(M,G) && hasGet(M,Loot_Gebeine) == 1300);
    TRACE("escape\t%u\t%u\t%u\t%u\t%u\t%u", Search.EscapeBits, Search.TimeOfBurglary,
          Search.TimeOfAlarm, hasGet(M,Loot_Gebeine), GetDay, GetMinute);
    // PlayStory charges the previous scene on departure, including room 3.
    AddVTime(GetCurrentScene()->Dauer);
    SetCurrentScene(GetScene(SCENE_FAHNDUNG));
    tcInitFahndung();
    tcDoneFahndung();
    assert(SceneArgs.ReturnValue == SCENE_HOTEL_ROOM && PLAYER->NrOfBurglaries == 2);
    TRACE("evidence\t%u\t%u\t%u\t%u", GetMinute, PLAYER->MattsPart, P(M)->KnownToPolice,
          P(J)->KnownToPolice);
    status(J);
    assert(!join(M,J) && has(M,J) && (P(J)->TalkBits & 1));
    EventDidHappen(SCENE_FAHNDUNG);
    AddVTime(GetCurrentScene()->Dauer);
    place(3);
    SetCurrentScene(GetScene(SCENE_2ND_BURG));
    assert(CheckConditions(GetCurrentScene()));
    tcDone2ndBurglary();
    EventDidHappen(SCENE_2ND_BURG);
    AddVTime(GetCurrentScene()->Dauer);
    place(3);
}

static uint32_t probe(void)
{
    setbuf(stdout, NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    const char *mode = getenv("B4");
    int before = !strcmp(mode,"before");
    TRACE("mode\t%s", mode);
    SetDay(712890); SetMinute(882);
    place(3);
    assert(!livesIn(London_London_1,L) && !knows(M,L) && !has(M,Loot_Gebeine));
    PLAYER->NrOfBurglaries = 1;
    tcDone1stBurglary();
    EventDidHappen(SCENE_1ST_BURG);
    assert(livesIn(London_London_1,L) && taxi(M,GetObjNrOfLocation(22)));
    status(L);
    if (!strcmp(mode, "business"))
    {
        place(5);
        ACT(BUSINESS_TALK, "Marc Smith", "Privatpersonen", "Augen", "Autokauf", "Bis bald");
        status(Person_Marc_Smith);
        ACT(BUSINESS_TALK, "Marc Smith", "Job...", "zu viert", "zuviel", "Bis bald");
        status(Person_Marc_Smith);
        place(23);
        ACT(LOOK,"Umgebung","Leute","Genug");
        likes_to_beAll(L, 0, Object_Location);
        for (NODE *n = LIST_HEAD(ObjectList); NODE_SUCC(n); n = (NODE *)NODE_SUCC(n))
            TRACE("likes\t%u\t%u", OL_NR(n), ((Location)OL_DATA(n))->LocationNr);
        for (unsigned i = 0; i < 1440; ++i)
        {
            if (i && i != 480 && i != 481 && i != 960 && i != 961 && i != 1439) continue;
            arrivals = 2;
            SetMinute(i);
            tcTheAlmighty(i);
            hasAll(L,0,Object_Location);
            TRACE("movement\t%u\t%u", i, ((Location)OL_DATA(LIST_HEAD(ObjectList)))->LocationNr);
        }
        SetMinute(480);
        arrivals = 2;
        tcTheAlmighty(GetMinute);
        place(23);
        assert(!(GetCurrentScene()->Moeglichkeiten & BUSINESS_TALK));
        // StdDone enables Talk; its mask stays set even after she walks away.
        SceneArgs.Moeglichkeiten = GetCurrentScene()->Moeglichkeiten;
        script = (const char *[]){"Luthmilla","Polen","Bis bald",NULL};
        which = 0;
        arrivals = 2;
        StdDone();
        assert(which == 3 && townCount == 3 && SceneArgs.ReturnValue == GetLocScene(22)->EventNr);
        assert(GetMinute == 494 && P(L)->Known == 100 && !has(GetObjNrOfLocation(23),L));
        status(L);
        SetMinute(480);
        arrivals = 2;
        tcTheAlmighty(GetMinute);
        place(23);
        ACT(BUSINESS_TALK,"Luthmilla","Polen","Bis bald");
        assert(P(L)->Known == 120);
        status(L);
        ACT(LOOK,"ESC");
        ACT(BUSINESS_TALK,"ESC");
        TRACE("pass");
        return SCENE_THE_END;
    }
    go(0,0); go(4,4);
    waitHours = 2;
    ACT(WAIT,NULL);
    assert(!arrivals && has(GetObjNrOfLocation(4),L) && has(GetObjNrOfLocation(4),J));
    ACT(LOOK,"Umgebung","Leute","Luthmilla","Justin","Genug","Genug");
    ACT(BUSINESS_TALK,"doch nicht");
    status(L);
    assert(!knows(M,L) && !knows(M,J));
    if (before)
    {
        ACT(BUSINESS_TALK,"Luthmilla","Polizei","England","Polen","Bierut","Bis bald");
        status(L);
        assert(knows(M,L) && !has(M,L) && P(L)->Known == 200);
        ACT(BUSINESS_TALK,"Luthmilla","Polen","Bis bald");
        ACT(LOOK,"Leute","Luthmilla","Genug","Genug");
        status(L);
    }
    ACT(BUSINESS_TALK,"Justin","Blues","Jack Motart","Beruf","Polizei","Erfahrung",
        "Job...", "zu dritt", "zuviel", "Bis bald");
    status(J);
    assert(knows(M,J) && !has(M,J) && !join(M,J));
    ACT(BUSINESS_TALK,"Justin","Job...","zu zweit","Ok,","Bis bald");
    status(J);
    assert(has(M,J) && join(M,J) && !(P(J)->TalkBits & 1));
    ACT(LOOK,"Leute","Justin","Genug","Genug");
    go(0,0); go(0,48); go(0,3);
    hotel(0);
    grave();
    if (!before)
    {
        hotel(0);
        go(0,0); go(4,4);
        ACT(BUSINESS_TALK,"Luthmilla","Bis bald");
        status(L);
        assert(knows(M,L) && P(L)->Known == 50);
        go(0,0); go(0,48); go(0,3);
    }
    hotel(1);
    hotel(0);
    status(L);
    TRACE("pass");
    return SCENE_THE_END;
}
