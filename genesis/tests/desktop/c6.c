// C6 extension of C1 / C5: follow the player into evidence, story and trade.
// Input hooks follow desktop/b5.c, desktop/kiosk.c and the B8 PlayStory probe.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "planing/planer.h"
#include "present/present_p.h"
#include "random_game.h"
#undef NDEBUG
#include <assert.h>

static uint32_t probe(void);
extern ubyte TeamMood;
#define Menu(...) 0
#define PlayStory() probe()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

#define TRACE(...) do { printf("C1\t"); printf(__VA_ARGS__); puts(""); } while (0)
#define M Person_Matt_Stuvysunt
#define K Building_Kiosk
#define FIAT Car_Fiat_Topolino_1940
#define P(id) ((Person)dbGetObject(id))
#define PLAYER ((Player)dbGetObject(Player_Player_1))
#define ENV ((Environment)dbGetObject(Environment_TheClou))
#define EVENT(n) ((unsigned)(n) >> 18)
#define SC EVENT(GetCurrentScene()->EventNr)
static char *script, *token;
static void next(void) { token = strtok_r(NULL, " ", &script); }
static unsigned number(char prefix)
{
    if (!token || *token != prefix) {
        fprintf(stderr, "expected %c, found %s\n", prefix, token ? token : "EOF");
        abort();
    }
    unsigned n = atoi(token + 1);
    next();
    return n;
}

// Make the story tests and the two movements per AddVTime reproducible across
// libc implementations, using the same draw schedule as the B8 reference.
static uint32_t rng = 0x9e3779b9, seed;
static unsigned checks, movements, moved[2], incidental, inStory;
static unsigned police, carChecks;
static const char *carMode;
static unsigned driver;
static unsigned draw(unsigned lo, unsigned hi)
{
    assert(lo < hi);
    if (inStory) {
        assert(!lo && hi == 255);
        ++checks;
        return gameDraw(&rng, hi);
    }
    if (lo == Person_Paul_O_Conner && hi == Person_Pere_Ubu + 1) {
        unsigned value = gameDraw(&rng, hi - lo);
        moved[movements++ % 2] = lo + value;
        return value;
    }
    seed = seed * 1664525u + 1013904223u;
    ++incidental;
    unsigned value = seed >> 1;
    if (police) {
        if (hi == 220 && (lo == 10 || lo == 20) && carMode)
            value = (!carChecks || !strcmp(carMode, "seize")) ? 0 : hi - lo - 1;
        TRACE("roll\t%u\t%u\t%u", lo, hi, lo + value % (hi - lo));
    }
    return value;
}
#define rand() draw(l_limit, u_limit)
#include "random/random.c"
#undef rand
static unsigned chance(unsigned lo, unsigned hi)
{
    inStory = 1;
    unsigned value = CalcRandomNr(lo, hi);
    inStory = 0;
    return value;
}
#define CalcRandomNr(lo, hi) chance(lo, hi)
#define tcPlaySound() ((void)0)
#include "gameplay/gp.c"
#undef tcPlaySound
#undef CalcRandomNr

static void state(const char *tag)
{
    Building b = dbGetObject(K);
    TRACE("%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%08x\t%u",
          tag, SC, GetLocation, GetDay, GetMinute, PLAYER->Money,
          ENV->MattHasHotelRoom, ENV->MattHasIdentityCard, !!has(M, FIAT), !!has(M, K),
          b->Exactlyness, b->Strike, !!has(M, Tool_Brecheisen), PLAYER->JobOfferCount,
          P(M)->Popularity, PLAYER->NrOfBurglaries, PLAYER->MattsPart,
          checks, movements, rng, incidental);
}
static unsigned value(unsigned id)
{
    return has(M,id) ? hasGet(M,id) : 0;
}
static void wallet(const char *tag)
{
    TRACE("wallet\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u", tag, PLAYER->Money,
          PLAYER->StolenMoney, PLAYER->MyStolenMoney, PLAYER->MattsPart,
          value(Loot_Geld), value(Loot_Zigarren), P(Person_Frank_Maloya)->Known,
          P(Person_Eric_Pooly)->Known, P(Person_Helen_Parker)->Known);
}
static void person(const char *phase, unsigned id)
{
    Person p = P(id);
    unsigned keys[] = {Ability_Autos, Ability_Schloesser, Ability_Sprengstoff, Ability_Safes,
                       Ability_Elektronik, Ability_Aufpassen, Ability_Kampf};
    printf("C1\tperson\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u", phase,id,
           p->KnownToPolice,p->Known,p->Panic,p->Health,!!join(M,id),!!joined_by(M,id),!!remember(M,id));
    for (unsigned i = 0; i < 7; ++i) {
        unsigned k = keys[i];
        printf("\t%d:%d", has(id,k) ? (int)hasGet(id,k) : -1,
               learned(id,k) ? (int)learnedGet(id,k) : -1);
    }
    puts("");
}

