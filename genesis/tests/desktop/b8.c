// Run PlayStory itself from the Profi new game. No injected saves, event flags or items.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "present/present_p.h"
#include "random_game.h"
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

#define TRACE(...) do { printf("B8\t"); printf(__VA_ARGS__); puts(""); } while (0)
#define M Person_Matt_Stuvysunt
#define J Person_Justin_White
#define K Building_Kiosk
#define PLAYER ((Player)dbGetObject(Player_Player_1))
#define ENV ((Environment)dbGetObject(Environment_TheClou))

static char *token, *saved;
static void next(void) { token = strtok_r(NULL, " ", &saved); }
static unsigned number(char prefix)
{
    if (!token || *token != prefix) {
        fprintf(stderr, "expected %c, got %s\n", prefix, token ? token : "EOF");
        abort();
    }
    unsigned n = atoi(token + 1);
    next();
    return n;
}

// Keep the original bounds/modulo. Control the two portable streams consumed
// during travel: GetStoryScene and tcMovePersons, in their actual call order.
// All other calls use a separate deterministic sequence; log their bounds.
static uint32_t rng = 0x9e3779b9, seed = 1;
static unsigned checks, moves, incidental, phase, running, native, strikes;
static unsigned movement[2];
static unsigned draw(unsigned lo, unsigned hi)
{
    assert(lo < hi);
    if (phase == 1) {
        assert(!lo && hi == 255);
        ++checks;
        return native ? rand() : gameDraw(&rng, 255);
    }
    if (phase == 2) {
        assert(!lo && hi==6);
        ++strikes;
        return native ? rand() : gameDraw(&rng, 6);
    }
    if (lo == 9802 && hi == 9859) {
        unsigned value = native ? rand() : gameDraw(&rng, 57);
        movement[moves++ % 2] = lo + value % 57;
        if (!(moves % 2) && (moves <= 60 || GetMinute % 60 == 0))
            TRACE("residents\t%u\t%u\t%u\t%u", GetMinute, movement[0], movement[1], moves);
        return value;
    }
    seed = seed * 1664525u + 1013904223u;
    unsigned value = native ? rand() : seed >> 1;
    if (running) {
        ++incidental;
        TRACE("other\t%u\t%u\t%u", lo, hi, lo + value % (hi - lo));
    }
    return value;
}
#define rand() draw(l_limit, u_limit)
#include "random/random.c"
#undef rand

static unsigned check(unsigned lo, unsigned hi)
{
    phase = 1;
    unsigned value = CalcRandomNr(lo, hi);
    phase = 0;
    return value;
}
static unsigned strike(unsigned lo, unsigned hi)
{
    phase = 2;
    unsigned value = CalcRandomNr(lo, hi);
    phase = 0;
    return value;
}
#define CalcRandomNr(lo,hi) check(lo,hi)
#define tcPlaySound() do { if (native) tcPlaySound(); } while(0)
#include "gameplay/gp.c"
#undef tcPlaySound
#undef CalcRandomNr

static void state(const char *tag)
{
    Building b = dbGetObject(K);
    TRACE("%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%08x\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",
        tag, GetLocation, (unsigned)GetCurrentScene()->EventNr >> 18, GetDay, GetMinute, PLAYER->Money,
        checks, moves, rng, ENV->MattHasHotelRoom, ENV->MattHasIdentityCard, !!has(M,Car_Fiat_Topolino_1940),
        !!has(M,K), b->Exactlyness, b->Strike, has(M,Loot_Ring_des_Abtes) ? hasGet(M,Loot_Ring_des_Abtes) : 0,
        PLAYER->NrOfBurglaries, !!join(M,J), !!joined_by(M,J), !!has(M,Tool_Brecheisen), incidental, strikes);
}
static void finish(void)
{
    assert(!token);
    state("final");
    TRACE("contacts\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",
          !!knows(M,Person_Ben_Riggley), !!knows(M,Person_Dan_Stanford), !!knows(M,Person_John_Gludo),
          !!knows(M,Person_Jim_Danner), !!knows(M,Person_Herbert_Briggs), !!knows(M,Person_Eric_Pooly),
          !!knows(M,Person_Frank_Maloya), !!join(M,Person_Frank_Maloya), !!joined_by(M,Person_Frank_Maloya));
    printf("B8\thistory");
    for (unsigned i=0;i<film->AmountOfScenes;++i) {
        struct Scene *s = &film->gameplay[i];
        if (s->Geschehen) printf("\t%u:%u",(unsigned)s->EventNr >> 18, s->Geschehen);
    }
    puts("");
    TRACE("pass");
}

