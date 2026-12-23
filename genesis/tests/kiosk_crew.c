// Exercise the campaign kiosk with the live pad editor.
#include "mission.h"
#include "panel.h"
#include "planner.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { JUSTIN = 9840, HAMMER = 9503, AXE = 9504, DOOR = 20032, SAFE = 20036, TILL = 20039 };
static Job world;
static Mission session;
static Campaign campaign;
static char panel[8 * 40 + 1];
static unsigned short pad[6000];
static unsigned frame, length, rate;

typedef struct { unsigned frame, slot, tick, cash; const char *text; } Check;
static Check checks[32];
static unsigned count, cursor;

void panelClear(void) { memset(panel, ' ', sizeof panel - 1); }
void panelShow(void) {}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)color;
    // The host hudHint expands two arrow tiles to "LinksRechts". Clip
    // at the right edge like panel.c; check the full refusal after A.
    assert(x < 40 && y < 8);
    while (*text && x < 40) panel[40 * y + x++] = *text++;
}

void plannerDraw(const Job *job, unsigned short slot)
{
    assert(job == &world && slot == job->selected && slot < job->plan.burglars);
    assert(job->crew.actors[slot].area == 508001 && !job->lookout.radio && !job->skipped);
}

unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    while (cursor < count && checks[cursor].frame == frame)
    {
        Check c = checks[cursor++];
        if (world.selected != c.slot || world.crew.ticks != c.tick ||
            jobLoot(&world, GAME_CASH) != c.cash || !strstr(panel, c.text))
        {
            fprintf(stderr, "Frame %u: expected %s at tick %u, got tick %lu: %s\n",
                    frame, c.text, c.tick, (unsigned long)world.crew.ticks, panel);
            assert(0);
        }
    }
    assert(frame < length);
    return pad[frame++];
}

static void check(unsigned slot, unsigned tick, unsigned cash, const char *text)
{
    assert(count < sizeof checks / sizeof *checks);
    checks[count++] = (Check){length, slot, tick, cash, text};
}

static void hold(unsigned short key, unsigned frames)
{
    assert(length + frames <= sizeof pad / sizeof *pad);
    while (frames--) pad[length++] = key;
}

static void tap(unsigned short key) { hold(key, 1); hold(0, 1); }
static void walk(unsigned short key, unsigned steps) { hold(key, steps * (rate / 10)); hold(0, 1); }

// C starts on Switch. Give the preview enough frames to seek through a three-minute wait.
static void command(int rows, int clicks)
{
    tap(PAD_C);
    while (rows > 0) { tap(PAD_DOWN); --rows; }
    while (rows < 0) { tap(PAD_UP); ++rows; }
    while (clicks > 0) { tap(PAD_RIGHT); --clicks; }
    while (clicks < 0) { tap(PAD_LEFT); ++clicks; }
    tap(PAD_A);
    hold(0, 34);
}

static void begin(unsigned hz)
{
    rate = hz;
    length = frame = cursor = count = 0;
    check(0, 0, 0, "Matt Stuvysunt");
}

static void adventure(int extras)
{
    // reference/driver.json: Briggs gave Matt the Fiat, full knowledge and
    // £15 on top of his £3. Only tools sold by Mary before job one are legal.
    campaignInit(&campaign);
    campaign.buildings[0] = (CampaignBuilding){.has = 1, .exactlyness = 255, .strike = 5};
    marketSet(&campaign.shop.owned, GAME_FIAT, 1);
    assert(marketRecruit(&campaign.contacts, JUSTIN, 1));
    marketContact(&campaign.contacts, JUSTIN)->flags |= MARKET_CREW;
    uint32_t money = 18;
    assert(marketBuy(&campaign.shop, &money, GAME_CROWBAR, 0) == MARKET_OK);
    if (extras)
    {
        assert(marketBuy(&campaign.shop, &money, AXE, 0) == MARKET_OK);
        assert(marketBuy(&campaign.shop, &money, HAMMER, 0) == MARKET_OK);
    }
    assert(money == (extras ? 5u : 12u));
    CampaignCrew crew = {.building = GAME_KIOSK, .car = GAME_FIAT, .driver = JUSTIN};
    assert(missionPrepare(&session, &campaign, &crew));
    assert(session.plan.burglars == 2 && !session.plan.guards && !session.plan.uncertainty);
    assert(session.slots[1].id == JUSTIN && !session.slots[1].size && !session.slots[0].size);
}

