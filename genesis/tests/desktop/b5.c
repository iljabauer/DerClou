// Script Bubble selections in the real German Profi handlers, following the B4 probe.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "market.h"
#include "random_game.h"
#undef NDEBUG
#include <assert.h>

static uint32_t probe(void);
extern uword ActivPersonPictID;
#define Menu(...) 0
#define PlayStory() probe()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

#define M Person_Matt_Stuvysunt
#define J Person_Justin_White
#define R Person_Richard_Doil
#define B Person_Ben_Riggley
#define H Person_Herbert_Briggs
#define S Person_Marc_Smith
#define P(id) ((Person)dbGetObject(id))
#define PLAYER ((Player)dbGetObject(Player_Player_1))
#define LIVE(id) (!!livesIn(London_London_1,id))
#define TRACE(...) do { printf("B5\t"); printf(__VA_ARGS__); puts(""); } while (0)

static const char **script;
static unsigned which, exitIndex, wording, movements, checks, arrivals, timing;
static int expected = -1;
static unsigned seed = 1;
static uint32_t route;

// Keep CalcRandomNr's real bounds and modulo. The two movement draws are
// normally absent Ken. In the pub fixture the second draw brings Justin.
static unsigned draw(unsigned lo, unsigned hi)
{
    assert(lo < hi);
    if (lo == 9802 && hi == 9859)
    {
        unsigned id = route ? lo + gameDraw(&route, hi - lo) :
                      (arrivals && !--arrivals ? J : Person_Ken_Addison);
        if (timing) TRACE("move\t%u\t%u", GetMinute, id);
        ++movements;
        return id - lo;
    }
    if (lo == 0 && hi == 9 && timing == MAKE_CALL)
    {
        assert(expected >= 0 && expected <= 8 && movements == 2 && !checks);
        if (route) assert(gameDraw(&route,hi) == expected);
        ++checks;
        TRACE("line\t%u\t%d", GetMinute, expected);
        return expected;
    }
    seed = seed * 1664525u + 1013904223u;
    return seed >> 1;
}
#define rand() draw(l_limit, u_limit)
#include "random/random.c"
#undef rand

static ubyte selectBubble(LIST *list)
{
    unsigned n = GetNrOfNodes(list);
    assert(n);
    if (timing) assert(movements == (timing == MAKE_CALL ? 2 : 0));
    int menu = NODE_NAME(LIST_HEAD(list))[0] == '*';
    const char *pick = menu ? script[which++] : NULL;
    unsigned choice = menu ? n : 0;
    printf("B5\t%s\t%u\t%u", menu ? "menu" : "text", GetMinute, ActivPersonPictID);
    for (unsigned i = 0; i < n; ++i)
    {
        char *line = NODE_NAME(GetNthNode(list, i));
        printf("\t%s", line);
        if (pick && strstr(line, pick)) choice = i;
    }
    puts("");
    if (menu)
    {
        assert(pick);
        if (!strcmp(pick, "ESC")) choice = GET_OUT;
        else if (choice >= n) { fprintf(stderr, "missing option %s\n", pick); abort(); }
        TRACE("pick\t%u", choice);
    }
    return choice;
}

static ubyte sayKey(uint32_t text, ubyte active, uword portrait, char *key)
{
    TRACE("say\t%s", key);
    if (!strcmp(key,"PERS_ANZ") || !strcmp(key,"NEW_THEEF"))
        TRACE("offer-state\t%u\t%u", P(M)->Popularity, PLAYER->JobOfferCount);
    return Say(text, active, portrait, key);
}

#define Bubble(list, ...) selectBubble(list)
#define CalcRandomNr(lo, hi) (assert((lo)==0 && (hi)==6), wording++ % 6)
#include "dialog/dialog.c"
#undef CalcRandomNr
#define Say(...) sayKey(__VA_ARGS__)
#include "dialog/talkappl.c"
#define Menu(...) exitIndex
#include "scenes/scenes.c"
#undef Menu
#define Present(...) ((void)0)
#define inpDelay(...) ((void)0)
#include "story/story.c"
#undef inpDelay
#undef Present
#include "organisa/organisa.c"
#undef Say
#undef Bubble