static ubyte selectBubble(LIST *items, unsigned active, const char *func)
{
    unsigned n = GetNrOfNodes(items);
    assert(n);
    int menu = NODE_NAME(LIST_HEAD(items))[0] == '*';
    if (!menu) return 0;
    unsigned pick = n;
    printf("B8\tmenu\t%s\t%u", func, active);
    for (unsigned i=0;i<n;++i) {
        NODE *node = GetNthNode(items,i);
        printf("\t%s",NODE_NAME(node));
        if (token && *token == ':' && strstr(NODE_NAME(node),token+1)) pick = i;
        if (!strcmp(func,"DoneTaxi") && i+1<n && *token=='t' && OL_NR(node)==atoi(token+1)+1) pick=i;
    }
    puts("");
    if (!strcmp(token,"cancel")) pick = GET_OUT;
    else if (*token=='p') pick = atoi(token+1);
    if (pick>=n && pick!=GET_OUT) { fprintf(stderr,"unexpected choice: %s\n",token); abort(); }
    TRACE("pick\t%s\t%u",token,pick);
    next();
    return pick;
}
static ubyte say(uint32_t text, ubyte active, uword portrait, char *key)
{
    TRACE("say\t%u\t%u\t%u\t%s",GetLocation,GetMinute,portrait,key);
    return Say(text,active,portrait,key);
}
static ubyte sheet(uint32_t id, const char *key, void (*init)(uint32_t, LIST *, LIST *))
{
    TRACE("sheet\t%u\t%s",id,key);
    LIST *labels = txtGoKey(PRESENT_TXT, (char *)key), *data = CreateList(0);
    init(id,data,labels);
    RemoveList(data);
    RemoveList(labels);
    return 1;
}
static unsigned indexGo, hours;
static ubyte town(unsigned mask)
{
    state("town");
    printf("B8\tactions\t%u\t%u\t%s",GetLocation,mask,token);
    LIST *l=GetCurrentScene()->std_succ;
    unsigned n=l ? GetNrOfNodes(l) : 0;
    indexGo=n;
    for (unsigned i=0;i<n;++i) {
        unsigned id=((struct TCEventNode *)GetNthNode(l,i))->EventNr;
        unsigned dest=GetScene(id)->LocationNr;
        printf("\t%u",dest);
        if (*token=='g' && dest==atoi(token+1)) indexGo=i;
    }
    puts("");
    if (GetLocation==4) {
        hasAll(GetObjNrOfLocation(4), OLF_INCLUDE_NAME, Object_Person);
        printf("B8\tpub");
        for (NODE *p=LIST_HEAD(ObjectList); NODE_SUCC(p);p=(NODE *)NODE_SUCC(p))
            printf("\t%s",NODE_NAME(p));
        puts("");
    }
    if (!strncmp(token,"end",3)) {
        assert(atoi(token+3)==GetLocation);
        next(); finish(); exit(0);
    }
    unsigned action;
    if (*token=='g') { assert(indexGo<n); action=0; }
    else if (!strcmp(token,"watch")) action=4;
    else if (*token=='w') { hours=atoi(token+1); assert(hours && hours<=16); action=1; }
    else if (!strcmp(token,"talk")) action=2;
    else if (!strcmp(token,"look")) action=3;
    else if (!strcmp(token,"plan")) action=5;
    else if (!strcmp(token,"calltaxi")) action=6;
    else if (!strcmp(token,"phone")) action=7;
    else if (!strcmp(token,"info")) action=8;
    else { fprintf(stderr,"unexpected action %s\n",token); abort(); }
    assert(mask & (1u<<action));
    next();
    return action;
}
static unsigned closed(void)
{
    state("closed");
    return INP_LBUTTONP;
}
static ubyte org(unsigned mask)
{
    unsigned choice=number('o');
    assert(mask & (1u<<choice));
    TRACE("org\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",GetMinute,mask,choice,
          Organisation.BuildingID,Organisation.CarID,Organisation.DriverID,
          Organisation.GuyCount,Organisation.PlacesInCar);
    return choice;
}

