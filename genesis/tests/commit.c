// Feed the C1 desktop snapshots to the real editor, planner and settlement.
// Each selected row starts an independent comparison: the SDL gameplay draw
// stream between snapshots is separate from the resident draw stream.
#include "panel.h"
#include "planner.h"
#include "random_game.h"
#include "residents.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c, before;
static Mission m;
static Job world;
static unsigned short pad[2048];
static unsigned frame, length, confirm, duration, flight, prompts, starts, warnings;
static unsigned chargedDay, chargedMinute, chargedRng;

void panelClear(void) {}
void panelShow(void) {}
void label(unsigned short x, unsigned short y, const char *s, unsigned short ink)
{
    (void)ink;
    assert(x + strlen(s) <= 40 && y < 8);
    if (strstr(s, "kein Zur")) ++prompts;
    if (strstr(s, "Nicht alle am Auto")) ++warnings;
}

static void charged(void)
{
    assert(c.day == chargedDay && c.minute == chargedMinute && c.rng == chargedRng);
}

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && j->selected == slot);
    if (!j->plan.rng)
    {
        assert(m.ready == MISSION_READY && !memcmp(&before, &c, sizeof c));
        return;
    }
    charged();
    assert(m.ready == MISSION_LIVE && !plannerCrew());
    if (!starts++)
    {
        assert(!j->crew.ticks && j->plan.rng == c.rng && m.plan.rng == c.rng);
        assert(j->plan.context == &j->plan.rng && frame == confirm + 1);
        assert(!missionCommit(&m, &c, &world));
    }
}

unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    assert(frame < length);
    if (frame <= confirm) assert(!memcmp(&c, &before, sizeof c));
    else charged();
    return pad[frame++];
}

static void hold(unsigned short key, unsigned n)
{
    assert(length + n <= sizeof pad / sizeof *pad);
    while (n--) pad[length++] = key;
}

static void tap(unsigned short key) { hold(key, 1); hold(0, 1); }
static void walk(unsigned short key, unsigned n) { while (n--) tap(key); }
static void act(void) { tap(PAD_A); hold(0, 5); }

static void replay(unsigned hz)
{
    length = frame = prompts = starts = warnings = 0;
    before = c;
    // c1.py: WALK, DOOR, REGISTER and TANTE. Choose the crowbar with A.
    if (duration == 70)
    {
        walk(PAD_RIGHT, 19); walk(PAD_UP, 4); act(); walk(PAD_UP, 2);
    }
    else if (duration)
    {
        walk(PAD_RIGHT, 23);
        if (duration > 23) { walk(PAD_UP, 5); act(); walk(PAD_UP, 32); }
        if (duration == 214)
        {
            walk(PAD_RIGHT, 5); act(); act(); walk(PAD_LEFT, 5);
            walk(PAD_DOWN, 37); walk(PAD_LEFT, 23);
        }
    }
    hold(PAD_START, hz); hold(0, 1); // held Start cannot confirm
    tap(PAD_Z); hold(0, 16);
    tap(PAD_START); tap(PAD_C); tap(PAD_START); tap(PAD_B);
    tap(PAD_START);
    confirm = length;
    hold(PAD_A, 1);
    hold(PAD_B, flight ? (flight * hz + 2) / 3 : 1);
    if (flight)
    {
        tap(PAD_START); tap(PAD_B); // cancel flight, remain live
        tap(PAD_START); hold(PAD_A, 1);
    }
    else hold(PAD_C, 256);
    assert(playDraft(&m, &c, hz, &world) == 1);
    assert(prompts == 3 && starts && !plannerCrew());
    assert(warnings == (duration == 70 || duration == 105 ? 3u : 0u));
    assert(playDraft(&m, &c, hz, &world) == 0);
    charged();
}

