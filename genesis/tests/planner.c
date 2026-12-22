// Host modules: planner, editor, planfile, storage and the mission test modules.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "planner.h"
#include "panel.h"
#include "storage.h"

#define TOOL(id) (1UL << ((id) - MARKET_TOOL))
static Job world;
static char panel[8][41];
static unsigned hz, frame, selected, replayStart, playing, rolls, draws, prompts;
static unsigned short pad[6000];
static unsigned length;

typedef struct { unsigned frame, slot, tick, loot; const char *status; unsigned row; } Check;
static Check checks[32];
static unsigned count, cursor;

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && slot < j->plan.burglars);
    selected = slot;
    ++draws;
}

void panelClear(void)
{
    for (unsigned i = 0; i < 8; ++i) memset(panel[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 8 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    while (*text)
    {
        assert(panel[y][x] == ' ' && (unsigned char)*text - 32u < PANEL_FONT_COUNT);
        panel[y][x++] = *text++;
    }
}

void panelShow(void)
{
    if (strstr(panel[3], "berschreiben?")) ++prompts;
    if (strstr(panel[0], "Einbruch"))
    {
        if (!playing) { replayStart = frame; assert(!world.crew.ticks); }
        playing = 1;
    }
    else { assert(strstr(panel[0], "Planung")); playing = 0; }
}

unsigned short padRead(void) { return PAD_A; } // held when entering the screen

unsigned short nextFrame(void)
{
    while (cursor < count && checks[cursor].frame == frame)
    {
        Check c = checks[cursor++];
        if (c.slot != CREW_BURGLARS)
            assert(selected == c.slot && world.crew.ticks == c.tick && jobLoot(&world, 0) == c.loot);
        if (c.status) assert(strstr(panel[c.row], c.status));
    }
    assert(frame < length);
    return pad[frame++];
}

static uint16_t roll(void *context, uint16_t exclusive)
{
    (void)context;
    assert(playing && exclusive);
    ++rolls;
    return exclusive - 1;
}

static void check(unsigned slot, unsigned ticks, unsigned loot, const char *message)
{
    assert(count < sizeof checks / sizeof *checks);
    checks[count++] = (Check){length, slot, ticks, loot, message, 2};
}

static void shown(unsigned row, const char *text)
{
    assert(row < 8 && count < sizeof checks / sizeof *checks);
    checks[count++] = (Check){length, CREW_BURGLARS, 0, 0, text, row};
}

static void hold(unsigned short keys, unsigned frames)
{
    assert(length + frames <= sizeof pad / sizeof *pad);
    while (frames--) pad[length++] = keys;
}

static void tap(unsigned short button) { hold(button, 1); hold(0, 1); }
static void walk(unsigned short button, unsigned steps) { hold(button, steps * (hz / 10)); hold(0, 1); }

static void begin(unsigned rate)
{
    hz = rate;
    frame = length = count = cursor = playing = replayStart = draws = rolls = prompts = 0;
    tap(PAD_A);
}

static void run(const JobPlan *plan, int expected)
{
    assert(playPlan(plan, (unsigned short)hz, &world) == expected);
    assert(cursor == count && draws);
}

static void file(int multi, int load, int shift)
{
    tap(PAD_C);
    if (!multi) tap(PAD_UP); // Wait -> Switch
    tap(PAD_UP); // Clear
    tap(PAD_DOWN); // Save
    if (load) tap(PAD_DOWN);
    if (shift) tap(shift < 0 ? PAD_LEFT : PAD_RIGHT);
    tap(PAD_A);
}

static void kiosk(unsigned rate, int fast)
{
    JobPlan plan = {.building = 509000, .tools = TOOL(9510), .randomBelow = roll};
    begin(rate);
    shown(0, "Zeit 00:00");
    shown(3, "A: Keine Aktion");
    walk(PAD_RIGHT, 24);
    tap(PAD_B); // one step of the compressed run
    hold(0, 2);
    walk(PAD_UP, 6);
    check(0, 28, 0, "Weg versperrt");
    shown(3, "A: Brecheisen einsetzen"); // blocked step must not hide the action
    shown(3, "+00:15");
    shown(5, "C+A");
    tap(PAD_C | PAD_A); tap(PAD_B);
    check(0, 28, 0, NULL);
    shown(3, "Brecheisen");
    tap(PAD_A);
    hold(0, 4);
    check(0, 73, 0, NULL);
    shown(3, "A: Keine Aktion");
    tap(PAD_B); // restore the closed door
    hold(0, 2);
    shown(3, "Brecheisen");
    tap(PAD_UP);
    check(0, 28, 0, "Weg versperrt");
    tap(PAD_A);
    hold(0, 4);
    walk(PAD_UP, 32);
    walk(PAD_RIGHT, 5);
    tap(PAD_A);
    hold(0, 3);
    shown(3, "A: Geld nehmen");
    shown(3, "+00:03");
    tap(PAD_A);
    check(0, 149, 190, NULL);
    tap(PAD_C); // solo menu starts at Wait; go up three entries to Drop
    tap(PAD_UP); tap(PAD_UP); tap(PAD_UP); tap(PAD_A);
    check(0, 158, 0, NULL);
    tap(PAD_B);
    hold(0, 12);
    check(0, 149, 190, NULL);
    if (fast)
    {
        tap(PAD_START); // no escape from the register
        hold(PAD_C, 105);
        hold(0, 15);
        check(0, 149, 190, "Nicht alle am Auto");
    }
    walk(PAD_LEFT, 5);
    walk(PAD_DOWN, 37);
    walk(PAD_LEFT, 23);
    check(0, 214, 190, NULL);
    shown(0, "Zeit 01:11");
    if (rate == 50 && !fast)
    {
        file(0, 0, 0);
        check(0, 214, 190, "gespeichert");
    }
    hold(PAD_START, 1);
    unsigned speed = fast ? 96 : 3;
    unsigned frames = (215 * hz + speed - 1) / speed;
    unsigned work = (31 * hz + speed - 1) / speed;
    hold(fast ? PAD_C : 0, work);
    shown(3, "Benutzt");
    shown(3, "Brecheisen");
    shown(3, "00:14");
    hold(fast ? PAD_C : 0, frames - work);
    run(&plan, 1);
    assert(playing && frame - replayStart == frames && rolls >= 71);
    assert(world.crew.result == CREW_FINISHED && world.crew.ticks == 215 && jobAtCar(&world));
    assert(jobLoot(&world, 0) == 190 && !world.skipped && world.tracks[0].size == 61);
    assert(world.crew.actors[0].x == 44 && world.crew.actors[0].y == 174);
}

static void radio(void)
{
    static const uint8_t script[] = {CREW_WAIT, 0, 60};
    const CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9803},
                              {.id = 9805, .data = script, .size = sizeof script}};
    JobPlan plan = {.building = 509000, .tools = TOOL(9527), .tracks = cast, .burglars = 3};
    begin(60);
    tap(PAD_C); tap(PAD_DOWN); tap(PAD_DOWN); tap(PAD_DOWN);
    shown(2, "Ken Addison");
    shown(5, "Sender");
    tap(PAD_A);
    check(0, 1, 0, "Signal fehlt"); // no sender yet, menu must remain usable
    shown(3, "Wartet auf Funk");
    shown(3, "Ken Addison");
    tap(PAD_C); tap(PAD_A);
    check(1, 0, 0, NULL);
    tap(PAD_C); tap(PAD_DOWN); tap(PAD_DOWN); tap(PAD_LEFT); tap(PAD_A);
    check(1, 15, 0, NULL);
    tap(PAD_C); tap(PAD_A); // skip the mandatory third burglar
    check(0, 2, 0, NULL); // Ken sent on tick one, Matt listened again on tick two
    walk(PAD_RIGHT, 2);
    tap(PAD_C); tap(PAD_DOWN); tap(PAD_RIGHT); tap(PAD_A); // 5 seconds
    check(0, 19, 0, NULL);
    tap(PAD_START);
    hold(0, 19); // first simulated tick: Matt waits for Ken
    shown(3, "Wartet auf Funk");
    hold(PAD_C, 10);
    shown(3, "Wartet");
    tap(PAD_B); // interrupt real playback and rebuild preview
    hold(0, 2);
    check(0, 19, 0, NULL);
    tap(PAD_C); tap(PAD_UP); tap(PAD_A); // clear Matt only
    check(0, 0, 0, NULL);
    tap(PAD_B);
    run(&plan, 0);
    assert(world.tracks[1].size == 7 && world.tracks[2].data == script);
}