// One full DoneHotelRoom -> StdDone -> MAKE_CALL -> StdDone -> GO visit.
static unsigned roomMenus;
static ubyte roomChoice(unsigned mask)
{
    assert(GetLocation == 3 && roomMenus < 2 && (mask & MAKE_CALL) && (mask & GO));
    TRACE("room-menu\t%u\t%u", GetMinute, mask);
    return roomMenus++ ? 0 : 7;
}
#define Menu(items, mask, ...) roomChoice(mask)
#include "gameplay/gp_app.c"
#undef Menu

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

static void status(unsigned id)
{
    TRACE("person\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u", id, LIVE(id),
          !!knows(M,id), !!has(M,id), !!join(M,id), !!joined_by(M,id), P(id)->Known,
          P(id)->TalkBits, P(M)->Popularity, PLAYER->JobOfferCount);
}

#define SCRIPT(...) (script = (const char *[]){__VA_ARGS__,NULL}, which = 0)
static void act(unsigned cmd, int roll, const char **choices)
{
    unsigned start = GetMinute, day = GetDay, money = PLAYER->Money;
    script = choices;
    which = checks = movements = 0;
    timing = cmd;
    expected = roll;
    assert(SceneArgs.Moeglichkeiten & cmd);
    TRACE("action\t%u\t%u\t%u\t%u", GetLocation, cmd, day, start);
    assert(!StdHandle(cmd));
    timing = 0;
    unsigned cost = (GetDay - day) * 1440 + GetMinute - start;
    TRACE("elapsed\t%u\t%u\t%u\t%u\t%u\t%u", cost, GetDay, GetMinute, checks,
          P(M)->Popularity, PLAYER->JobOfferCount);
    assert(!script[which] && movements == 2 && checks == (roll >= 0));
    assert(cost == (cmd == MAKE_CALL ? 4 : 7) && PLAYER->Money == money);
    tcPersonIsHere();
}
#define CALL(roll, ...) act(MAKE_CALL, roll, (const char *[]){__VA_ARGS__,NULL})
#define TALK(...) act(BUSINESS_TALK, -1, (const char *[]){__VA_ARGS__,NULL})

static void access(void)
{
    unsigned scenes = 0, phones = 0;
    for (unsigned i = 0; i < film->AmountOfScenes; ++i)
    {
        struct Scene *s = &film->gameplay[i];
        if (s->LocationNr < 0 || s->EventNr == SCENE_NEW_GAME) continue;
        ++scenes;
        if (!(s->Moeglichkeiten & MAKE_CALL)) continue;
        assert(s->LocationNr == 3 && s->Done == DoneHotelRoom);
        ++phones;
        TRACE("phone\t%d\t%u\t%u\t%u", s->LocationNr, (unsigned)s->EventNr,
              s->Moeglichkeiten, s->Dauer);
    }
    assert(scenes == 78 && phones == 1);
    SetEnabledChoices(GO | WAIT);
    place(3);
    assert(!(SceneArgs.Moeglichkeiten & MAKE_CALL));
    TRACE("access\t%u\t%u\t%u", scenes, phones, SceneArgs.Moeglichkeiten);
    SetEnabledChoices(GP_ALL_CHOICES_ENABLED);
    place(3);
    SetMinute(1438);
    CALL(-1, NULL);  // empty new-game address book; room access supplied by fixture
    assert(GetMinute == 2 && GetDay == 712891);
    PLAYER->Money = 23;
    place(48);
    tcDoneHotelReception();
    assert(knows(M,B) && LIVE(B) && SceneArgs.ReturnValue == SCENE_HOTEL_ROOM);
    place(3);
    CALL(-1, "Lieber");
    CALL(-1, "ESC");
    CALL(3, "Ben");
    assert(P(M)->Popularity == 50);
    CALL(8, "Ben", "Beruf", "Bis bald");
    status(B);
    assert(P(M)->Popularity == 55 && !join(M,B));
    place(4);
    SCRIPT("Na dann");
    tcDoneMeetBriggs();
    assert(which == 1 && knows(M,H) && !LIVE(H));
    place(3);
    CALL(-1, "Herbert");
    status(H);
    assert(P(M)->Popularity == 55 && !PLAYER->JobOfferCount);
    SCRIPT("Lieber");
    movements = checks = 0;
    timing = MAKE_CALL;
    DoneHotelRoom();
    timing = 0;
    assert(GetMinute == 26 && movements == 2 && !checks && roomMenus == 2 && which == 1);
    assert(SceneArgs.ReturnValue == GetLocScene(0)->EventNr);
}