static void snapshot(const char *tag)
{
    state(tag);
    wallet(tag);
    printf("C1\thistory");
    for (unsigned i = 0; i < film->AmountOfScenes; ++i) {
        struct Scene *s = &film->gameplay[i];
        if (s->Geschehen) printf("\t%u:%u", EVENT(s->EventNr), s->Geschehen);
    }
    printf("\nC1\ttaxis");
    taxiAll(M, OLF_NORMAL, Object_Location);
    for (NODE *p = LIST_HEAD(ObjectList); NODE_SUCC(p); p = NODE_SUCC(p))
        printf("\t%u", ((Location)OL_DATA(p))->LocationNr);
    printf("\nC1\ttools");
    hasAll(M, OLF_NORMAL, Object_Tool);
    for (NODE *p = LIST_HEAD(ObjectList); NODE_SUCC(p); p = NODE_SUCC(p))
        printf("\t%u", (unsigned)OL_NR(p));
    printf("\nC1\tloot");
    hasAll(M, OLF_NORMAL, Object_Loot);
    for (NODE *p = LIST_HEAD(ObjectList); NODE_SUCC(p); p = NODE_SUCC(p))
        printf("\t%u:%u", (unsigned)OL_NR(p), (unsigned)hasGet(M, OL_NR(p)));
    printf("\nC1\tbuildings");
    hasAll(M, OLF_NORMAL, Object_Building);
    for (NODE *p = LIST_HEAD(ObjectList); NODE_SUCC(p); p = NODE_SUCC(p)) {
        Building b = OL_DATA(p);
        printf("\t%u:%u:%u:%u", (unsigned)OL_NR(p), b->Exactlyness, b->Strike, !!remember(M,OL_NR(p)));
    }
    printf("\nC1\tcontacts");
    for (unsigned i = M; i <= Person_Pere_Ubu; ++i)
        if (knows(M,i) || has(M,i) || join(M,i) || joined_by(M,i) || remember(M,i))
            printf("\t%u:%u%u%u%u%u%u%u:%u:%u", i, !!knows(M,i), !!has(M,i), !!join(M,i),
                   !!joined_by(M,i), !!remember(M,i), !!has(i,Ability_Autos),
                   !!livesIn(London_London_1,i), P(i)->Known, P(i)->TalkBits);
    puts("");
    printf("C1\tstock");
    for (unsigned i=1;i<=27;i++) if (has(Person_Marc_Smith,i)) printf("\t%u",i);
    for (unsigned i=9501;i<=9528;i++) if (has(Person_Mary_Bolton,i)) printf("\t%u",i);
    printf("\nC1\tlondon");
    for (unsigned i=M;i<=Person_Pere_Ubu;i++) if (livesIn(London_London_1,i)) printf("\t%u",i);
    puts("");
    printf("C1\tresidents");
    for (unsigned i=M;i<=Person_Pere_Ubu;i++) {
        hasAll(i,OLF_NORMAL,Object_Location);
        for (NODE *p=LIST_HEAD(ObjectList); NODE_SUCC(p); p=NODE_SUCC(p))
            printf("\t%u:%u",i,((Location)OL_DATA(p))->LocationNr);
    }
    puts("");
    for (unsigned i = 1; i <= 27; ++i) {
        if (!has(M,i) && !remember(M,i) && i != FIAT) continue;
        Car c = dbGetObject(i);
        TRACE("car\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u", i, !!has(M,i),
              !!has(Person_Marc_Smith,i), !!remember(M,i), c->PlacesInCar, c->State,
              c->MotorState, c->BodyWorkState, c->TyreState, c->ColorIndex, c->Strike);
    }
}

