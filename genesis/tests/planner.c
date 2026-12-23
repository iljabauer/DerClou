// Host modules: planner, editor and the mission test modules.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "planner.h"
#include "police.h"
#include "panel.h"

#define TOOL(id) (1UL << ((id) - MARKET_TOOL))
static Job world;
static char panel[8][41];
static unsigned hz, frame, selected, replayStart, playing, patrols, draws;
static unsigned short pad[6000];
static unsigned length;

typedef struct { unsigned frame, slot, tick, loot; const char *status; unsigned row; } Check;
static Check checks[32];
static unsigned count, cursor;

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && slot < j->plan.burglars);
    assert(slot == j->selected);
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
    if (exclusive == 30 * (271 - world.scheduler.guardRate / 2)) ++patrols;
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
    frame = length = count = cursor = playing = replayStart = draws = patrols = 0;
    tap(PAD_A);
}

static void run(const JobPlan *plan, int expected)
{
    assert(playPlan(plan, (unsigned short)hz, &world) == expected);
    assert(cursor == count && draws);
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
    shown(5, "X/Y");
    shown(5, "Z");
    shown(7, "Holzt" UE "r");
    tap(PAD_Z); tap(PAD_B);
    check(0, 28, 0, NULL);
    shown(3, "Brecheisen");
    tap(PAD_A);
    hold(0, 4);
    check(0, 73, 0, NULL);
    shown(3, "A: Ziel schliessen");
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
    shown(3, "A: Ziel schliessen"); // bag behind reach; only the till remains
    shown(7, "Kasse");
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
    assert(playing && frame - replayStart == frames && patrols >= 71);
    assert(world.crew.result == CREW_FINISHED && world.crew.ticks == 215 && jobAtCar(&world));
    assert(jobLoot(&world, 0) == 190 && !world.skipped && world.tracks[0].size == 61);
    assert(world.crew.actors[0].x == 44 && world.crew.actors[0].y == 174);
}

// Compact pad notation shared with the emulator routes. Allow the preview
// to seek after each confirmation or undo (16 ticks per update).
static void route(const char *s)
{
    static const char keys[] = "LRUDABCXYZ";
    static const unsigned short buttons[] = {
        PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN, PAD_A, PAD_B, PAD_C, PAD_X, PAD_Y, PAD_Z
    };
    while (*s)
    {
        const char *key = strchr(keys, *s++);
        assert(key);
        unsigned n = 0;
        while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
        for (unsigned i = 0; i < (n ? n : 1); ++i)
        {
            tap(buttons[key - keys]);
            if (*key == 'A' || *key == 'B') hold(0, 20);
        }
    }
}

static void targets(unsigned rate)
{
    const CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9840}};
    JobPlan plan = {.building = 509000, .tools = TOOL(9510), .tracks = cast,
                    .burglars = 2, .randomBelow = roll};
    begin(rate);
    route("XYZ");
    check(0, 0, 0, "Stell dich");
    route("R23U5AU39AZ");
    check(0, 136, 0, "Eine Zigarren");
    shown(3, "Geld");
    shown(4, "Schliessen");
    route("U");
    shown(2, "Schliessen");
    route("B");
    shown(3, "Eine Zigarren");
    // Drop cigars and cash separately at (90,86), then face both bags
    // and the empty safe from (86,86). Each target must be one X/Y stop.
    route("ACU2AACU2AL2DU");
    check(0, 176, 0, NULL);
    shown(7, "Beutesack");
    shown(3, "Eine Zigarren");
    hold(PAD_Y, rate); hold(0, 1);
    shown(3, "Geld nehmen");
    route("Y");
    shown(7, "Wertschrank");
    shown(3, "Ziel schliessen");
    route("Y");
    shown(3, "Eine Zigarren");
    hold(PAD_X, rate); hold(0, 1);
    shown(7, "Wertschrank");
    tap(PAD_X | PAD_Y);
    shown(7, "Wertschrank");
    route("ZC");
    shown(7, "Wertschrank");
    route("XCU3A"); // C Close cannot silently switch from bag to safe
    check(0, 176, 0, "Nicht m" OE "glich");
    shown(3, "Geld nehmen");
    route("ZB");
    shown(3, "Geld nehmen");
    route("A");
    check(0, 185, 90, NULL);
    route("B");
    check(0, 176, 0, NULL);
    route("YZA");
    check(0, 185, 90, NULL);
    route("CA");
    check(1, 0, 0, NULL);
    tap(PAD_B);
    run(&plan, 0);
    assert(!patrols && !playing);
}