static void offers(void)
{
    SetMinute(660); // Justin's first preference is the pub until 12:00 inclusive.
    place(4);
    arrivals = 2;
    tcTheAlmighty(GetMinute);
    assert(has(GetObjNrOfLocation(4),J));
    tcPersonIsHere();
    route = 0x3ff8607a; // cartridge xorshift32 sequence from the first Talk
    TALK("Justin","Blues","Bis bald");
    status(J);
    assert(knows(M,J) && P(J)->Known == 30 && !has(M,J) && !join(M,J));
    TALK("Richard","Job...", "zu viert", "zuviel", "Bis bald");
    status(R);
    assert(knows(M,R) && !join(M,R) && P(R)->Known == 112);
    go(0,0); go(0,48); go(0,3);
    tcChooseGuys(); // no one recruited
    CALL(3, "Justin");
    status(J);
    assert(P(M)->Popularity == 70 && PLAYER->JobOfferCount == 1);
    CALL(0, "Justin","Job...","zu dritt","zuviel","Bis bald");
    status(J);
    assert(P(J)->Known == 24 && !has(M,J) && !join(M,J) && PLAYER->JobOfferCount == 2);
    CALL(8, "Justin","Job...","zu zweit","Ok,","Bis bald");
    status(J);
    assert(has(M,J) && join(M,J) && !joined_by(M,J) && !(P(J)->TalkBits & 1));
    CALL(1, "Justin","Erfahrung","Bis bald");
    status(J);
    assert(P(M)->Popularity == 105 && PLAYER->JobOfferCount == 3);
    CALL(2, "Richard","Job...","zu viert","zuviel","Job...","zu dritt","Ok,","Bis bald");
    status(R);
    assert(P(R)->Known == 90 && join(M,R) && !joined_by(M,R));
    assert(P(M)->Popularity == 130 && PLAYER->JobOfferCount == 5);
    Organisation.PlacesInCar = 2;
    Organisation.GuyCount = 1;
    SCRIPT("Justin", "Matt", "Justin");
    tcAddGuyToParty();
    assert(joined_by(M,J) && !joined_by(M,R) && Organisation.GuyCount == 2);
    tcAddGuyToParty(); // full car
    assert(!tcChooseDriver(0)); // Matt lacks the skill
    assert(tcChooseDriver(0) == J && remember(M,J) && which == 3);
    TRACE("crew\t%u\t%u\t%u", Organisation.GuyCount, J, tcCalcMattsPart());
    status(J); status(R);
    tcForgetGuys();
    status(J); status(R);
    assert(!joined_by(M,J) && !remember(M,J) && !join(M,J) && (P(J)->TalkBits & 1));
    assert(has(M,J) && knows(M,J) && join(M,R) && !(P(R)->TalkBits & 1));
    CALL(4, "Justin","Job...","zu zweit","zuviel","Bis bald");
    status(J);
    assert(has(M,J) && !join(M,J) && P(J)->Known == 20 && PLAYER->JobOfferCount == 6);
    assert(route == 0x85f8bceb);
}