static void finish(void)
{
    assert(!token);
    snapshot("end");
    if (driver && GetLocation == 3 && SC == 8) {
        person("saved",M);
        person("saved",driver);
        tcSaveTheClou(1);
        TRACE("saved\t%u\t%u\t%u\t%u\t%u",driver,EVENT(PLAYER->CurrScene),
              PLAYER->CurrLocation,PLAYER->CurrDay,PLAYER->CurrMinute);
    }
    TRACE("pass");
    exit(0);
}

static ubyte selectBubble(LIST *items, const char *func)
{
    unsigned n = GetNrOfNodes(items);
    assert(n);
    if (*NODE_NAME(LIST_HEAD(items)) != '*') {
        if (!strcmp(func, "plPlayer") || !strcmp(func, "tcDealerSays") || !strcmp(func,"tcATraitor")) {
            printf("C1\ttext\t%s",func);
            for (unsigned i = 0; i < n; ++i) printf("\t%s", NODE_NAME(GetNthNode(items,i)));
            puts("");
        }
        return 0;
    }
    assert(token);
    unsigned pick = n;
    printf("C1\tmenu\t%s\t%s", func, token);
    for (unsigned i = 0; i < n; ++i) {
        NODE *p = GetNthNode(items, i);
        printf("\t%s", NODE_NAME(p));
        if (*token == ':' && strstr(NODE_NAME(p),token+1)) pick = i;
        if (*token == 't' && !strcmp(func,"DoneTaxi") && i+1 < n && OL_NR(p) == atoi(token+1)+1) pick = i;
        if (*token == 'i' && i+1 < n && OL_NR(p) == atoi(token+1)) pick = i;
    }
    puts("");
    if (*token == 'p') pick = atoi(token+1);
    if (!strcmp(token, "cancel")) pick = GET_OUT;
    assert(pick < n || pick == GET_OUT);
    TRACE("pick\t%u", pick);
    next();
    return pick;
}
static ubyte say(uint32_t text, ubyte active, uword portrait, char *key)
{
    TRACE("say\t%u\t%u\t%s", SC, GetMinute, key);
    ubyte answer = Say(text, active, portrait, key);
    if (!strcmp(key,"SAILOR_MATT_1") || !strcmp(key,"DEALER_ANSWER"))
        TRACE("answer\t%s\t%u",key,answer);
    return answer;
}
static ubyte sheet(uint32_t id, const char *key, void (*init)(uint32_t, LIST *, LIST *))
{
    TRACE("sheet\t%u\t%s", id, key);
    LIST *labels = txtGoKey(PRESENT_TXT, (char *)key), *data = CreateList(0);
    init(id, data, labels);
    RemoveList(data);
    RemoveList(labels);
    return 1;
}