static void longWait(void)
{
    JobPlan plan = {.building = 509000};
    begin(60);
    tap(PAD_C); tap(PAD_LEFT);
    shown(2, "1/3 Sek.");
    tap(PAD_LEFT); // wrap to three minutes; duration persists on reopening
    for (unsigned i = 0; i < 34; ++i)
    {
        if (i) tap(PAD_C);
        tap(PAD_A); hold(0, 32);
    }
    check(0, 34 * 540, 0, NULL);
    shown(0, "102:00");
    tap(PAD_C); tap(PAD_UP); tap(PAD_UP); tap(PAD_A);
    shown(0, "Zeit 00:00");
    tap(PAD_B);
    run(&plan, 0);
}

static void caught(void)
{
    const BuildingFloor *f = buildingFloor(buildingFind(509105), 0);
    const BuildingObject *o = buildingObject(f, 0);
    uint8_t script[7];
    CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 508500, .data = script}};
    CrewAction inspect = {o->state & BUILDING_OPEN ? CREW_OPEN : CREW_CLOSE, 6, f->base + o->offset, 0};
    cast[1].size = crewWrite(script, sizeof script, inspect);
    JobPlan plan = {.building = 509105, .tracks = cast, .guards = 1};
    begin(50);
    tap(PAD_C); tap(PAD_A); // wait; this guard notices a door in the wrong state
    check(0, 2, 0, "Plan gescheitert");
    tap(PAD_START);
    hold(PAD_C, 5);
    run(&plan, -1);
    assert(playing && world.crew.result == CREW_CAUGHT && (world.crew.flags & CREW_SURROUNDED));
}