static void finish(const JobPlan *plan, unsigned ticks, int fast, unsigned cash, unsigned cigars)
{
    tap(PAD_START); tap(PAD_START); hold(PAD_A, 1);
    unsigned speed = fast ? 96 : 3;
    hold(fast ? PAD_C : 0, (ticks * rate + speed - 1) / speed);
    assert(playPlan(plan, rate, &world) == 1 && frame == length && cursor == count);
    assert(world.crew.ticks == ticks && world.crew.result == CREW_FINISHED);
    assert(!world.skipped && !world.crew.flags && !world.crew.calls && jobAtCar(&world));
    assert(missionHasLoot(&world) && jobLoot(&world, GAME_CASH) == cash);
    assert(jobLoot(&world, GAME_CIGARS) == cigars && jobLoot(&world, 0) == cash + cigars);
    assert((jobState(&world, DOOR) & CREW_OPENED) && (jobState(&world, TILL) & CREW_OPENED));
    for (unsigned i = 0; i < world.plan.burglars; ++i)
    {
        const CrewActor *a = &world.crew.actors[i];
        assert(a->ended && a->x == 44 + 20 * i && a->y == 174);
    }
}

static void standard(unsigned hz, int edit)
{
    begin(hz);
    adventure(0);
    if (!edit)
    {
        tap(PAD_Z);
        check(0, 0, 0, "Stell dich direkt vor das Ziel.");
        command(1, 1); // wait five seconds
        check(0, 15, 0, "Am Auto");
        tap(PAD_B); // undo the entire wait
        check(0, 0, 0, "Am Auto");
        tap(PAD_START); tap(PAD_START);
        check(0, 0, 0, "Leeren Plan");
        tap(PAD_C); tap(PAD_B);
    }
    else
    {
        command(0, 0);
        check(1, 0, 0, "Justin White");
        command(2, 0);
        check(1, 0, 0, "Partner und Funkger" AE "t n" OE "tig");
        command(3, 0);
        check(1, 0, 0, "Partner und Funkger" AE "t n" OE "tig");
        walk(PAD_RIGHT, 13); walk(PAD_UP, 5);
        command(0, 0);
    }
    walk(PAD_RIGHT, 23); walk(PAD_UP, 6);
    check(0, 28, 0, "Weg versperrt");
    check(0, 28, 0, "Brecheisen einsetzen");
    tap(PAD_A); hold(0, 3);
    check(0, 73, 0, "Ziel schliessen");
    walk(PAD_UP, 32); walk(PAD_RIGHT, 5);
    tap(PAD_A);
    check(0, 140, 0, "Geld nehmen");
    tap(PAD_A);
    check(0, 149, 190, "Beute $190");
    walk(PAD_LEFT, 5); walk(PAD_DOWN, 37); walk(PAD_LEFT, 23);
    if (edit)
    {
        // Matt is home but Justin stopped at the door. Repair only his track.
        tap(PAD_START); tap(PAD_Z); hold(0, 16);
        check(0, 214, 190, "Spurende");
        tap(PAD_B); hold(0, 16);
        command(0, 0);
        check(1, 18, 0, "Brecheisen einsetzen");
        tap(PAD_B);
        check(1, 17, 0, "Justin White");
        command(-1, 0);
        check(1, 0, 0, "Am Auto");
        // Recreate SDL's WAIT 214 from the menu: 60s + 10s + 1s + 1/3s.
        command(1, 4); command(1, -2); command(1, -2); command(1, -1);
        check(1, 214, 190, "Am Auto");
        command(0, 0);
    }
    check(0, 214, 190, "Am Auto");
    finish(&session.plan, 215, edit, 190, 0);
    const CrewActor *matt = &world.crew.actors[0];
    assert(matt->walkTicks == 130 && matt->workTicks == 84 && !matt->waitTicks);
    assert(world.plan.burglars == 2);
    const CrewActor *driver = &world.crew.actors[1];
    assert(!driver->walkTicks && !driver->workTicks && driver->waitTicks == (edit ? 214u : 0u));
    assert(world.tracks[1].size == (edit ? 12 : 0));
}

