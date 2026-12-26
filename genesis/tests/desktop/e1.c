// German Profi SDL: run the real scene loop from an isolated ninth result.
// Script replies, draws and the final two plPlayer results; trace dialogue
// and Present in place of waiting for the interactive UI.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "present/present_p.h"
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

#define M Person_Matt_Stuvysunt
#define ENV ((Environment)dbGetObject(Environment_TheClou))
#define TRACE(...) do { printf("E1\t"); printf(__VA_ARGS__); puts(""); } while (0)
static int love, family, crown, success, choice, info, waitHour;
static unsigned go, guest, later;
static unsigned draw(unsigned lo, unsigned hi)
{
    if (!lo && hi==10) {
        static const unsigned rolls[]={6,7,0,9,1};
        assert(guest<sizeof rolls/sizeof *rolls);
        TRACE("roll\t%u",rolls[guest]);
        return rolls[guest++];
    }
    if (lo==180 && hi==300) TRACE("action\t%u",GetMinute);
    return 0;
}
#define rand() draw(l_limit,u_limit)
#include "random/random.c"
#undef rand

static ubyte speech(uint32_t file, uword portrait, char *key)
{
    LIST *lines=txtGoKey(file,key);
    assert(GetNrOfNodes(lines));
    RemoveList(lines);
    TRACE("say\t%u\t%u\t%u\t%s\t%u",GetLocation,GetMinute,portrait,key,file==STORY_1_TXT);
    return !strcmp(key,"ST_18_MATT_0") ? family : choice;
}
static ubyte sheet(uint32_t id, const char *key, void (*init)(uint32_t, LIST *, LIST *))
{
    LIST *labels=txtGoKey(PRESENT_TXT,(char *)key), *data=CreateList(0);
    init(id,data,labels);
    Building b=dbGetObject(id);
    TRACE("sheet\t%u\t%u\t%u\t%u",id,b->Exactlyness,b->Strike,!!has(M,id));
    RemoveList(data);
    RemoveList(labels);
    return 1;
}
static ubyte selectMenu(unsigned mask)
{
    unsigned loc=GetLocation;
    TRACE("menu\t%u\t%u\t%u\t%u",loc,mask,GetDay,GetMinute);
    if (mask==46) return info++ ? 1+(info%3) : 5;
    if (mask==127) {
        static const unsigned actions[]={5,2,6};
        assert(later < 3);
        return actions[later++];
    }
    if (mask==15) return 3;
    assert(mask==GO || mask==(GO|WAIT));
    if (loc==3 && !waitHour++) return 1;
    unsigned next = loc==3 ? 0 : loc==0 ? 8 : loc==61 ? 62 :
                    loc==1 && !GetScene(SCENE_TERROR)->Geschehen ? 51 : 8;
    LIST *l=GetCurrentScene()->std_succ;
    for (go=0; go<GetNrOfNodes(l); ++go) {
        unsigned id=((struct TCEventNode *)GetNthNode(l,go))->EventNr;
        if (GetScene(id)->LocationNr==next) return 0;
    }
    abort();
}
static ubyte ride(LIST *items)
{
    unsigned dest=GetScene(SCENE_TERROR)->Geschehen ? 61 : 1;
    unsigned n=GetNrOfNodes(items)-1;
    assert(n==1+love);
    for (unsigned i=0;i<n;++i)
        if (OL_NR(GetNthNode(items,i))==dest+1) {
            TRACE("ride\t%u\t%u\t%u",n,dest,GetMinute);
            return i;
        }
    abort();
}
static int finalJob(unsigned id)
{
    TRACE("job\t%u\t%u\t%u",id,Organisation.GuyCount,Organisation.DriverID);
    if (id==Building_Tower_of_London && crown) hasSet(M,Loot_Kronjuwelen);
    if (id==Building_Starford_Kaserne) Search.KaserneOk=success;
    return 1;
}

#define Say(file,active,portrait,key) speech(file,portrait,key)
#define Present(id,key,init) sheet(id,key,init)
#define inpDelay(...) ((void)0)
#define inpWaitFor(...) INP_LBUTTONP
#define gfxChangeColors(...) ((void)0)
#define PlayAnim(...) ((void)0)
#define Menu(...) go
#define Bubble(...) 6
#include "scenes/scenes.c"
#undef Bubble
#undef Menu
#define Menu(items,mask,...) selectMenu(mask)
#define Bubble(items,...) ride(items)
#include "scenes/done.c"
#include "gameplay/gp_app.c"
#define plPlayer(id,...) finalJob(id)
#include "story/story.c"
#undef plPlayer

