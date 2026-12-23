// German Profi SDL Information. Build with desktop/compare.py; no ROM needed.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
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
#include "story/story.c"

#define M Person_Matt_Stuvysunt
#define B Person_Herbert_Briggs
#define J Person_Justin_White
#define T Building_Tante_Emma_Laden
#define TRACE(...) do { printf("B7\t"); printf(__VA_ARGS__); puts(""); } while (0)

// Keep CalcRandomNr's own modulo and bounds. Ignore draws during startup.
static unsigned active, live, direct, factor, estimates, moves;
static unsigned draw(unsigned lo, unsigned hi)
{
    if (!active) return 0;
    if (lo == 9802 && hi == 9859)
    {
        assert(live && !direct && !estimates && moves < 2);
        TRACE("resident\t%u\t%u\t%u", lo, hi, lo + moves);
        return moves++;
    }
    assert(lo == 0 && hi == 255);
    if (live)
    {
        assert(moves == (direct ? 0 : 2) && estimates < 2);
        factor = estimates ? 254 : 0;
        TRACE("estimate\t%u\t%u\t%u", lo, hi, factor);
    }
    ++estimates;
    return factor;
}
#define rand() draw(l_limit, u_limit)
#include "random/random.c"
#undef rand

// Exercise the real Present loop for the scripted menu: scroll down to the
// last row, back up, then accept. Redraws must not reroll the estimate.
static unsigned step, shown;
static unsigned scroll(unsigned id, const char *key, LIST *data, unsigned first);
#define inpWaitFor(...) scroll(nr, presentationText, presentationData, firstVis)
#include "present/present.c"
#undef inpWaitFor

static void fields(unsigned id, const char *key, LIST *data)
{
    printf("B7\t%s\t%u", key, id);
    for (NODE *n = LIST_HEAD(data); NODE_SUCC(n); n = NODE_SUCC(n))
    {
        struct presentationInfo *item = (struct presentationInfo *)n;
        if (item->presentHow == PRESENT_AS_BAR)
        {
            assert(item->maxNr == 255);
            printf("\t%s=%u", NODE_NAME(n), item->extendedNr);
        }
        else printf("\t%s=%s", NODE_NAME(n), item->extendedText);
    }
    puts("");
}

static unsigned scroll(unsigned id, const char *key, LIST *data, unsigned first)
{
    unsigned n = GetNrOfNodes(data), bottom = n > NRBLINES ? n - NRBLINES : 0;
    if (!step) fields(id, key, data);
    assert(first == (step < bottom ? step : 2 * bottom - step));
    if (step < bottom) { ++step; return INP_DOWN; }
    if (first) { ++step; return INP_UP; }
    step = 0;
    ++shown;
    return INP_LBUTTONP;
}

static ubyte sheet(uint32_t id, const char *key, void (*init)(uint32_t, LIST *, LIST *))
{
    if (live) return Present(id, key, init);
    LIST *labels = txtGoKey(PRESENT_TXT, (char *)key), *data = CreateList(0);
    init(id, data, labels);
    fields(id, key, data);
    RemoveList(data);
    RemoveList(labels);
    return 1;
}

static unsigned pick, who, looks;
static ubyte selectBubble(LIST *list)
{
    static const unsigned choices[] = {0, 2, B, J, GET_OUT, 4, T, T, GET_OUT, 5, 6};
    static const unsigned tower[] = {0, 2, B, Person_Marc_Smith, Person_Mohammed_Abdula,
                                     GET_OUT, 4, Building_Tower_of_London, GET_OUT, 6};
    unsigned n = GetNrOfNodes(list);
    assert(n);
    if (NODE_NAME(LIST_HEAD(list))[0] != '*')
    {
        printf("B7\tlook\t%u", who);
        for (NODE *p = LIST_HEAD(list); NODE_SUCC(p); p = NODE_SUCC(p))
            printf("\t%s", NODE_NAME(p));
        puts("");
        ++looks;
        return 0;
    }
    assert(live && pick < (direct ? sizeof tower / sizeof *tower : sizeof choices / sizeof *choices));
    unsigned choice = direct ? tower[pick++] : choices[pick++];
    printf("B7\tmenu\t%u", choice);
    for (NODE *p = LIST_HEAD(list); NODE_SUCC(p); p = NODE_SUCC(p))
        printf("\t%s", NODE_NAME(p));
    puts("");
    if (choice <= GET_OUT) return choice;
    who = choice;
    if (choice == B || choice == J) assert(n == (direct ? 4 : 3));
    for (unsigned i = 0; i + 1 < n; ++i)
        if (OL_NR(GetNthNode(list, i)) == choice) return i;
    abort();
}

#define Bubble(list, ...) selectBubble(list)
#define Present(id, key, init) sheet(id, key, init)
#include "scenes/scenes.c"
#undef Present
#undef Bubble

static void menu(void)
{
    SetDay(712890); SetMinute(882);
    SetCurrentScene(GetLocScene(3));
    SetLocation(3);
    // Synthetic four-way access matrix. A file alone does not list Mary.
    for (unsigned id = 9802; id <= 9858; ++id)
    {
        knowsUnSet(M, id);
        hasUnSet(M, id);
    }
    knowsSet(M, B);
    knowsSet(M, J);
    hasSet(M, J);
    hasSet(M, Person_Mary_Bolton);
    const unsigned ids[] = {B, J, Person_Mary_Bolton, Person_Marc_Smith};
    for (unsigned i = 0; i < 4; ++i)
        TRACE("access\t%u\t%u\t%u", ids[i], !!knows(M, ids[i]), !!has(M, ids[i]));
    hasSet(M, T);
    ((Building)dbGetObject(T))->Exactlyness = 128;
    hasSetP(M, Loot_Geld, 280);
    hasSetP(M, Loot_Zigarren, 100);
    live = 1;
    assert(!StdHandle(INFO));
    TRACE("done\t%u\t%u\t%u\t%u\t%u", GetMinute, moves, estimates, shown, looks);
    assert(GetMinute == 883 && moves == 2 && estimates == 2 && shown == 6 && looks == 1 && pick == 11);
}

