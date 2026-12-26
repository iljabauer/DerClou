// Script the Profi game's Investigate action after normal story and data setup.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "../../src/observation.h"
#include "../../src/observation_data.h"
#include "../../src/panel.h"
#include "../../src/random_game.h"
#undef NDEBUG
#include <assert.h>

// campaign.c links narrative.c, but the observation simulation needs no panel.
void panelClear(void) { abort(); }
void panelShow(void) { abort(); }
unsigned short padRead(void) { abort(); }
unsigned short nextFrame(void) { abort(); }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    abort();
}

static uint32_t observations(void);
#define Menu(...) 0
#define PlayStory() observations()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

static unsigned draws, messages, stop, notices;
static Building building;
static uint32_t stream;

// Only replace strike draws inside invest.c. AddVTime still moves people
// using the game's own generator. Keep full-day strike below saturation.
static uint16_t draw(void *context, uint16_t exclusive)
{
    static const uint8_t sequence[] = {1, 0, 3, 5, 2, 4, 0, 5};
    (void)context;
    assert(exclusive == 6 && draws < 2 * MINUTES_PER_DAY);
    if (stream) return gameDraw(&stream, exclusive);
    return sequence[draws++ % sizeof(sequence)];
}

// Keep the real Bubble and GetExtBubbleActionInfo: INP_TIME is wider than
// ExtBubbleActionInfo. Acknowledge untimed notices and the building report.
#define inpWaitFor(mask) (((mask) & INP_TIME) && messages != stop ? INP_TIME : INP_LBUTTONP)
#include "present/interac.c"
#include "present/present.c"
#undef inpWaitFor

static void record(LIST *lines, ubyte active, uint32_t ticks)
{
    if (stream)
    {
        if (ticks) ++messages;
        else ++notices;
    }
    else if (ticks)
    {
        assert(active == messages && GetNrOfNodes(lines) == messages + 1);
        const char *line = NODE_NAME(GetNthNode(lines, active));
        unsigned hour, minute;
        assert(sscanf(line, "%2u:%2u", &hour, &minute) == 2 && hour < 24 && minute < 60);
        const char *text = line + 5;
        while (*text == ' ') ++text;
        printf("SDL event %u %u %u %u %u %u %s\n", draws, GetDay, GetMinute,
               building->Exactlyness, building->Strike, hour * 60 + minute, text);
        ++messages;
    }
    else
    {
        ++notices;
        printf("SDL notice");
        for (NODE *n = LIST_HEAD(lines); NODE_SUCC(n); n = NODE_SUCC(n))
            printf(" %s", NODE_NAME(n));
        puts("");
    }
    SetPictID((uword)-1); // omit the portrait fade on each line
    Bubble(lines, active, NULL, ticks);
}

static int32_t waitBetween(int32_t mask)
{
    return mask & INP_TIME ? INP_TIME : INP_LBUTTONP;
}

#define Bubble(lines, active, func, ticks) record(lines, active, ticks)
#define inpWaitFor(mask) waitBetween(mask)
#define CalcRandomNr(low, high) (assert((low) == 0), draw(NULL, high))
#define Present(...) do { if (!stream) Present(__VA_ARGS__); } while (0)
#define tcPlayStreetSound() do { if (!stream) tcPlayStreetSound(); } while (0)
#include "scenes/invest.c"
#undef tcPlayStreetSound
#undef Present
#undef CalcRandomNr
#undef inpWaitFor
#undef Bubble

// Script the two Southampton menus around the Crown watch. Probe direct
// planner entry at zero knowledge as well as after the round trip. Supply
// the same draws as the cartridge for each Plan and the intervening watch,
// omitting the cosmetic report estimate and street music.
static unsigned menus, plans;
static unsigned southMenu(void)
{
    assert(menus < 3);
    if (++menus == 1)
    {
        // Start at the V1 menu checkpoint, after initial travel.
        SetDay(713521);
        SetMinute(771);
        stream = CAMPAIGN_INITIAL_RNG;
    }
    if (menus == 2)
    {
        assert(plans == 1 && GetDay == 713521 && GetMinute == 771);
        stream = CAMPAIGN_INITIAL_RNG; // Reload V1 for the independent watch route.
        return 0;
    }
    if (menus == 3)
    {
        assert(GetDay == 713523 && GetMinute == 759 && stream == 0x3e3b33c7);
    }
    return 4;
}

