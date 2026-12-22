// Script the Profi game's Investigate action after normal story and data setup.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "../../src/observation.h"
#include "../../src/observation_data.h"
#include "../../src/panel.h"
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

// Only replace strike draws inside invest.c. AddVTime still moves people
// using the game's own generator. Keep full-day strike below saturation.
static uint16_t draw(void *context, uint16_t exclusive)
{
    static const uint8_t sequence[] = {1, 0, 3, 5, 2, 4, 0, 5};
    (void)context;
    assert(exclusive == 6 && draws < 2 * MINUTES_PER_DAY);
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
    if (ticks)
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
#include "scenes/invest.c"
#undef CalcRandomNr
#undef inpWaitFor
#undef Bubble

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
    if (id == CAMPAIGN_TOWER) c.phase = CAMPAIGN_TOWER_JOB;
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
            for (unsigned click = 2; click <= 4; ++click)
                run(id, 1341, click); // three patrols and a message around 22:22
        if (id == Building_Tower_of_London)
        {
            run(id, 879, 1); // one minute before a message on a patrol boundary
            run(id, 879, 3);
            run(id, 160, 1); // two 02:40 lines
            run(id, 540, 143); // stop on the very last minute
        }
        ++count;
    }
    assert(count == 26);
    printf("done %u\n", count);
    return SCENE_THE_END;
}