static void compare(unsigned hz)
{
    FILE *f = fopen("genesis/tests/desktop/c1.tsv", "r");
    assert(f);
    char row[8192];
    CampaignCrew crew = {0};
    unsigned charges = 0, moves = 0, jobs = 0, pickers = 0, leaves = 0;
    unsigned choice = 0, ids[2], position[2][2], slots = 0, live = 0;
    int selected = 0;
    while (fgets(row, sizeof row, f))
    {
        char *fields[32];
        unsigned n = 0;
        for (char *s = strtok(row, "\t\r\n"); s && n < 32; s = strtok(NULL, "\t\r\n"))
            fields[n++] = s;
        assert(n >= 2);
#define IS(tag) (!strcmp(fields[1], tag))
#define V(i) ((unsigned)strtoul(fields[i], NULL, 10))
        if (IS("org"))
        {
            choice = V(4);
            crew = (CampaignCrew){V(5), {MARKET_MATT, V(7)}, V(7), V(6), 0};
        }
        else if (IS("selected"))
        {
            assert(n == 22);
            selected = 1;
            campaignInit(&c);
            c.day = V(4);
            c.minute = V(5);
            c.rng = strtoul(fields[20], NULL, 16);
            c.wallet.money = V(6);
            c.contacts.popularity = V(15);
            c.contacts.jobOffers = V(14);
            c.burglaries = c.milestone = V(16);
            c.share = V(17);
            // tcPersonIsHere places Marc at the office without livesIn.
            residentsMenu(&c, LONDON_OFFICE);
            marketSet(&c.shop.owned, crew.car, 1);
            flight = slots = live = 0;
        }
        else if (selected && IS("tools"))
        {
            c.shop.owned.tools = 0;
            for (unsigned i = 2; i < n; ++i) marketSet(&c.shop.owned, V(i), 1);
        }
        else if (selected && IS("buildings"))
        {
            unsigned id, knowledge, strike;
            assert(n == 3 && sscanf(fields[2], "%u:%u:%u", &id, &knowledge, &strike) == 3);
            assert(id == crew.building && (id == GAME_KIOSK || id == 509001));
            c.buildings[id - GAME_KIOSK] = (CampaignBuilding){knowledge, strike, 1, 0};
        }
        else if (selected && IS("contacts"))
        {
            for (unsigned i = 2; i < n; ++i)
            {
                unsigned id, known;
                assert(sscanf(fields[i], "%u:%*u:%u", &id, &known) == 2);
                MarketContact *p = marketContact(&c.contacts, id);
                assert(p);
                p->known = known;
            }
        }
        else if (IS("charge"))
        {
            assert(selected && n == 10 && c.day == V(3) && c.minute == V(4));
            selected = 0;
            assert((choice == 7 && V(2) == 443) || (choice == 6 && V(2) == 27153));
            chargedDay = V(5);
            chargedMinute = V(6);
            chargedRng = strtoul(fields[9], NULL, 16);
            uint32_t rng = c.rng;
            for (unsigned i = 0; i < 2; ++i)
            {
                ids[i] = MARKET_MATT + 1 + gameDraw(&rng, MARKET_PEOPLE - 1);
                assert(ids[i] == V(7+i));
            }
            assert(rng == chargedRng);
            ++charges;
            if (choice == 7) { missionLeave(&c); ++leaves; }
            else
            {
                // Selected has already counted the offer and popularity gain.
                MarketContact *p = marketContact(&c.contacts, crew.driver);
                assert(p);
                p->flags = (p->flags | MARKET_KNOWS | MARKET_FILE | MARKET_JOIN | MARKET_CREW) & ~MARKET_JOB;
                assert(missionPrepare(&m, &c, &crew));
                // Check the charge independently of the desktop file picker.
                before = c;
                assert(jobInit(&world, &m.plan) && missionCommit(&m, &c, &world));
            }
            charged();
        }
        else if (IS("resident"))
        {
            unsigned id = V(2);
            assert(id == ids[moves % 2] && (unsigned)campaignResident(&c, id) == V(3));
            int place = atoi(fields[4]);
            assert(residentsLocation(&c, id) == (place < 0 ? LONDON_NONE : place));
            ++moves;
        }
        else if (IS("flight")) flight = V(2);
        else if (IS("live"))
        {
            assert(V(2) == crew.building && V(4) == flight && V(6) == 2);
            assert(V(7) == crew.people[0] && V(8) == crew.driver);
            duration = V(3);
            ++live;
        }
        else if (IS("position"))
        {
            assert(V(2) == slots && slots < 2);
            position[slots][0] = V(3);
            position[slots++][1] = V(4);
            assert(V(5) == world.building->carX + 8u && V(6) == world.building->carY + 8u);
        }
        else if (IS("result"))
        {
            assert(V(2) == crew.building);
            if (!V(3)) { assert(!live && !V(4)); ++pickers; continue; }
            assert(slots == 2 && live == 1 + !!flight);
            c = before;
            assert(missionPrepare(&m, &c, &crew));
            replay(hz);
            assert(world.crew.ticks == V(4));
            for (unsigned i = 0; i < 2; ++i)
            {
                const CrewActor *a = world.crew.actors + i;
                assert(a->x == position[i][0] && a->y == position[i][1]);
            }
            const CrewActor *a = world.crew.actors;
            assert(a->walkTicks == V(7) && a->waitTicks == V(8) && a->workTicks == V(9));
            PoliceReport report;
            missionFinish(&m, &c, &world, &report);
            assert(!m.ready && report.escape == V(3) && report.seconds == V(5) && report.flags == V(6));
            if (report.flags & POLICE_EMERGENCY)
                assert(report.people[0].trail[POLICE_WALK] >= 80 && report.people[1].trail[POLICE_WALK] >= 80);
            assert(c.burglaries == before.burglaries + 1 && campaignBuilding(&c, crew.building)->completed);
            if (duration == 214)
            {
                assert(m.retained == 190 && c.loot[2] == 190);
                assert(report.traitor == MARKET_MARC && c.ending == CAMPAIGN_PRISON);
            }
            before = c;
            assert(missionFinish(&m, &c, &world, &report) == LONDON_NONE && !memcmp(&c, &before, sizeof c));
            ++jobs;
        }
    }
    assert(!ferror(f));
    fclose(f);
    assert(charges == 32 && moves == 64 && jobs == 14 && pickers == 4 && leaves == 14);
    printf("C1 %u Hz: %u charges, %u resident rows, %u plays, %u picker-only charges\n",
           hz, charges, moves, jobs, pickers);
}

int main(void)
{
    compare(50);
    compare(60);
}