static void marc(void)
{
    place(5);
    assert(!LIVE(S) && has(GetObjNrOfLocation(5),S));
    TALK("Marc Smith","Job...","zu viert","zuviel","Bis bald");
    status(S);
    assert(P(S)->Known == 48);
    place(3);
    CALL(-1,"Marc Smith");
    assert(P(M)->Popularity == 65);
    PLAYER->NrOfBurglaries = 1;
    tcDone1stBurglary();
    assert(LIVE(S));
    CALL(5,"Marc Smith","Wagen","Polizeiwagen","Job...","zu viert","Ok,","Bis bald");
    status(S);
    assert(join(M,S) && P(S)->Known == 70 && P(M)->Popularity == 80);
}

static void edges(void)
{
    MarketContacts contacts;
    marketInitContacts(&contacts);
    unsigned candidates = 0, quotes = 0, refusals = 0;
    for (unsigned id = 9802; id <= 9858; ++id)
    {
        Person p = P(id);
        MarketContact *c = marketContact(&contacts, id);
        assert(p->TalkBits == marketPerson(id)->talkBits && p->Known == c->known);
        if (p->TalkBits & 1) ++candidates;
        TRACE("initial\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u", id, LIVE(id), p->Known,
              p->TalkBits, !!has(id,Ability_Autos), tcGetPersOffer(p,2),
              tcGetPersOffer(p,3), tcGetPersOffer(p,4));
        unsigned original = p->Known;
        for (unsigned k = 0; k < 256; ++k)
        {
            p->Known = c->known = k;
            for (unsigned size = 2; size <= 4; ++size)
            {
                assert(marketShare(&contacts,id,size) == tcGetPersOffer(p,size));
                ++quotes;
            }
            if (p->TalkBits & 1)
            {
                MarketContacts test = contacts;
                assert(marketRecruit(&test,id,0));
                assert(marketContact(&test,id)->known == CalcValue(k,0,255,0,20));
                ++refusals;
            }
            else assert(!marketRecruit(&contacts,id,1));
        }
        p->Known = c->known = original;
    }
    TRACE("matrix\t%u\t%u\t%u", candidates, quotes, refusals);
    assert(candidates == 42 && quotes == 43776 && refusals == 10752);
    // Controlled boundaries: +5 and +10 saturate separately, 8-bit offer count wraps.
    place(4);
    TALK("Richard","Bis bald");
    P(M)->Popularity = 242;
    PLAYER->JobOfferCount = 255;
    P(R)->Known = 9;
    place(3);
    CALL(6,"Richard","Job...","zu zweit","zuviel","Bis bald");
    status(R);
    assert(P(R)->Known == 8 && !PLAYER->JobOfferCount && P(M)->Popularity == 255);
    CALL(7,"Richard","Job...","zu zweit","Ok,","Bis bald");
    status(R);
    assert(P(R)->Known == 8 && PLAYER->JobOfferCount == 1 && join(M,R));
    // A nonresident is still available if hired in person.
    place(5);
    TALK("Marc Smith","Job...","zu dritt","Ok,","Bis bald");
    assert(!LIVE(S) && join(M,S));
    status(S);
    place(3);
    CALL(-1,"Marc Smith");
    Organisation.PlacesInCar = 2;
    Organisation.GuyCount = 1;
    SCRIPT("Marc Smith", "Marc Smith");
    tcAddGuyToParty();
    assert(joined_by(M,S) && tcChooseDriver(0) == S && which == 2);
    status(S);
}

static uint32_t probe(void)
{
    setbuf(stdout,NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    SetDay(712890); SetMinute(1020);
    const char *mode = getenv("B5");
    TRACE("mode\t%s", mode);
    if (!strcmp(mode, "access")) access();
    else if (!strcmp(mode, "offers")) offers();
    else if (!strcmp(mode, "marc")) marc();
    else if (!strcmp(mode, "edges")) edges();
    else abort();
    TRACE("pass");
    return SCENE_THE_END;
}