// desktop/kiosk.c, using full tracks even for an idle partner. The supplied
// roll returns bound-1 on replay; it asserts if browsing consumes a draw.
static void desktopKiosk(unsigned rate)
{
    static const struct {
        const char *keys;
        unsigned ticks, cash, cigars, totals[2][3]; // walk/wait/work
    } cases[] = {
        {"R23U5AU32R5A2L5D37L23CA", 215, 190, 0, {{130,0,84},{0,0,0}}},
        {"CDL3ACAR13U5AU39A3D44L13", 202, 90, 100, {{0,180,0},{114,0,87}}},
        {"R23U5AU39AZRAAD7R5A2L5D37L23CACDL3A", 271, 280, 100, {{144,0,126},{0,180,0}}},
        {"R23U5AU39AZRAAZA2D7R5A2CU2RAL5D37L23CACDL3AR13U33CDR3ACDACDAAD33L13",
         298, 280, 100, {{144,0,153},{92,189,9}}},
        {"CDL3ACAR13U5ZAZA2U32R5ZAZDAA2L5D37L13", 294, 190, 0, {{0,180,0},{110,0,183}}},
        {"R23U5AU39A2D44L23CACDL3A", 213, 0, 100, {{134,0,78},{0,180,0}}},
        {"CDACA", 4, 0, 0, {{0,3,0},{0,0,0}}}
    };
    const CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9840}};
    JobPlan plan = {.building = 509000, .tracks = cast, .burglars = 2, .randomBelow = roll};
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i)
    {
        plan.tools = i == 4 ? TOOL(9503) | TOOL(9504) : i == 6 ? 0 : TOOL(9510);
        begin(rate);
        route(cases[i].keys);
        hold(PAD_START, 1);
        hold(PAD_C, (cases[i].ticks * rate + 95) / 96);
        run(&plan, 1);
        assert(frame == length && world.crew.ticks == cases[i].ticks && patrols);
        assert(jobAtCar(&world) && !world.skipped && !world.crew.calls && !world.crew.flags);
        assert(jobLoot(&world, 9602) == cases[i].cash && jobLoot(&world, 9610) == cases[i].cigars);
        for (unsigned slot = 0; slot < 2; ++slot)
        {
            const CrewActor *a = &world.crew.actors[slot];
            const unsigned *expected = cases[i].totals[slot];
            assert(a->ended && a->x == 44 + 20 * slot && a->y == 174);
            assert(a->walkTicks == expected[0] && a->waitTicks == expected[1] && a->workTicks == expected[2]);
        }
    }
    printf("Planner %u Hz: X/Y targets, Z actions and seven Profi kiosk routes passed\n", rate);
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
    begin(60);
    tap(PAD_C); tap(PAD_UP); tap(PAD_DOWN);
    shown(2, "Wechseln");
    tap(PAD_B); tap(PAD_B);
    run(&plan, 0);
    assert(!world.tracks[1].size && world.tracks[2].data == script);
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

