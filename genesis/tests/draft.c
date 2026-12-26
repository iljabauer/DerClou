// One work-RAM editor. Use the actual mission setup, command loop and seek.
#include "editor.h"
#include "mission.h"
#include "panel.h"
#include "password.h"
#include "planner.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Campaign campaign;
static Mission mission;
static Job world;
static char rows[8][41];
static unsigned rate, replace, discard, clear, full;
static const char *keys;
static unsigned idle;
static unsigned short held;

void plannerDraw(const Job *j, unsigned short slot)
{
    assert(j == &world && slot == j->selected && slot < j->plan.burglars);
}

void panelClear(void)
{
    for (unsigned i = 0; i < 8; ++i) memset(rows[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *s, unsigned short ink)
{
    assert(y < 8 && x + strlen(s) <= 40 && (ink == PAPER || ink == GOLD));
    while (*s)
    {
        assert(rows[y][x] == ' ' && (unsigned char)*s - 32u < PANEL_FONT_COUNT);
        rows[y][x++] = *s++;
    }
}

void panelShow(void)
{
    if (strstr(rows[2], "ersetzen?")) ++replace;
    if (strstr(rows[2], "verwerfen?")) ++discard;
    if (strstr(rows[2], "Diese Spur")) ++clear;
    if (strstr(rows[2], "Plan voll")) ++full;
}

unsigned short padRead(void) { return held; }

unsigned short nextFrame(void)
{
    if (idle) { --idle; return held = 0; }
    // '.' leaves enough frames to seek through a full 8064-tick wait track.
    static const char buttons[] = "LRUDABCXYZS.!";
    static const unsigned short codes[] = {
        PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN, PAD_A, PAD_B, PAD_C, PAD_X, PAD_Y, PAD_Z, PAD_START, 0, 0
    };
    const char *next = strchr(buttons, *keys);
    if (!next || !*next) fprintf(stderr, "Unexpected input: %s / %s\n", rows[0], rows[2]);
    assert(next && *next);
    idle = *keys == '!' ? 5000 : *keys == '.' ? 540 : 1;
    ++keys;
    return held = codes[next - buttons];
}

static void run(const CampaignCrew *crew, const char *input, int result)
{
    Campaign before = campaign;
    memset(&mission, 0xa5, sizeof mission);
    memset(&world, 0x5a, sizeof world);
    assert(missionPrepare(&mission, &campaign, crew));
    replace = discard = clear = full = held = idle = 0;
    keys = input;
    assert(playDraft(&mission, &campaign, rate, &world) == result);
    if (result && !campaignForced(&before)) campaignAdvance(&before, 27153);
    assert(!*keys && !memcmp(&before, &campaign, sizeof before));
}

static void ordinary(void)
{
    CampaignCrew crew = {509001, {MARKET_MATT, 9840}, 9840, 15, 0};
    assert(!plannerCrew() && passwordDecode("CJAE8BHDCEBH2ASFEZACDSACS68", &campaign));
    assert(marketRecruit(&campaign.contacts, 9840, 1));
    char code[PASSWORD_MAX+1], after[PASSWORD_MAX+1];
    assert(passwordEncode(&campaign, code));
    run(&crew, "RRRCACDACX", 0); // Matt walks; Justin waits; keep Justin selected
    assert(plannerCrew() && world.selected == 1 && world.crew.ticks == 3);
    assert(passwordEncode(&campaign, after) && !strcmp(code, after));
    assert(passwordDecode(code, &campaign));
    run(&crew, ".CX", 0);
    assert(world.selected == 1 && world.crew.ticks == 3 && world.tracks[0].size == 4);
    run(&crew, ".CACX", 0);
    assert(!world.selected && world.crew.ticks == 3 && world.tracks[1].size == 3);
    // Buying equipment and making a repair are compatible. No saved RNG.
    marketSet(&campaign.shop.owned, 9527, 1);
    campaign.cars[14].state = 83;
    campaignAdvance(&campaign, 443);
    run(&crew, ".RCX", 0);
    assert(!replace && world.crew.ticks == 4 && mission.car.state == 83 &&
           mission.plan.rng == campaign.rng && !world.plan.rng && world.lookout.radio);
    marketSet(&campaign.shop.owned, 9510, 0);
    run(&crew, "B", 0);
    assert(replace && plannerCrew()->car == 15);
    marketSet(&campaign.shop.owned, 9510, 1);
    CampaignCrew other = crew;
    other.car = 14;
    marketSet(&campaign.shop.owned, 14, 1);
    run(&other, "C", 0);
    assert(replace && plannerCrew()->car == 15);
    other = crew;
    other.people[1] = other.driver = 9802;
    run(&other, "B", 0);
    assert(replace && plannerCrew()->driver == 9840);
    run(&crew, ".CUABX", 0); // cancel clear, leave with X
    assert(clear && world.crew.ticks == 4);
    run(&crew, ".CUAAB", 0); // clear Matt; B on empty keeps Justin
    assert(clear && plannerCrew() && !world.crew.ticks);
    run(&crew, "CACX", 0);
    assert(world.crew.ticks == 3 && world.selected == 1 && !world.tracks[0].size);
    run(&crew, ".CYBX", 0);
    assert(discard && plannerCrew() && world.crew.ticks == 3);
    run(&other, "ARCX", 0);
    assert(replace && plannerCrew()->driver == 9802 && world.crew.ticks == 1);
    run(&other, ".CYA", 0);
    assert(discard && !plannerCrew());
    marketSet(&campaign.shop.owned, 1, 1);
    CampaignCrew three = {509001, {MARKET_MATT, 9802, 9840}, 9802, 1, 0};
    run(&three, "CDACX", 0);
    three.driver = 9840;
    run(&three, "B", 0); // same tracks; different driver
    assert(replace && plannerCrew()->driver == 9802);
    three.driver = 9802;
    run(&three, ".CYA", 0);
    assert(!plannerCrew());
}

static void largest(void)
{
    CampaignCrew pair = {509000, {MARKET_MATT, 9840}, 9840, 15, 0};
    campaignInit(&campaign);
    campaign.buildings[0] = (CampaignBuilding){255, 0, 1, 0};
    marketSet(&campaign.shop.owned, 15, 1);
    run(&pair, "B", 0);
    assert(plannerCrew() && plannerCrew()->car == 15);
    static char input[EDITOR_BYTES + 6];
    for (unsigned i = 0; i < EDITOR_BYTES; i += 3) memcpy(input + i, "CDA", 3);
    strcpy(input + EDITOR_BYTES, "CDACX");
    run(&pair, input, 0);
    assert(full && world.crew.ticks == EDITOR_BYTES);
    run(&pair, ".SZ.X.A.B.CX", 0); // seek the last two waits, switch and resume editing
    assert(world.crew.ticks == EDITOR_BYTES);
    run(&pair, ".CAB", 0);
    assert(world.selected == 1 && world.tracks[0].size == EDITOR_BYTES);
    for (unsigned i = 0; i < EDITOR_BYTES; i += 3)
        assert(!memcmp(world.tracks[0].data + i, (uint8_t[]){CREW_WAIT, 0, 3}, 3));
    run(&pair, "CA.B.CX", 0);
    assert(world.crew.ticks == EDITOR_BYTES - 3);
    run(&pair, ".CYA", 0);
    assert(!plannerCrew());
    run(&pair, "CDZURACX", 0);
    run(&pair, ".SZAB.CX", 0);
    assert(plannerCrew() && world.crew.ticks == 7 && !world.selected);
    run(&pair, ".SSA.", 1);
    assert(!plannerCrew() && world.crew.ticks == 8 && world.tracks[0].size == 3);
    run(&pair, "CYA", 0);
    assert(!world.crew.ticks && !plannerCrew());
    // Regular kiosk: leave after forcing the door. Re-enter with
    // fresh mission storage and check both preview and final loot.
    marketSet(&campaign.shop.owned, 9510, 1);
    #define TEN(k) k k k k k k k k k k
    run(&pair, TEN("R") TEN("R") "RRRUUUUUA.CX", 0);
    assert(world.crew.ticks == 73);
    assert(!world.plan.rng && !world.plan.randomBelow && !world.practice[0].uses[1]);
    run(&pair, "." TEN("U") TEN("U") TEN("U") "UURRRRRA.A.CX", 0);
    assert(world.crew.ticks == 149 && jobLoot(&world, 0) == 190);
    assert(!world.plan.rng && !world.plan.randomBelow && !world.practice[0].uses[1]);
    run(&pair, ".LLLLL" TEN("D") TEN("D") TEN("D") "DDDDDDD" TEN("L") TEN("L") "LLLSSA!", 1);
    #undef TEN
    assert(!plannerCrew() && world.crew.ticks == 215 && jobAtCar(&world) && jobLoot(&world, 0) == 190);
    assert(world.plan.rng && world.practice[0].uses[1] == 2 && !world.practice[1].uses[1]);
}

static void kioskCrew(void)
{
    campaignInit(&campaign);
    campaign.buildings[0] = (CampaignBuilding){255, 5, 1, 0};
    marketSet(&campaign.shop.owned, 17, 1);
    CampaignCrew crew = {GAME_KIOSK, {MARKET_MATT, MARKET_MALOYA, 9840, 9845}, 9840, 17, 0};
    run(&crew, "CACACACDACX", 0);
    assert(world.selected == 3 && world.crew.ticks == 3 && plannerCrew()->driver == 9840);
    crew.people[3] = 0;
    run(&crew, "B", 0);
    assert(replace && plannerCrew()->people[3] == 9845);
    crew.people[3] = 9845;
    run(&crew, ".CAB", 0); // exit on Matt's empty track
    assert(!world.selected && world.tracks[3].size == 3);
    run(&crew, "SAAAZSA.", 1); // review the fourth person's wait before playback
    assert(!plannerCrew() && world.crew.ticks == 4 && jobAtCar(&world));
    for (unsigned i = 0; i < 4; ++i)
        assert(world.crew.actors[i].waitTicks == (i == 3 ? 3 : 0));
    // Save four populated tracks and verify a single clear preserves the rest.
    run(&crew, "CDACACDACACDACACDACX", 0);
    run(&crew, ".CUAACX", 0);
    assert(clear && world.selected == 3);
    // The preview detaches the live track. Inspect the other three while
    // the cleared track is selected, then switch to check its empty stream.
    run(&crew, "CX", 0);
    for (unsigned i = 0; i < 4; ++i) assert(world.tracks[i].size == (i == 3 ? 0 : 3));
    run(&crew, "CA.CX", 0);
    assert(!world.selected && world.crew.ticks == 3 && !world.tracks[3].size);
    run(&crew, ".CYA", 0);
    crew.people[3] = 0;
    run(&crew, "CACACDACX", 0);
    run(&crew, ".CX", 0);
    assert(world.selected == 2 && world.crew.ticks == 3 && world.plan.burglars == 3);
    run(&crew, ".CYA", 0);
}

static void finale(void)
{
    campaignInit(&campaign);
    campaign.phase = CAMPAIGN_TOWER_JOB;
    campaign.buildings[18].has = 1;
    const CampaignCrew *tower = campaignForced(&campaign);
    run(tower, "CDACX", 0);
    campaign.phase = CAMPAIGN_LAST_JOB;
    campaign.buildings[18].has = 0;
    campaign.buildings[18].completed = 1;
    campaign.buildings[19].has = 1;
    const CampaignCrew *last = campaignForced(&campaign);
    run(last, "B", 0);
    assert(replace && plannerCrew()->building == CAMPAIGN_TOWER);
    run(last, "ACACX", 0);
    assert(replace && world.crew.ticks == 3);
    run(last, ".SAYB.CX", 0); // inspect a mandatory track, then return to Matt
    assert(!replace && !world.selected && world.crew.ticks == 3);
    for (unsigned i = 1; i < 4; ++i)
        assert(world.tracks[i].size && world.tracks[i].data == patrolFind(CAMPAIGN_STARFORD)->script[i-1].data);
    run(last, ".CYA", 0);
    assert(!plannerCrew());
}

int main(void)
{
    for (rate = 50; rate <= 60; rate += 10)
    {
        ordinary();
        largest();
        kioskCrew();
        finale();
        printf("%u Hz: crew, replacement, discard, password, %u waits (%u bytes), ROM partners OK\n",
               rate, EDITOR_BYTES / 3, EDITOR_BYTES);
    }
}