static void loadSolo(void)
{
    JobPlan plan = {.building = 509000, .tools = TOOL(9510) | TOOL(9527)};
    begin(60);
    file(0, 1, 0);
    hold(0, 15);
    check(0, 214, 190, "geladen");
    tap(PAD_START);
    hold(PAD_C, 140);
    run(&plan, 1);
    assert(world.crew.ticks == 215 && jobLoot(&world, 0) == 190);
}

static void rejectLoad(const JobPlan *plan, int multi, int shift, const char *why)
{
    begin(60);
    tap(PAD_RIGHT);
    file(multi, 1, shift);
    check(0, 1, 0, why);
    tap(PAD_B);
    check(0, 0, 0, NULL);
    tap(PAD_B);
    run(plan, 0);
}

static void files(void)
{
    static const uint8_t wait[] = {CREW_WAIT, 0, 60};
    static CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9803},
                               {.id = 9805, .data = wait, .size = sizeof wait}, {.id = 9832}};
    JobPlan plan = {.building = 509000, .tools = TOOL(9510)};
    static uint8_t campaign[876] = {'C', 'A', 1}, scratch[STORAGE_PLAN_CAPACITY];
    assert(storageWrite(1, STORAGE_GAME, campaign, sizeof campaign));
    loadSolo(); // full route from a previous playPlan, extra tools are fine
    plan.tools = 0;
    rejectLoad(&plan, 0, 0, "Werkzeug fehlt");
    plan.tools = TOOL(9510);
    plan.building = 509001;
    rejectLoad(&plan, 0, 0, "Falsches Ziel");
    plan.building = 509000;
    rejectLoad(&plan, 0, -1, "Kein Plan");

    // Slot 2: campaign and plan records coexist. Edit two tracks, leave one
    // empty and keep one ROM script. Left wraps back to the full kiosk route.
    plan.tracks = cast;
    plan.burglars = 4;
    begin(60);
    tap(PAD_RIGHT);
    tap(PAD_C); tap(PAD_A);
    walk(PAD_RIGHT, 2);
    file(1, 0, 1);
    check(1, 2, 0, "gespeichert");
    tap(PAD_B); tap(PAD_B); tap(PAD_B);
    run(&plan, 0);
    assert(storageRead(1, STORAGE_GAME, scratch, sizeof scratch) == sizeof campaign);
    assert(!memcmp(scratch, campaign, sizeof campaign));
    begin(50);
    file(1, 1, 1);
    check(0, 1, 0, "geladen");
    tap(PAD_C); tap(PAD_A);
    check(1, 2, 0, NULL);
    tap(PAD_B); tap(PAD_B); tap(PAD_B);
    run(&plan, 0);
    assert(world.tracks[0].size == 4 && world.tracks[2].data == wait);
    cast[1].id = 9804;
    rejectLoad(&plan, 1, 1, "andere Bande");
    cast[1].id = 9803;
    cast[2].size = 0;
    rejectLoad(&plan, 1, 1, "andere Bande");

    // Slot 3: never confirm on held A, cancellation or selection change.
    plan.burglars = 2;
    begin(50);
    walk(PAD_RIGHT, 2);
    file(1, 0, -1);
    check(0, 2, 0, "gespeichert");
    tap(PAD_RIGHT);
    file(1, 0, 0);
    tap(PAD_RIGHT); tap(PAD_A); // change to occupied slot 1, must ask again
    tap(PAD_B);
    file(1, 1, -1);
    check(0, 2, 0, "geladen");
    tap(PAD_RIGHT);
    file(1, 0, 0);
    tap(PAD_A); // explicit overwrite
    check(0, 3, 0, "gespeichert");
    tap(PAD_B); tap(PAD_B); tap(PAD_B); tap(PAD_B);
    run(&plan, 0);
    assert(prompts == 3);
    loadSolo();
    begin(60);
    file(1, 1, -1);
    check(0, 3, 0, "geladen");
    tap(PAD_B); tap(PAD_B); tap(PAD_B); tap(PAD_B);
    run(&plan, 0);

    // Storage CRC can be valid while the editor payload is truncated.
    unsigned short n = storageRead(2, STORAGE_PLAN, scratch, sizeof scratch);
    assert(n > 1 && storageWrite(2, STORAGE_PLAN, scratch, n - 1));
    rejectLoad(&plan, 1, -1, "Speicherfehler");
}

