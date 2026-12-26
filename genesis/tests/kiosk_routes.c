// Record ordinary Mission tracks with the pad. The SDL plan is only
// read by the comparison script, never by this executable.
#include "mission.h"
#include "panel.h"
#include "planner.h"
#include "random_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { KIOSK = 509000, FIAT = 15, JUSTIN = 9840, HAMMER = 9503, AXE = 9504, CROWBAR = 9510,
       CASH = 9602, CIGARS = 9610, DOOR = 20032, SAFE = 20036, TILL = 20039 };
enum Route { REGISTER, DRIVER_SAFE, BOTH, HANDOFF, DRIVER_AXE, ONLY_CIGARS, EMPTY };
static const char *const names[] = {"register", "safe", "both", "handoff", "axe", "cigars", "empty"};
static Job world;
static unsigned short pad[3000];
static unsigned frame, length, hz, snapshots;

void panelClear(void) {}
void panelShow(void) {}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
}

static unsigned moves;
static uint16_t draw(void *context, uint16_t limit)
{
    Job *j = context;
    assert(j == &world && limit && frame >= length);
    // Keep an actual advancing job-local state for missionFinish. Only
    // override the returned value, leaving previews and the campaign alone.
    assert(j->plan.rng);
    gameDraw(&j->plan.rng, limit);
    unsigned tick = j->crew.ticks;
    unsigned value = limit == 15 || limit == 4 ? tick % limit : limit - 1u;
    if (j->crew.result == CREW_RUNNING)
    {
        // tcGetDanger is the only nonzero lower bound in these tracks.
        unsigned lo = limit == 215 ? 40 : 0;
        printf("draw %u %u %u %u\n", tick, lo, lo + limit, lo + value);
    }
    else if (limit == MARKET_PEOPLE - 1) ++moves;
    else printf("review %u %u %u\n", tick, limit, value);
    return value;
}

static unsigned held(const Job *j, unsigned slot, unsigned loot)
{
    unsigned value = 0;
    assert(j->building->floorCount == 1);
    for (unsigned i = 0; i < j->start->linkCount; ++i)
    {
        const BuildingLink *l = buildingLink(j->start, i);
        if (l->kind == BUILDING_LOOT && l->target == loot && j->owner[i] == slot + 1)
            value += l->value;
    }
    return value;
}

static void snapshot(const Job *j)
{
    unsigned tick = j->crew.ticks;
    assert(tick == snapshots);
    ++snapshots;
    for (unsigned i = 0; i < 2; ++i)
    {
        const CrewActor *a = &j->crew.actors[i];
        if (a->ended || a->elapsed != 1) continue;
        const CrewAction *act = &a->action;
        printf("action %u %u %u %u %u %u\n", tick, j->tracks[i].id, act->type,
               act->ticks, act->target, act->param);
        if (act->type == CREW_USE)
        {
            int index = buildingObjectIndex(j->start, act->target);
            assert(index >= 0);
            printf("use %u %u %u %u %u %u\n", tick, j->tracks[i].id, act->target, act->param,
                   act->ticks, buildingItem(buildingObject(j->start, index))->id);
        }
    }
    printf("state %u", tick);
    for (unsigned i = 0; i < 2; ++i)
    {
        const CrewActor *a = &j->crew.actors[i];
        printf(" %u %u %u %u %u %u %u %u %u %u", j->tracks[i].id, a->area, a->x, a->y,
               a->walkTicks, a->waitTicks, a->workTicks, a->exhaustion,
                held(j, i, CASH), held(j, i, CIGARS));
        printf(" %u %u", j->health[i], j->fatigue.condition[i]);
        for (unsigned k = 0; k < 7; ++k) printf(" %u", j->practice[i].uses[k]);
    }
    printf(" %u %u %u\n", !!(jobState(j, DOOR) & CREW_OPENED),
           !!(jobState(j, SAFE) & CREW_OPENED), !!(jobState(j, TILL) & CREW_OPENED));
}

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && slot == j->selected && slot < 2 && !j->skipped);
    if (!j->crew.ticks)
        for (unsigned i = 0; i < 2; ++i)
        {
            const CrewActor *a = &j->crew.actors[i];
            assert(a->area == 508001 && a->x == 44 + 20 * i && a->y == 174);
        }
    if (j->plan.randomBelow && j->crew.ticks >= snapshots)
    {
        // Override only the host's live draws, after normal missionCommit.
        if (!snapshots)
        {
            assert(frame == length && j->plan.rng && !plannerCrew());
            world.plan.context = world.lookout.context = &world;
            world.plan.randomBelow = world.lookout.randomBelow = draw;
        }
        snapshot(j);
    }
}

unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    // At normal speed the drawing callback observes every nonterminal tick.
    assert(frame < length + hz * 120);
    unsigned n = frame++;
    return n < length ? pad[n] : 0;
}

static void hold(unsigned short key, unsigned frames)
{
    assert(length + frames <= sizeof pad / sizeof *pad);
    while (frames--) pad[length++] = key;
}
static void tap(unsigned short key) { hold(key, 1); hold(0, 1); }
static void walk(unsigned short key, unsigned steps) { hold(key, steps * (hz / 10)); hold(0, 1); }
static void act(void) { tap(PAD_A); hold(0, 6); }
static void command(int row, int clicks)
{
    tap(PAD_C);
    while (row > 0) { tap(PAD_DOWN); --row; }
    while (row < 0) { tap(PAD_UP); ++row; }
    while (clicks > 0) { tap(PAD_RIGHT); --clicks; }
    while (clicks < 0) { tap(PAD_LEFT); ++clicks; }
    tap(PAD_A);
    hold(0, 12); // up to 180 ticks at 16 preview ticks per frame
}

static void record(enum Route route)
{
    int driver = route == DRIVER_SAFE || route == DRIVER_AXE;
    unsigned across = driver ? 13 : 23;
    if (route == EMPTY) { command(1, 0); command(0, 0); return; } // one second, no purchased tools
    if (route == REGISTER) { tap(PAD_RIGHT); tap(PAD_B); } // undo before recording
    if (driver) { command(1, 4); command(0, 0); } // Matt waits a minute
    walk(PAD_RIGHT, across); walk(PAD_UP, 5);
    tap(PAD_X); tap(PAD_Y); // one available door
    act();
    if (route == DRIVER_AXE) { act(); act(); } // close, reopen
    if (route == REGISTER || route == DRIVER_AXE) walk(PAD_UP, 32);
    else
    {
        walk(PAD_UP, 39); act();
        if (route == BOTH || route == HANDOFF) { tap(PAD_Z); tap(PAD_RIGHT); } // cash first
        act();
        if (route != ONLY_CIGARS) act();
        if (route == HANDOFF) { act(); act(); }
        walk(PAD_DOWN, 7);
    }
    if (route != DRIVER_SAFE && route != ONLY_CIGARS)
    {
        walk(PAD_RIGHT, 5); act();
        if (route == DRIVER_AXE) { tap(PAD_Z); tap(PAD_LEFT); act(); act(); }
        act();
        if (route == HANDOFF) command(-2, 1); // drop both cash links
        walk(PAD_LEFT, 5);
    }
    walk(PAD_DOWN, 37); walk(PAD_LEFT, across);
    if (driver) return;
    command(0, 0);
    if (route == REGISTER) return; // switch to Justin but leave his track empty
    command(1, 4);
    if (route == HANDOFF)
    {
        walk(PAD_RIGHT, 13); walk(PAD_UP, 33);
        // Match Justin's single three-second SDL wait, including its boundary.
        tap(PAD_C); tap(PAD_DOWN);
        for (int i = 0; i < 4; ++i) tap(PAD_LEFT); // one second
        tap(PAD_Z); tap(PAD_UP); tap(PAD_UP); act();
        act();
        walk(PAD_DOWN, 33); walk(PAD_LEFT, 13);
    }
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    setbuf(stdout, NULL);
    enum Route route = REGISTER;
    while (route <= EMPTY && strcmp(argv[1], names[route])) ++route;
    hz = (unsigned)atoi(argv[2]);
    assert(route <= EMPTY && (hz == 50 || hz == 60));
    Campaign c;
    Mission m;
    campaignInit(&c);
    c.minute = 819;
    c.buildings[0] = (CampaignBuilding){.has = 1, .exactlyness = 255, .strike = 5};
    c.wallet.money += 15;
    marketSet(&c.shop.owned, FIAT, 1);
    assert(marketRecruit(&c.contacts, JUSTIN, 1));
    marketContact(&c.contacts, JUSTIN)->flags |= MARKET_CREW;
    if (route == DRIVER_AXE)
    {
        assert(marketBuy(&c.shop, &c.wallet.money, HAMMER, 0) == MARKET_OK);
        assert(marketBuy(&c.shop, &c.wallet.money, AXE, 0) == MARKET_OK);
    }
    else if (route != EMPTY) assert(marketBuy(&c.shop, &c.wallet.money, CROWBAR, 0) == MARKET_OK);
    assert(c.wallet.money == (route == EMPTY ? 18u : route == DRIVER_AXE ? 11u : 12u));
    CampaignCrew crew = {.building = KIOSK, .car = FIAT, .driver = JUSTIN};
    assert(missionPrepare(&m, &c, &crew));
    assert(m.plan.burglars == 2 && !m.plan.guards && !m.plan.uncertainty);
    assert(m.slots[0].id == MARKET_MATT && m.slots[1].id == JUSTIN);
    assert(!m.slots[0].size && !m.slots[1].size && m.plan.rng == c.rng);
    // Leave before playback on every route, including the handoff and
    // driver-only tracks. Only the session editor carries actions across.
    record(route);
    tap(PAD_C);
    hold(PAD_X, 1);
    assert(!playDraft(&m, &c, hz, &world) && plannerCrew() && frame == length);
    memset(&world, 0x5a, sizeof world);
    memset(&m, 0xa5, sizeof m);
    assert(missionPrepare(&m, &c, &crew));
    frame = length = 0;
    hold(0, 60); // let the active track seek before Start
    tap(PAD_START);
    for (unsigned i = 0; i < 2; ++i)
    {
        tap(PAD_Z); hold(0, 20); // end of this track
        tap(PAD_X); hold(0, 20); // rewind to its last action
        tap(PAD_A); // follow the other actor
    }
    tap(PAD_B); hold(0, 20); // restore the resumed draft before launching
    tap(PAD_START);
    tap(PAD_START);
    hold(PAD_A, 1);
    assert(playDraft(&m, &c, hz, &world) == 1 && !plannerCrew());
    snapshot(&world); // terminal tick returns before draw
    assert(frame - length == (world.crew.ticks * hz + 2) / 3);
    assert(world.crew.result == CREW_FINISHED && !world.crew.flags && !world.crew.calls);
    assert(!world.skipped && jobAtCar(&world) && !world.lookout.fled);
    assert(world.crew.actors[0].ended && world.crew.actors[1].ended);
    assert(!!missionHasLoot(&world) == (route != EMPTY));
    assert(m.ready == MISSION_LIVE && m.plan.rng == c.rng);
    printf("finish %u %u %u\n", world.crew.ticks, jobLoot(&world, CASH), jobLoot(&world, CIGARS));
    PoliceReport report;

    assert(missionFinish(&m, &c, &world, &report) == LONDON_ROOM);
    assert(!report.caught && !report.carFound && !m.ready && report.timed);
    assert(moves == 2u * report.clocks);
    // The room departure is between chase and inquiry. The last two
    // resident draws are for scene 94, after the inquiry.
    uint32_t expected = world.plan.rng;
    for (unsigned i = 0; i < 2; ++i) gameDraw(&expected, MARKET_PEOPLE - 1);
    assert(c.rng == expected);
    for (unsigned i = 0; i < 2; ++i)
    {
        unsigned id = world.tracks[i].id;
        MarketPerson p;
        assert(campaignPerson(&c, id, &p));
        const PoliceEvidence *e = &report.people[i];
        printf("trained %u %u %u %u", id, e->known, e->panic, e->knownToPolice);
        for (unsigned k = 0; k < 7; ++k) printf(" %u", p.ability[k]);
        puts("");
    }
    printf("settled %u %u\n", c.share, report.minutes);
}