static void (*done[256])(void);
static void visit(void)
{
    struct Scene *s=GetCurrentScene();
    done[s-film->gameplay]();
    TRACE("done\t%u\t%u\t%u\t%u\t%u\t%u",(unsigned)s->EventNr>>18,
          (unsigned)SceneArgs.ReturnValue>>18,GetDay,GetMinute,s->Dauer,!!has(M,Car_Jaguar_XK_1950));
}
static uint32_t probe(void)
{
    setbuf(stdout,NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage()==TXT_LANG_GERMAN);
    Config.VoiceVolume=0;
    SetCurrentScene(GetLocScene(3));
    SetLocation(3);
    const char *mode=getenv("E1");
    if (!strcmp(mode,"special")) {
        tcPoliceInfoTower();
        assert(SceneArgs.ReturnValue==SCENE_POLICE);
        ENV->Present=1;
        tcPoliceInfoTower();
        assert(SceneArgs.ReturnValue==SCENE_WATLING);
        hasSetP(M,Loot_Dokument,0);
        tcCheckForDowning();
        assert(!has(M,Loot_Dokument));
        SetLocation(49);
        unsigned ids[]={9844,9824,9822,9825,9814,9840,9846,9805,9823,9847};
        for (unsigned i=0;i<sizeof ids/sizeof *ids;++i) {
            livesInSet(London_London_1,ids[i]);
            knowsSet(M,ids[i]);
        }
        tcDoneBirthday();
        for (unsigned i=0;i<sizeof ids/sizeof *ids;++i)
            if (has(ids[i],Location_Walrus)) TRACE("guest\t%u",ids[i]);
        tcDoneRaidInWalrus();
        assert(SceneArgs.ReturnValue==SCENE_POLICE);
        tcDoneDartJager();
        assert(SceneArgs.ReturnValue==SCENE_NEW_GAME);
        choice=1;
        tcDoneDartJager();
        assert(SceneArgs.ReturnValue==SCENE_POLICE);
        ENV->MattHasIdentityCard=1;
        tcDoneRaidInWalrus();
        assert(SceneArgs.ReturnValue==SCENE_HOTEL_ROOM);
        tcDoneDartJager();
        assert(SceneArgs.ReturnValue==SCENE_POLICE);
        tcDoneGludoAsSailor();
        assert(SceneArgs.ReturnValue==SCENE_HOLLAND_STR);
        choice=0;
        tcDoneGludoAsSailor();
        assert(SceneArgs.ReturnValue==SCENE_NEW_GAME);
        ((Player)dbGetObject(Player_Player_1))->Money=0;
        assert(tcIsDeadlock());
    } else {
        love=strcmp(mode,"solo")!=0;
        family=!strcmp(mode,"family");
        crown=love;
        success=strcmp(mode,"fail")!=0;
        ENV->MattIsInLove=love;
        ENV->FirstTimeInSouth=1;
        hasSet(M,Car_Jaguar_XK_1950);
        if (love) hasSet(M,Loot_Koffer);
        film->StartScene=SCENE_HOTEL_ROOM;
        SetDay(713518);
        assert(film->AmountOfScenes<=256);
        for (unsigned i=0;i<film->AmountOfScenes;++i) {
            struct Scene *s=&film->gameplay[i];
            unsigned id=s->EventNr;
            if (id==SCENE_HOTEL_ROOM || id==SCENE_FAHNDUNG || id==SCENE_8TH_BURG ||
                id==SCENE_1ST_BURG || id==SCENE_2ND_BURG || id==SCENE_3RD_BURG ||
                id==SCENE_4TH_BURG || id==SCENE_5TH_BURG || id==SCENE_6TH_BURG ||
                id==SCENE_7TH_BURG || id==SCENE_MORNING || id==SCENE_CALL_BRIGGS ||
                id==SCENE_AGENT || id==SCENE_CALL_FROM_POOLY || id==SCENE_GLUDO_SAILOR ||
                id==SCENE_DANNER || id==SCENE_MAMI_CALLS || id==SCENE_FST_MEET_BRIGGS ||
                id==46399488 || id==21233664 || (love && id==SCENE_WALK_WITH))
                s->Geschehen=1;
            done[i]=s->Done;
            s->Done=visit;
        }
        assert(PlayStory()==SCENE_NEW_GAME);
    }
    TRACE("pass");
    return SCENE_THE_END;
}