static void protectedSlots(void)
{
    const JobPlan plan = {.building = 509000};
    uint8_t record[40] = {1, 0, 0, 0, 5, 0};
    memset(storageHostSRAM, 0, sizeof storageHostSRAM);
    assert(storageWrite(0, STORAGE_GAME, record, 29)); // even with a missing plan
    record[0] = 2;
    assert(storageWrite(1, STORAGE_GAME, record, 40));
    assert(storageWrite(1, STORAGE_PLAN, record, 6));
    assert(storageWrite(2, STORAGE_PLAN, record, 6)); // orphan kiosk record
    storageHostWritesLeft = 100;
    begin(60);
    tap(PAD_RIGHT);
    for (unsigned i = 0; i < 3; ++i)
    {
        file(0, 0, i != 0);
        check(0, 1, 0, "gesch");
    }
    tap(PAD_B); tap(PAD_B);
    run(&plan, 0);
    assert(!prompts && storageHostWritesLeft == 100);
    storageHostWritesLeft = -1;
    assert(storageWrite(1, STORAGE_GAME, (const uint8_t *)"CA\1", 3));
    begin(60);
    tap(PAD_RIGHT);
    file(0, 0, 1);
    tap(PAD_A);
    check(0, 1, 0, "gespeichert");
    tap(PAD_B); tap(PAD_B);
    run(&plan, 0);
    assert(prompts == 1);
}

int main(void)
{
    kiosk(50, 0);
    kiosk(60, 0);
    kiosk(50, 1);
    kiosk(60, 1);
    radio();
    longWait();
    caught();
    files();
    protectedSlots();
    puts("Planner: PAL/NTSC replay, radio, capture, crew slots and kiosk protection passed");
}