static void driverJob(unsigned hz)
{
    begin(hz);
    adventure(1);
    command(0, 0);
    command(-3, 0); // close with nothing in reach
    check(1, 0, 0, "Nicht m" OE "glich");
    command(-2, 0); // drop with empty hands
    check(1, 0, 0, "Nicht m" OE "glich");
    walk(PAD_RIGHT, 13); walk(PAD_UP, 5);
    tap(PAD_Z); tap(PAD_RIGHT);
    check(1, 18, 0, "Axt");
    tap(PAD_A); hold(0, 6);
    command(-3, 0);
    tap(PAD_UP);
    check(1, 120, 0, "Weg versperrt");
    check(1, 120, 0, "Ziel " OE "ffnen");
    tap(PAD_A); // unlocked: no second tool use
    walk(PAD_UP, 32); walk(PAD_RIGHT, 5);
    tap(PAD_Z); tap(PAD_LEFT);
    check(1, 166, 0, "Hammer");
    tap(PAD_A); hold(0, 3);
    check(1, 211, 0, "Geld nehmen");
    command(-3, 0);
    check(1, 220, 0, "Ziel " OE "ffnen");
    tap(PAD_A); tap(PAD_A);
    check(1, 238, 190, "Beute $190");
    command(-2, 0);
    check(1, 247, 0, "Ziel schliessen");
    walk(PAD_LEFT, 5); walk(PAD_DOWN, 5); tap(PAD_UP);
    check(1, 258, 0, "Geld nehmen");
    tap(PAD_A);
    walk(PAD_DOWN, 33); walk(PAD_LEFT, 13);
    check(1, 313, 190, "Am Auto");
    command(0, 0);
    command(1, -2); // Matt's three-minute wait moves Justin's encoded stream
    check(0, 540, 190, "Am Auto");
    finish(&session.plan, 541, 1, 190, 0);
    const CrewActor *driver = &world.crew.actors[1];
    assert(driver->walkTicks == 112 && driver->workTicks == 201 && !driver->waitTicks);
    assert(world.crew.actors[0].waitTicks == 540 && !world.bags[0].loot);
}