static unsigned goIndex;
static ubyte town(unsigned mask)
{
    assert(token);
    if (!strncmp(token,"end",3)) {
        assert(atoi(token+3) == GetLocation);
        next();
        finish();
    }
    unsigned action = 0;
    if (*token == 'g') {
        LIST *l = GetCurrentScene()->std_succ;
        unsigned n = GetNrOfNodes(l);
        for (goIndex = 0; goIndex < n; ++goIndex) {
            unsigned id = ((struct TCEventNode *)GetNthNode(l,goIndex))->EventNr;
            if (GetScene(id)->LocationNr == atoi(token+1)) break;
        }
        assert(goIndex < n);
    } else if (!strcmp(token, "talk")) action = 2;
    else if (!strcmp(token, "watch")) action = 4;
    else if (!strcmp(token, "plan")) {
        action = 5;
        snapshot("request");
    } else abort();
    TRACE("town\t%u\t%u\t%u\t%u\t%s", SC, GetLocation, GetMinute, mask, token);
    assert(mask & (1u << action));
    next();
    return action;
}
static ubyte org(unsigned mask)
{
    unsigned choice = number('o');
    assert(choice < 8 && (mask & (1u << choice)));
    TRACE("org\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%u\t%u\t%08x", GetMinute, mask, choice,
          Organisation.BuildingID, Organisation.CarID, Organisation.DriverID, Organisation.GuyCount,
          Organisation.PlacesInCar, tcCalcMattsPart(), !!remember(M,Organisation.BuildingID),
          !!remember(M,Organisation.CarID), rng);
    return choice;
}