static void towerPlan(unsigned id)
{
    assert(id == Building_Tower_of_London && Organisation.BuildingID == id);
    assert(building->Exactlyness == (plans ? 255 : 0));
    assert(stream == (plans ? 0x503c0326 : 0x510c4619));
    stream = 0;
    if (++plans == 2) SceneArgs.ReturnValue = SCENE_THE_END;
}

#define rand() (stream ? gameDraw(&stream, u_limit - l_limit) : rand())
#include "random/random.c"
#undef rand
#define Menu(...) southMenu()
#define plPlaner(id) towerPlan(id)
#define RefreshCurrScene() ((void)0)
#include "story/story.c"
#undef RefreshCurrScene
#undef plPlaner
#undef Menu

// Keep the real planning decision. Suppress only the blocking explanation.
static const char *reason;
#define Say(source, active, person, text) ((void)(person), reason = (text), 0)
#include "organisa/organisa.c"
#undef Say

static void checkPlanning(Campaign *c, uint32_t id)
{
    tcResetOrganisation();
    Organisation.BuildingID = id;
    Organisation.DriverID = Person_Justin_White;
    Organisation.CarID = Car_Fiat_Topolino_1940;
    marketSet(&c->shop.owned, Organisation.CarID, 1);
    reason = NULL;
    int eligible = tcCheckOrganisation();
    int decision = campaignCheck(c, id, Organisation.CarID, Organisation.DriverID);
    assert(eligible == (building->Exactlyness >= 128));
    assert(eligible ? !reason : reason && !strcmp(reason, "PLAN_NO_KNOWL"));
    assert(decision == (eligible ? CAMPAIGN_READY : CAMPAIGN_NO_KNOWLEDGE));
    printf("Planning %u: %u reports, %u knowledge, %s\n", id, messages,
           building->Exactlyness, eligible ? "ready" : reason);
    tcResetOrganisation();
}

extern void EventDidHappen(uint32_t);
extern struct Scene *GetStoryScene(struct Scene *);
static void go(unsigned location)
{
    struct Scene *from = GetCurrentScene(), *to = GetLocScene(location);
    EventDidHappen(from->EventNr);
    AddVTime(from->Dauer);
    SetCurrentScene(to);
    SetLocation(location);
    assert(!GetStoryScene(to));
}

static void towerVisit(void)
{
    building = dbGetObject(Building_Tower_of_London);
    building->Exactlyness = building->Strike = 0;
    hasSet(Person_Matt_Stuvysunt, Building_Tower_of_London);
    ((Environment)dbGetObject(Environment_TheClou))->FirstTimeInSouth = 0;
    SetCurrentScene(GetLocScene(63));
    SetLocation(63);
    tcDoneSouthhampton();
    assert(SceneArgs.ReturnValue == SCENE_TOWER_OUT);
    go(47);
    assert(GetDay == 713522 && GetMinute == 134 && stream == 0x6ae429e5);
    messages = stop = notices = draws = 0;
    assert(!StdHandle(INVESTIGATE));
    assert(GetDay == 713523 && GetMinute == 160 && stream == 0xda47eca2);
    assert(notices == 1 && building->Exactlyness == 255 && building->Strike == 219);
    go(63);
    tcDoneSouthhampton();
    assert(plans == 2 && menus == 3);
    puts("Tower: direct plan, watch and return to Southampton matched");
}

enum { START_DAY = 712897 };

typedef struct {
    const Campaign *campaign;
    const CampaignBuilding *info;
} Host;

static int show(void *context, uint16_t minute, const char *text)
{
    const Host *host = context;
    const Campaign *c = host->campaign;
    const CampaignBuilding *info = host->info;
    assert(info->has && text);
    printf("HOST event %u %u %u %u %u %u %s\n", draws, c->day, c->minute,
           info->exactlyness, info->strike, minute, text);
    return ++messages == stop;
}