static void playbackControls(unsigned rate)
{
    static const uint8_t script[] = {CREW_WAIT, 0, 60};
    CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9803, .data = script, .size = sizeof script}};
    JobPlan plan = {.building = 509000, .tracks = cast, .burglars = 2};
    begin(rate);
    walk(PAD_RIGHT, 2);
    tap(PAD_START);
    tap(PAD_A);
    check(1, 0, 0, NULL);
    tap(PAD_B); // back to Matt, never edit the fixed partner
    check(0, 2, 0, NULL);
    tap(PAD_START);
    hold(PAD_A, rate); // single edge; clock continues
    check(1, 3, 0, NULL);
    tap(PAD_UP); // no radio; Start must still open the flight prompt
    tap(PAD_START);
    hold(0, rate);
    check(1, 3, 0, "fliehen?");
    tap(PAD_B);
    tap(PAD_A);
    check(0, 3, 0, NULL);
    hold(0, rate);
    tap(PAD_START);
    tap(PAD_A);
    run(&plan, 1);
    assert(world.crew.result == CREW_FINISHED && world.crew.ticks == 6);
    assert(world.crew.flags == POLICE_EMERGENCY && world.tracks[1].data == script);
}

static void encouragement(unsigned rate)
{
    static const uint8_t script[] = {CREW_WAIT, 0, 60};
    CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9803, .data = script, .size = sizeof script},
                        {.id = 9805, .data = script, .size = sizeof script}};
    JobPlan plan = {.building = 509000, .tools = TOOL(9527), .tracks = cast,
                    .burglars = 3, .randomBelow = roll};
    begin(rate);
    tap(PAD_START);
    shown(7, "Funken  0");
    tap(PAD_UP);
    shown(1, "Funken an alle");
    shown(2, "Es l" AE "uft hervorragend!");
    shown(3, "Strengt Euch mehr an!");
    shown(4, "Lieber nicht funken.");
    tap(PAD_UP); tap(PAD_A); // explicit cancel
    tap(PAD_UP); tap(PAD_RIGHT);
    shown(1, "Funken an Ken Addison");
    tap(PAD_B); // cancel without leaving playback
    tap(PAD_UP); tap(PAD_C);
    tap(PAD_UP); tap(PAD_START);
    shown(7, "Funken  0");
    tap(PAD_UP); tap(PAD_A);
    shown(7, "Funken  1");
    tap(PAD_B); tap(PAD_START); // replay clears encouragement
    shown(7, "Funken  0");
    tap(PAD_A);
    hold(0, rate - 3);
    check(1, 3, 0, NULL);
    tap(PAD_UP); tap(PAD_DOWN); tap(PAD_A); // too early to push the team: -15
    tap(PAD_UP); tap(PAD_LEFT); // wrap to Briggs without moving the camera
    shown(1, "Funken an Herbert Briggs");
    shown(2, "Komm schon, tu etwas f" UE "r Dein Geld!");
    shown(3, "Bleib ruhig, Du hast genug Zeit!");
    shown(4, "Du arbeitest ja schon wie Gludo!");
    shown(5, "Lieber nicht funken.");
    tap(PAD_DOWN); tap(PAD_DOWN);
    hold(0, rate);
    check(1, 3, 0, NULL);
    hold(PAD_A, 4); // confirm once and resume with the same phase
    shown(7, "Funken  2");
    shown(7, "Stimmung  142");
    hold(0, 4 * rate - 4);
    check(1, 15, 0, NULL);
    shown(7, "Stimmung  126");
    tap(PAD_START); tap(PAD_A);
    run(&plan, 1);
    assert(world.crew.calls == 2 && world.lookout.callValue == -30 && patrols == 5);
    assert(world.crew.flags == CREW_EMERGENCY && world.crew.ticks == 15);
    assert(world.lookout.known[2] == 96 && world.plan.people[2]->known == 120);
    assert(!world.tracks[0].size && world.tracks[1].data == script && world.tracks[2].data == script);

    plan.burglars = 2;
    begin(rate);
    tap(PAD_START);
    tap(PAD_UP); tap(PAD_RIGHT);
    shown(1, "Funken an Ken Addison");
    tap(PAD_B); tap(PAD_A); // follow Ken instead
    tap(PAD_UP); tap(PAD_RIGHT);
    shown(1, "Funken an Matt Stuvysunt");
    tap(PAD_UP); tap(PAD_UP); tap(PAD_A);
    tap(PAD_START); tap(PAD_A);
    run(&plan, 1);
    assert(world.crew.calls == 1 && world.lookout.known[0] == 160 && world.lookout.known[1] == 10);
}