static unsigned steps, direction;
static ubyte editor(const char *func, unsigned mask)
{
    unsigned choice = number('e');
    assert(choice < 10 && (mask & (1u << choice)));
    TRACE("edit\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%08x", func, choice, GetMinute,
          Planing_BldId, CurrentPerson, GetMaxTimer(plSys), PlanChanged, rng);
    if ((!strcmp(func, "plAction") || !strcmp(func, "plActionWait")) && !choice) {
        assert(token);
        switch (*token) {
        case 'u': direction = INP_UP; break;
        case 'd': direction = INP_DOWN; break;
        case 'l': direction = INP_LEFT; break;
        case 'r': direction = INP_RIGHT; break;
        default: abort();
        }
        steps = number(*token);
    }
    return choice;
}
static unsigned press(void)
{
    if (!steps) return INP_LBUTTONP;
    --steps;
    return direction;
}
static ubyte replay(unsigned mask);
#define Bubble(items, ...) selectBubble(items, __func__)
#include "dialog/dialog.c"
#define Say(...) say(__VA_ARGS__)
#define Present(id, key, init) sheet(id, key, init)
#define inpDelay(...) ((void)0)
#define gfxChangeColors(...) ((void)0)
#define PlayAnim(...) ((void)0)
#include "dialog/talkappl.c"
#define Menu(...) goIndex
#include "scenes/scenes.c"
#undef Menu
#define inpWaitFor(...) INP_TIME
#define GetExtBubbleActionInfo() 0
#define tcPlayStreetSound() ((void)0)
#include "scenes/invest.c"
#undef tcPlayStreetSound
#undef GetExtBubbleActionInfo
#undef inpWaitFor
#include "story/story.c"
#include "scenes/tools.c"
#include "scenes/cars.c"
static void policeTime(unsigned delta)
{
    TRACE("delay\t%u\t%u\t%u",GetDay,GetMinute,delta);
    AddVTime(delta);
}
static void trails(unsigned id, int32_t *t, unsigned total)
{
    TRACE("trails\t%u\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%u",id,
          t[0],t[1],t[2],t[3],t[4],t[5],t[6],total);
    person("input",id);
    tcPersonLearns(id);
    person("learn",id);
}
static int recognized(Car c, int time)
{
    int result = tcIsCarRecognised(c,time);
    TRACE("carCheck\t%u\t%u\t%d\t%d\t%d",++carChecks,c->Strike,time,tcGetCarStrike(c),result);
    return result;
}
#define AddVTime(n) policeTime(n)
#define tcPersonLearns(id) trails(id,MyEvidence[i],totalEvidence[i])
#define tcIsCarRecognised(c,t) recognized(c,t)
#define sndPlayFX(fx) TRACE("chase\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%u",timeLeft,wayType,length,unrealSpeed,policeSpeed[wayType],i,j,Search.TimeOfAlarm)
#include "scenes/evidence.c"
#undef sndPlayFX
#undef tcIsCarRecognised
#undef tcPersonLearns
#undef AddVTime
static int recordBid(Person d, unsigned id, unsigned price, int pct, int match)
{
    int amount = tcGetDealerOffer(price,pct);
    if (match) TRACE("offer\t%u\t%u\t%u\t%d\t%d\t%u",dbGetObjectNr(d),id,price,pct,amount,d->Known);
    return amount;
}
#undef tcGetDealerOffer
#define tcGetDealerOffer(v,pct) recordBid(dealer,OL_NR(n),v,pct,loot->Type==textNr)
#include "scenes/dealer.c"
#undef tcGetDealerOffer
#define Menu(items, mask, ...) org(mask)
#include "organisa/organisa.c"
#undef Menu
#define plMessage(key, flags) TRACE("message\t%s", key)
#define plSay(key, id) TRACE("notice\t%s\t%u", key, (unsigned)(id))
#define Menu(items, mask, ...) editor(__func__, mask)
#define inpWaitFor(...) press()
#include "planing/planer.c"
#include "planing/io.c"
#undef inpWaitFor
#undef Menu
static ubyte openJob(uint32_t id, ubyte mode, FILE **fh)
{
    state("picker");
    ubyte result = plOpen(id, mode, fh);
    TRACE("file\t%u\t%u\t%u", id, mode, result);
    return result;
}
#define plOpen(...) openJob(__VA_ARGS__)
#define Menu(items, mask, ...) replay(mask)
#include "planing/player.c"
#undef Menu
#undef plOpen
#undef plSay
#undef plMessage
static ubyte replay(unsigned mask)
{
    assert(mask & (1u << PLANING_PLAYER_ESCAPE));
    TRACE("live\t%u\t%u\t%u\t%u\t%u\t%u\t%u", PD.bldId, PD.maxTimer, PD.timer, mask,
          BurglarsNr, (unsigned)OL_NR(GetNthNode(PersonsList,0)), (unsigned)OL_NR(GetNthNode(PersonsList,1)));
    if (token && *token == 'f') {
        unsigned t = number('f');
        while (PD.timer < t && !PD.ende) plPlayerAction();
        assert(!PD.ende && PD.timer == t);
        TRACE("flight\t%u", t);
        return PLANING_PLAYER_ESCAPE;
    }
    while (!PD.ende) {
        assert(PD.timer < 3000);
        plPlayerAction();
    }
    for (unsigned i = 0; i < BurglarsNr; ++i) {
        TRACE("position\t%u\t%u\t%u\t%u\t%u", i, livGetXPos(Planing_Name[i]), livGetYPos(Planing_Name[i]),
              PD.bldObj->CarXPos + 8, PD.bldObj->CarYPos + 8);
        unsigned id = OL_NR(GetNthNode(PersonsList,i));
        TRACE("actor\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%d",id,
              Search.WalkTime[i],Search.WaitTime[i],Search.WorkTime[i],Search.KillTime[i],
              Search.SpotTouchCount[i],(int)GetP(P(id),take_RelId,dbGetObject(Loot_Geld)),
              (int)GetP(P(id),take_RelId,dbGetObject(Loot_Zigarren)));
    }
    police = 1;
    return GET_OUT;
}
static int32_t runJob(uint32_t id, uint32_t time, ubyte (*action)(uint32_t, uint32_t))
{
    person("start",M);
    driver = Organisation.DriverID;
    person("start",driver);
    int32_t ret = plPlayer(id, time, action);
    TRACE("search\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",Search.TimeOfAlarm,Search.CallCount,
          TeamMood,Organisation.DriverID,Organisation.CarID,!!has(M,Tool_Handschuhe),
          ((Building)dbGetObject(id))->GRate,((Building)dbGetObject(id))->Strike);
    TRACE("result\t%u\t%d\t%u\t%u\t%u\t%u\t%u\t%u", id, ret, PD.timer,
          Search.TimeOfBurglary, Search.EscapeBits, Search.WalkTime[0], Search.WaitTime[0], Search.WorkTime[0]);
    return ret;
}
static void advance(unsigned delta)
{
    unsigned day = GetDay, minute = GetMinute, before = movements;
    if (delta == 443 || delta == 27153) snapshot("selected");
    AddVTime(delta);
    assert((GetDay-day)*1440 + GetMinute-minute == delta && movements == before + 2);
    if (delta == 443 || delta == 27153) {
        TRACE("charge\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%08x", delta, day, minute,
              GetDay, GetMinute, moved[0], moved[1], rng);
        for (unsigned i = 0; i < 2; ++i) {
            hasAll(moved[i], OLF_NORMAL, Object_Location);
            TRACE("resident\t%u\t%u\t%d", moved[i], !!livesIn(London_London_1,moved[i]),
                  LIST_EMPTY(ObjectList) ? -1 : (int)((Location)OL_DATA(LIST_HEAD(ObjectList)))->LocationNr);
        }
    }
}
#define Menu(items, mask, ...) town(mask)
#define inpWaitFor(...) INP_LBUTTONP
#define AddVTime(n) advance(n)
#define plPlayer(...) runJob(__VA_ARGS__)
#include "gameplay/gp_app.c"
#include "scenes/done.c"
#undef plPlayer
#undef AddVTime
#undef inpWaitFor
#undef Menu
#undef PlayAnim
#undef gfxChangeColors
#undef inpDelay
#undef Present
#undef Say
#undef Bubble