#define Bubble(items, active, ...) selectBubble(items, active, __func__)
#include "dialog/dialog.c"
#define Say(...) say(__VA_ARGS__)
#define Present(id, key, init) sheet(id,key,init)
#define inpDelay(...) ((void)0)
#define gfxChangeColors(...) ((void)0)
#define PlayAnim(...) ((void)0)
#include "dialog/talkappl.c"
#define inpWaitFor(...) INP_LBUTTONP
#define GetExtBubbleActionInfo() 0
#define tcPlayStreetSound() ((void)0)
#define CalcRandomNr(lo,hi) strike(lo,hi)
#include "scenes/invest.c"
#undef CalcRandomNr
#undef tcPlayStreetSound
#undef GetExtBubbleActionInfo
#undef inpWaitFor
#define Menu(...) indexGo
#define inpWaitFor(...) (--hours ? INP_TIME : INP_LBUTTONP)
#include "scenes/scenes.c"
#undef inpWaitFor
#undef Menu
#include "story/story.c"
#include "scenes/tools.c"
#define Menu(menu, mask, ...) org(mask)
#include "organisa/organisa.c"
#undef Menu
#define Menu(menu, mask, ...) town(mask)
#define inpWaitFor(...) closed()
#include "gameplay/gp_app.c"
#include "scenes/done.c"
#undef Menu
#undef inpWaitFor
#include "scenes/evidence.c"
#undef PlayAnim
#undef gfxChangeColors
#undef inpDelay
#undef Present
#undef Say
#undef Bubble

static ubyte replay(void);
#define plOpen(id, mode, file) ((*(file) = dskOpen("job.pln", "r", 0)), PLANING_OPEN_OK)
#define Menu(...) replay()
#define plSay(message, person) TRACE("player\t%u\t%s",PD.timer,message)
#include "planing/player.c"
#undef plSay
#undef Menu
#undef plOpen
static ubyte replay(void)
{
    state("job");
    while(!PD.ende) { assert(PD.timer < 300); plPlayerAction(); }
    TRACE("replay\t%u\t%u\t%u",PD.timer,Search.EscapeBits,PD.realTime);
    return GET_OUT;
}

static void (*done[256])(void);
static void visit(void)
{
    struct Scene *s=GetCurrentScene();
    state("begin");
    done[s-film->gameplay]();
    state("done");
    if (GetLocation==75) {
        Building train=dbGetObject(Building_Postzug);
        TRACE("train\t%u\t%u\t%u\t%u", !!has(M,Building_Postzug), train->Exactlyness,
              train->Strike, !!taxi(M,GetObjNrOfLocation(75)));
    }
    if (PLAYER->NrOfBurglaries || SceneArgs.ReturnValue==SCENE_FAHNDUNG)
        TRACE("loot\t%u\t%u\t%u\t%u\t%u\t%u", has(M,Loot_Geld) ? hasGet(M,Loot_Geld) : 0,
              PLAYER->Money, PLAYER->MattsPart, PLAYER->StolenMoney, PLAYER->MyStolenMoney, Search.EscapeBits);
    TRACE("depart\t%u\t%u\t%u\t%u",(unsigned)s->EventNr>>18,s->Dauer,
          (unsigned)SceneArgs.ReturnValue>>18,s->Geschehen);
    if (s->LocationNr==-1) {
        taxiAll(M,OLF_NORMAL,Object_Location);
        printf("B8\ttaxis");
        for (NODE *p=LIST_HEAD(ObjectList); NODE_SUCC(p);p=(NODE *)NODE_SUCC(p))
            printf("\t%u",((Location)OL_DATA(p))->LocationNr);
        puts("");
    }
}
static uint32_t probe(void)
{
    setbuf(stdout,NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage()==TXT_LANG_GERMAN);
    Config.VoiceVolume=0;
    assert(film->AmountOfScenes<=256);
    for (unsigned i=0;i<film->AmountOfScenes;++i) {
        done[i]=film->gameplay[i].Done;
        film->gameplay[i].Done=visit;
    }
    TRACE("script\t%s",getenv("B8"));
    token=strtok_r(getenv("B8")," ", &saved);
    if (!strcmp(token,"native")) {
        native=1;
        rng=0;
        srand(1);
        next();
    }
    running=1;
    seed=1;
    unsigned result=PlayStory();
    assert(result==SCENE_NEW_GAME && !strcmp(token,"restart"));
    next(); finish();
    return SCENE_THE_END;
}