static void run(uint32_t id, unsigned start, unsigned click)
{
    building = dbGetObject(id);
    building->Exactlyness = building->Strike = 0;
    hasUnSet(Person_Matt_Stuvysunt, id);
    SetDay(START_DAY);
    SetMinute(start);
    draws = messages = notices = 0;
    stop = click;
    printf("case %u %u %u\n", id, start, click);
    StdHandle(INVESTIGATE);
    int available = id != Building_Buckingham_Palace;
    assert(notices <= 1 && !!has(Person_Matt_Stuvysunt, id) == available);
    assert(available ? messages && (!click || messages >= click) : notices && !messages && !draws);
    assert(click || notices);
    if (click == 12) assert(!notices && messages == click);
    printf("SDL end %d %u %u %u %u %u %u %d\n", !available ? 0 : notices ? 2 : 1,
           GetDay, GetMinute, messages, draws, building->Exactlyness, building->Strike, available);

    Campaign c;
    campaignInit(&c);
    c.day = START_DAY;
    c.minute = start;
    memset(c.taxi, 0xff, sizeof(c.taxi)); // bypass story unlocks
    if (id == CAMPAIGN_TOWER)
    {
        c.phase = CAMPAIGN_TOWER_JOB;
        c.buildings[18].has = 1;
    }
    draws = messages = 0;
    const CampaignBuilding *info = campaignBuilding(&c, id);
    int result = observeBuilding(&c, id, show, draw, &(Host){&c, info});
    if (result == 2 || !available)
    {
        printf("HOST notice ");
        const char *text = available ? observationFullDay : observationPalace;
        for (; *text; ++text) putchar(*text == '\n' ? ' ' : *text);
        puts("");
    }
    printf("HOST end %d %u %u %u %u %u %u %u\n", result, c.day, c.minute, messages, draws,
           info->exactlyness, info->strike, info->has);
    if (id == Building_Tante_Emma_Laden && start == 330)
    {
        assert(messages == click && info->exactlyness == 10 * click);
        assert(c.minute == (click == 12 ? 721 : 733));
        checkPlanning(&c, id);
    }
    if (id == Building_Juwelier && start == 450)
    {
        assert(messages == click && info->exactlyness == 8 * click);
        checkPlanning(&c, id);
    }
    if (!available)
    {
        // Recreate tcCheckForDowning's grant without its dialogue. The guard
        // still refuses observation and the plans must survive unchanged.
        hasSet(Person_Matt_Stuvysunt, id);
        tcAddBuildExactlyness(building, 255);
        tcAddBuildStrike(building, 5);
        campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
        assert(campaignHotel(&c) == CAMPAIGN_PALACE_PLANS);
        assert(info->has && info->exactlyness == 255 && info->strike == 5);
        Campaign before = c;
        notices = 0;
        printf("case %u %u with-plans\n", id, start);
        StdHandle(INVESTIGATE);
        assert(notices == 1 && !messages && !draws && has(Person_Matt_Stuvysunt, id));
        printf("SDL end 0 %u %u 0 0 %u %u 1\n", GetDay, GetMinute, building->Exactlyness, building->Strike);
        assert(!observeBuilding(&c, id, show, draw, &(Host){&c, info}));
        assert(!memcmp(&c, &before, sizeof c));
        printf("HOST notice ");
        for (const char *p = observationPalace; *p; ++p) putchar(*p == '\n' ? ' ' : *p);
        printf("\nHOST end 0 %u %u 0 0 %u %u 1\n", c.day, c.minute, info->exactlyness, info->strike);
    }
}

static uint32_t observations(void)
{
    unsigned count = 0;
    assert(bProfidisk && !GamePlayMode);
    for (unsigned loc = 0; loc < GetNrOfNodes(film->loc_names); ++loc)
    {
        uint32_t id = GetObjNrOfBuilding(loc);
        if (!id || id == Building_Starford_Kaserne) continue;
        SetCurrentScene(GetLocScene(loc));
        SetLocation(loc);
        run(id, 892, 0); // 14:52, the post-kiosk checkpoint
        if (id == Building_Buckingham_Palace) continue;
        run(id, 892, 1);
        run(id, 892, 12); // past the initial search on all 26 schedules
        run(id, 1439, 0);
        if (id == Building_Tante_Emma_Laden)
        {
            run(id, 330, 12);
            run(id, 330, 13);
            for (unsigned click = 2; click <= 4; ++click)
                run(id, 1341, click); // three patrols and a message around 22:22
        }
        if (id == Building_Tower_of_London)
        {
            run(id, 879, 1); // one minute before a message on a patrol boundary
            run(id, 879, 3);
            run(id, 160, 1); // two 02:40 lines
            run(id, 540, 143); // stop on the very last minute
        }
        if (id == Building_Juwelier)
        {
            run(id, 450, 15);
            run(id, 450, 16);
        }
        ++count;
    }
    assert(count == 26);
    towerVisit();
    printf("done %u\n", count);
    return SCENE_THE_END;
}