static uint16_t effort(void *context, uint16_t exclusive)
{
    unsigned tick = world.crew.ticks;
    if (exclusive == 15 && ((tick <= 1800 && !(tick % 15)) || tick == 1910)) return 1;
    return roll(context, exclusive);
}

static void exhaustion(unsigned rate)
{
    // Frank paces beside the car while the camera stays on Matt. Force
    // his 121st fatigue increase at 1910. At both rates the automatic
    // rest at 1911 and the resumed step at 1912 share one accelerated frame.
    uint8_t script[192 * 4 + 3];
    CrewTrack cast[] = {{.id = MARKET_MATT}, {.id = 9804, .data = script}};
    for (unsigned i = 0; i < 192; ++i)
    {
        CrewAction walk = {CREW_GO, 10, i & 1 ? CREW_LEFT : CREW_RIGHT, 0};
        assert(crewWrite(script + i * 4, 4, walk) == 4);
    }
    assert(crewWrite(script + 192 * 4, 3, (CrewAction){CREW_WAIT, 540, 0, 0}) == 3);
    cast[1].size = sizeof script;
    JobPlan plan = {.building = 509000, .tracks = cast, .burglars = 2,
                    .randomBelow = effort};
    begin(rate);
    hold(PAD_START, 1);
    hold(PAD_C, (1911 * rate + 95) / 96 - 1);
    check(0, 1910, 0, "Blick:");
    hold(PAD_C, 1);
    check(0, 1912, 0, "Uff, ich muss eine Pause machen. Bin");
    shown(3, "total fertig. Einen Moment, bitte...");
    shown(4, "Frank Meier");
    shown(0, "Matt Stuvysunt");
    hold(PAD_C, 2 * rate - 1);
    check(0, 2102, 0, "Uff, ich muss eine Pause machen. Bin");
    shown(4, "Frank Meier");
    hold(PAD_C, 1);
    check(0, 2104, 0, "Blick:");
    tap(PAD_START);
    tap(PAD_A);
    run(&plan, 1);
    assert(world.crew.actors[1].walkTicks == 1920 && world.crew.actors[1].waitTicks == 184);
    assert(!world.lookout.warningCount && world.lookout.deriTime == 3);
}

static void moraleFlight(unsigned rate)
{
    MarketPerson matt = *marketPerson(MARKET_MATT);
    matt.mood = 35;
    JobPlan plan = {.building = 509000, .people = {&matt}, .randomBelow = roll};
    begin(rate);
    walk(PAD_RIGHT, 18);
    tap(PAD_START);
    shown(7, "Stimmung  39");
    hold(PAD_C, rate);
    shown(1, "Verdammt, alles");
    shown(5, "hauen wir ab...");
    tap(PAD_A);
    run(&plan, 1);
    assert(world.crew.ticks == 15 && world.crew.actors[0].walkTicks == 14);
    assert(world.lookout.fled && world.crew.flags == CREW_EMERGENCY);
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

int main(void)
{
    targets(50);
    targets(60);
    desktopKiosk(50);
    desktopKiosk(60);
    kiosk(50, 0);
    kiosk(60, 0);
    kiosk(50, 1);
    kiosk(60, 1);
    radio();
    playbackControls(50);
    playbackControls(60);
    encouragement(50);
    encouragement(60);
    exhaustion(50);
    exhaustion(60);
    moraleFlight(50);
    moraleFlight(60);
    longWait();
    caught();
    puts("Planner: PAL/NTSC replay, exhaustion, radio, capture and temporary crew plans passed");
}