// desktop/kiosk.c HANDOFF: Matt drops both cash links, keeping the cigars.
static void handoff(unsigned hz)
{
    begin(hz);
    adventure(0);
    walk(PAD_RIGHT, 23); walk(PAD_UP, 5);
    tap(PAD_A); hold(0, 3);
    walk(PAD_UP, 39); tap(PAD_A);
    check(0, 136, 0, "Eine Zigarren");
    tap(PAD_Z); tap(PAD_RIGHT); tap(PAD_A); // safe cash first
    check(0, 145, 90, "Beute $90");
    tap(PAD_A);
    check(0, 154, 90, "Beute $190");
    command(-3, 0); tap(PAD_A); // close and reopen the empty safe
    walk(PAD_DOWN, 7); walk(PAD_RIGHT, 5);
    tap(PAD_A); tap(PAD_A);
    check(0, 223, 280, "Beute $380");
    command(-2, 1); // switch from cigars to cash
    check(0, 232, 0, "Beute $100");
    check(0, 232, 0, "Ziel schliessen");
    walk(PAD_LEFT, 5); walk(PAD_DOWN, 37); walk(PAD_LEFT, 23);
    check(0, 297, 0, "Am Auto");

    command(0, 0);
    command(1, 4); // 180 ticks
    walk(PAD_RIGHT, 13); walk(PAD_UP, 33);
    check(1, 226, 280, "Keine Aktion in Reichweite");
    command(1, -4); command(1, 0); // six ticks until the bag appears
    check(1, 232, 0, "Geld nehmen");
    command(1, 0); tap(PAD_A);
    check(1, 244, 280, "Beute $380");
    walk(PAD_DOWN, 33); walk(PAD_LEFT, 13);
    check(1, 290, 280, "Am Auto");
    finish(&session.plan, 298, 1, 280, 100);
    const CrewActor *matt = &world.crew.actors[0], *justin = &world.crew.actors[1];
    assert(matt->walkTicks == 144 && !matt->waitTicks && matt->workTicks == 153);
    assert(justin->walkTicks == 92 && justin->waitTicks == 189 && justin->workTicks == 9);
    assert((jobState(&world, SAFE) & CREW_OPENED) && !world.bags[0].loot);
    assert(jobWorkTicks(&world, 0, CREW_DROP, JOB_FIRST_BAG, GAME_CIGARS) == 9);
    assert(!jobWorkTicks(&world, 0, CREW_DROP, JOB_FIRST_BAG, GAME_CASH));
    assert(jobWorkTicks(&world, 1, CREW_DROP, JOB_FIRST_BAG, GAME_CASH) == 9);
}

static void helpers(unsigned hz, unsigned size)
{
    begin(hz);
    adventure(0);
    marketSet(&campaign.shop.owned, 17, 1);
    const uint16_t ids[] = {MARKET_MATT, MARKET_MALOYA, JUSTIN, 9845};
    for (unsigned i = 1; i < size; ++i)
    {
        if (ids[i] == JUSTIN) continue;
        assert(marketRecruit(&campaign.contacts, ids[i], 1));
        marketContact(&campaign.contacts, ids[i])->flags |= MARKET_CREW;
    }
    CampaignCrew crew = {.building = GAME_KIOSK, .car = 17, .driver = JUSTIN};
    assert(missionPrepare(&session, &campaign, &crew) && session.plan.burglars == size);
    for (unsigned i = 1; i < size; ++i)
    {
        command(0, 0);
        check(i, 0, 0, marketPerson(ids[i])->name);
    }
    // The last track alone has content. Review it from Matt's empty track.
    command(1, 0);
    check(size - 1, 3, 0, "Am Auto");
    command(0, 0);
    check(0, 0, 0, "Matt Stuvysunt");
    tap(PAD_START);
    check(0, 0, 0, "Leere Spur");
    for (unsigned i = 1; i < size; ++i) tap(PAD_A);
    check(size - 1, 0, 0, "Dauer 3");
    tap(PAD_Z);
    check(size - 1, 3, 0, "Spurende");
    tap(PAD_START); hold(PAD_A, 1);
    hold(PAD_C, (4 * hz + 95) / 96);
    assert(playPlan(&session.plan, hz, &world) == 1 && frame == length && cursor == count);
    assert(!world.selected && world.crew.ticks == 4 && jobAtCar(&world) && !missionHasLoot(&world));
    for (unsigned i = 0; i < size; ++i)
        assert(world.tracks[i].id == ids[i] && world.crew.actors[i].waitTicks == (i+1 == size ? 3u : 0u));
}

int main(void)
{
    for (unsigned hz = 50; hz <= 60; hz += 10)
    {
        standard(hz, 0);
        standard(hz, 1);
        driverJob(hz);
        handoff(hz);
        helpers(hz, 3);
        helpers(hz, 4);
    }
    puts("Kiosk: crews of 2–4, escape at 215, tools, waits and £280 handoff at 298 passed at 50/60 Hz");
}