static void (*done[256])(void);
static void visit(void)
{
    struct Scene *s = GetCurrentScene();
    TRACE("visit\t%u\t%u\t%u\t%u\t%u\t%u\t%u", SC, GetLocation, GetDay,
          GetMinute, PLAYER->Money, s->Geschehen, s->Dauer);
    if (s->EventNr == SCENE_FST_MEET_BRIGGS) snapshot("before");
    if (s->EventNr == SCENE_GLUDO_SAILOR) snapshot("sailor");
    if (s->EventNr == SCENE_HOTEL_ROOM && PLAYER->NrOfBurglaries) snapshot("room");
    done[s-film->gameplay]();
    if (s->EventNr == SCENE_FAHNDUNG) {
        police = 0;
        person("police",M);
        person("police",Organisation.DriverID);
        snapshot("investigated");
    }
    if (done[s-film->gameplay] == DoneDealer) snapshot("dealer");
    if (s->EventNr == SCENE_FST_MEET_BRIGGS) snapshot("reply");
    if (s->EventNr == SCENE_HOTEL_ROOM && SceneArgs.ReturnValue == SCENE_FAHNDUNG)
        snapshot("escape");
    TRACE("depart\t%u\t%u\t%u\t%u", SC, EVENT(SceneArgs.ReturnValue), GetDay, GetMinute);
}
static uint32_t probe(void)
{
    setbuf(stdout, NULL);
    carMode = getenv("C6_CAR");
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    if (getenv("C6_LOAD")) {
        driver = atoi(getenv("C6_LOAD"));
        assert(tcLoadIt(0));
        tcRefreshAfterLoad(1);
        assert(SceneArgs.ReturnValue == PLAYER->CurrScene);
        TRACE("loaded\t%u\t%u\t%u\t%u\t%u",driver,EVENT(SceneArgs.ReturnValue),
              PLAYER->CurrLocation,GetDay,GetMinute);
        SetCurrentScene(GetScene(SceneArgs.ReturnValue));
        SetLocation(PLAYER->CurrLocation);
        snapshot("restore");
        person("restored",M);
        person("restored",driver);
        TRACE("pass");
        exit(0);
    }
    assert(film->AmountOfScenes <= 256);
    for (unsigned i = 0; i < film->AmountOfScenes; ++i) {
        done[i] = film->gameplay[i].Done;
        film->gameplay[i].Done = visit;
    }
    TRACE("script\t%s", getenv("C1"));
    token = strtok_r(getenv("C1"), " ", &script);
    seed = 1;
    incidental = 0;
    unsigned result = PlayStory();
    assert(result == SCENE_NEW_GAME && token && !strcmp(token,"restart"));
    next();
    finish();
    return SCENE_THE_END;
}