static void people(void)
{
    sheet(M, "Person", InitPersonPresent);
    for (who = 9802; who <= 9858; ++who)
    {
        knowsSet(M, who);
        hasUnSet(M, who);
        assert(tcDisplayInfoAboutPerson(who) == 0);
        hasSet(M, who);
        assert(tcDisplayInfoAboutPerson(who) == 1);
    }
    assert(looks == 57 && !estimates && !moves);
    // Synthetic upper bound: a zero-valued relation still counts.
    for (unsigned id = 173; id <= 179; ++id) hasSetP(J, id, (id - 173) * 40);
    TRACE("synthetic");
    tcDisplayInfoAboutPerson(J);
}

static void tower(void)
{
    // Isolate tcInitTowerBurglary; supply Briggs's prior introduction, a
    // pre-existing file for Marc, and a fully surveyed Tower. No travel.
    SetMinute(882);
    knowsSet(M, B);
    hasSet(M, Person_Marc_Smith);
    hasSet(M, Building_Tower_of_London);
    ((Building)dbGetObject(Building_Tower_of_London))->Exactlyness = 255;
    tcInitTowerBurglary();
    const unsigned ids[] = {B, Person_Marc_Smith, Person_Mohammed_Abdula};
    for (unsigned i = 0; i < 3; ++i)
    {
        unsigned id = ids[i];
        TRACE("crew\t%u\t%u\t%u\t%u\t%u", id, !!knows(M, id), !!has(M, id),
              !!join(M, id), !!joined_by(M, id));
        assert(knows(M, id) && !!has(M, id) == (i == 1) && join(M, id) && joined_by(M, id));
    }
    live = direct = 1;
    Information();
    TRACE("done\t%u\t%u\t%u\t%u\t%u", GetMinute, moves, estimates, shown, looks);
    assert(GetMinute == 882 && !moves && estimates == 1 && shown == 4 && looks == 2 && pick == 10);
}

static void loot(void)
{
    sheet(0, "Beute", InitLootPresent);
    // Match tcShowObjectData's temporary self-relation. Use a loaded
    // relation and supply controlled values, without loading a floor.
    hasLootRelationID = Relation_has;
    for (unsigned id = 9600; id <= 9648; ++id)
    {
        Loot item = dbGetObject(id);
        unsigned value = id == Loot_Geld ? 280 : id == Loot_Zigarren ? 100 :
                         id == Loot_Kronjuwelen ? 850000 : id - 9500;
        hasSetP(M, id, value);
        hasSetP(id, id, hasGet(M, id));
        TRACE("loot\t%u\t%u\t%u\t%u", id, item->Type, item->Name, item->PictID);
        sheet(id, "RasterObject", InitOneLootPresent);
        hasUnSet(id, id);
    }
    sheet(0, "Beute", InitLootPresent);
    CompleteLoot total = dbGetObject(CompleteLoot_LastLoot);
    TRACE("physical\t%u\t%u", total->TotalWeight, total->TotalVolume);
    assert(!estimates && !moves);
}

static void buildings(void)
{
    unsigned count = 0;
    for (unsigned id = 509000; id <= 509108; ++id)
    {
        Building b = dbIsObject(id, Object_Building);
        if (!b) continue;
        ++count;
        TRACE("base\t%u\t%u\t%u", id, b->Values, b->PoliceTime);
        factor = 128;
        sheet(id, "Building", InitBuildingPresent);
        // Per-building checksum, increasing knowledge outside draw order.
        // Record additional explicit cases at the limits and around 128.
        uint32_t sum = 0;
        for (unsigned knowledge = 0; knowledge < 256; ++knowledge)
        {
            b->Exactlyness = knowledge;
            int sample = !knowledge || knowledge == 128 || knowledge == 252 ||
                         knowledge == 253 || knowledge == 255;
            if (sample) printf("B7\tvalues\t%u\t%u", id, knowledge);
            for (factor = 0; factor < 255; ++factor)
            {
                unsigned value = tcGetBuildValues(b);
                sum = sum * 31u + value;
                if (sample && (!factor || factor == 1 || factor == 127 || factor == 128 ||
                               factor == 129 || factor == 254)) printf("\t%u", value);
            }
            if (sample) puts("");
        }
        TRACE("sweep\t%u\t%u", id, sum);
    }
    TRACE("counts\t%u\t%u", count, estimates);
    assert(count == 28 && estimates == count * (1 + 256 * 255) && !moves);
}

static uint32_t probe(void)
{
    setbuf(stdout, NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    active = 1;
    const char *mode = getenv("B7");
    if (!strcmp(mode, "menu")) menu();
    else if (!strcmp(mode, "tower")) tower();
    else if (!strcmp(mode, "people")) people();
    else if (!strcmp(mode, "loot")) loot();
    else if (!strcmp(mode, "buildings")) buildings();
    else abort();
    active = 0;
    TRACE("pass");
    return SCENE_THE_END;
}
