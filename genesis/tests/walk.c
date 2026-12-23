// Host pad driver for the street loop, including the real chapter, shop and
// password code. Only the VDP, controller and floor browser are stubbed.
#include "walk.h"
#include "agency.h"
#include "investigate.h"
#include "panel.h"
#include "password.h"
#include "random_game.h"
#include "streets.h"
#include "travel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifndef IS_PAL_SYSTEM
#define IS_PAL_SYSTEM 0
#endif
enum { HZ = IS_PAL_SYSTEM ? 50 : 60 };

static const char *keys;
static char rows[10][41];
static unsigned short held, here;
static unsigned surveys, closed, frames;
static unsigned holdC, waited, warnings;
static uint32_t observed;
static int inspected;
static const Campaign *current;
static int music;

void streetObserve(int active)
{
    assert(active != music && londonBuildingId(here));
    music = active;
}

void streetIllustration(unsigned short picture) { assert(picture); }
void streetStoryMusic(unsigned long scene) { assert(narrativeScene(scene)); }
void travelScene(unsigned short location)
{
    assert(location < LONDON_COUNT);
    here = location;
}

void panelClear(void)
{
    for (unsigned y = 0; y < 10; ++y) memset(rows[y], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(x + strlen(text) <= 40 && y < 10 && (color == GOLD || color == PAPER));
    while (*text)
    {
        assert(rows[y][x] == ' ' && (unsigned char)*text >= 32 && (unsigned char)*text <= 129);
        rows[y][x++] = *text++;
    }
}

void panelShow(void)
{
    if (strstr(rows[1], "Wenn ich hier noch weiter herumstehe,"))
    {
        assert(waited == 16 && strstr(rows[0], "Matt Stuvysunt"));
        assert(strstr(rows[2], "wachse ich fr" UE "her oder sp" AE "ter an."));
        ++warnings;
    }
    const char *wait = strstr(rows[9], "Warten abbrechen");
    if (!wait && !strstr(rows[9], "B Hotel")) return;
    if (wait)
    {
        unsigned hour, limit;
        assert(londonLocation(here)->actions & LONDON_WAIT);
        assert(sscanf(wait, "Warten abbrechen %u/%u", &hour, &limit) == 2);
        assert(limit == 16 && hour <= limit && (hour == 1 || hour == waited + 1));
        waited = hour;
    }
    char time[8];
    snprintf(time, sizeof time, "%02u:%02u", current->minute / 60, current->minute % 60);
    assert(!strncmp(rows[0] + 34, time, 5));
    int trade = 0;
    for (unsigned y = 2; y <= 7; ++y)
        if (strstr(rows[y], "Handel")) ++trade;
    assert(trade == agencyCanVisit(here));
    if (strstr(rows[8], "Geschlossen")) ++closed;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    assert(++frames < 20 * HZ);
    if (held == PAD_C && holdC)
    {
        --holdC;
        return held;
    }
    if (held == PAD_C && *keys == '+')
    {
        ++keys;
        return held = PAD_C | PAD_B;
    }
    if (held) return held = 0;
    switch (*keys++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'L': return held = PAD_LEFT;
        case 'R': return held = PAD_RIGHT;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'S': return held = PAD_START;
        default: fprintf(stderr, "Unexpected prompt: %s\n", rows[0]); assert(0); return 0;
    }
}

void investigate(unsigned long id)
{
    assert(id && id == londonBuildingId(here));
    observed = id;
    ++surveys;
    assert(*keys++ == 'B');
    here = LONDON_NONE;
}

void investigateInterior(unsigned long id, unsigned char knowledge)
{
    assert(id && id == londonBuildingId(here + 1));
    inspected = knowledge;
    assert(*keys++ == 'B');
    here = LONDON_NONE;
}

static void play(Campaign *c, const char *script)
{
    keys = script;
    inspected = -1;
    held = frames = surveys = observed = closed = waited = warnings = 0;
    here = LONDON_NONE;
    current = c;
    walkLondon(c);
    assert(!*keys && !music && !holdC);
}

static Campaign justin(void)
{
    Campaign c;
    assert(passwordDecode("CJAE8BG56EBH2ASFEZAAKT", &c));
    assert(c.minute == 892 && c.day == 712897 && c.wallet.money == 129);
    return c;
}

static void tanteEmma(void)
{
    Campaign c = justin();
    play(&c, "ADA" "DDDDA" "UAB" "DAA" "CCAB");
    // Room -> Holland -> Taxi -> Tante Emma. One hour of observation,
    // enter and leave before closing. A at 18:42 fails without costing time.
    assert(here == 12 && closed && strstr(rows[8], "18:00"));
    assert(c.minute == 892 + 10 + 8 + 20 + 60 + 5 + 7 + 120);
    assert(c.wallet.money == 129 && observed == 509001 && surveys == 1);
    assert(narrativeCount(&c.history, londonSceneId(11)) == 1);
    assert(narrativeCount(&c.history, londonSceneId(12)) == 1);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code));
    assert(passwordDecode(code, &c));
    assert(narrativeCount(&c.history, londonSceneId(11)) == 1);
    assert(narrativeCount(&c.history, londonSceneId(12)) == 1);
    assert(c.buildings[1].has && c.buildings[1].exactlyness == 128 && c.buildings[1].strike == 5);
    assert(c.minute == 1122 && c.wallet.money == 129);
    printf("Tante Emma at 18:42: %s\n", code);
}

static void inside(void)
{
    Campaign c = justin();
    play(&c, "ADADDDDA" "ADABUAB");
    // Inside LOOK costs 19 minutes in addition to the five-minute entry
    // and seven-minute exit. It reveals only what was already known.
    assert(here == 12 && inspected == 0 && !surveys && !c.buildings[1].has && c.minute == 961);
    play(&c, "ADADDDDA" "UAB" "DADABUAB");
    assert(here == 12 && inspected == 128 && surveys == 1 && c.minute == 1090);
    assert(c.buildings[1].exactlyness == 128 && c.buildings[1].strike == 5);
}

static void informationMenu(void)
{
    Campaign c = justin();
    uint32_t rng = c.rng;
    play(&c, "RABBB"); // general information and back to the hotel room
    assert(here == LONDON_ROOM && c.minute == 893 && c.rng == rng);
    play(&c, "ADADDDDA" "UAB" "LUUAARBBBB"); // two pages, one minute
    assert(here == 12 && c.minute == 992 && strstr(rows[5], "> Besichtigen"));
}

static void waiting(void)
{
    Campaign c = justin();
    holdC = HZ - 1;
    play(&c, "CB"); // release on the last frame before the repeat
    assert(here == LONDON_ROOM && waited == 1 && c.minute == 952 && !warnings);
    holdC = HZ;
    play(&c, "DC+RBB"); // B while holding C stops; Information retains the exit
    assert(here == LONDON_ROOM && waited == 2 && c.minute == 1073 && !warnings);
    assert(strstr(rows[3], "> Ugley Dog Hotel"));

    c = justin();
    holdC = 17 * HZ; // holding through Matt's thought cannot start a second wait
    play(&c, "CAB");
    assert(here == LONDON_ROOM && waited == 16 && warnings == 1);
    assert(c.day == 712898 && c.minute == 412 && c.wallet.money == 129);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    assert(c.day == 712898 && c.minute == 412);

    c = justin();
    c.minute = 1141 - 38; // Watling at 19:01. Wait at Mary's door until 08:01.
    holdC = 12 * HZ;
    play(&c, "ADARDDADD" "CAB");
    assert(here == LONDON_TOOLS && closed && waited == 13 && !warnings);
    assert(c.day == 712898 && c.minute == 489);
    c = justin();
    play(&c, "ADACRLB"); // C in the taxi leaves paging and the clock alone
    assert(here == LONDON_TAXI && !waited && c.minute == 910);
}

static void taxi(void)
{
    Campaign c = justin();
    play(&c, "ADA" "UA" "B"); // ...doch nicht! returns to the departure point
    assert(here == LONDON_HOLLAND && c.minute == 930);
    play(&c, "ADA" "RLDDAS" "UABB"); // taxi to Highgate, walk to grave
    assert(here == 23 && observed == 509006 && c.minute == 930 + 38 + 5 + 60);
    play(&c, "ADA" "DDDDADA" "AB"); // driver remembers last choice
    assert(here == 12 && c.minute == 1033 + 38 + 5 + 20);
    play(&c, "ADA" "AB"); // first stop is Postzug
    assert(here == LONDON_TRAIN && strstr(rows[3], "Beobachten") && strstr(rows[4], "Besichtigen"));
}

static void observe(void)
{
    Campaign c = justin();
    uint32_t rng = c.rng;
    // Three uninterrupted arrivals, then 21 search rolls and the Bobby.
    for (unsigned i = 0; i < 3 * 52; ++i) gameDraw(&rng, 255);
    unsigned strike = 0;
    for (unsigned i = 0; i < 22; ++i) strike += gameDraw(&rng, 6) == 1;
    play(&c, "ADADDDDA" "UUA" "BAB");
    // At 15:30 the next scheduled event is the 15:50 Bobby. Acknowledging
    // it with B ends the watch one minute later. No flat hour or map charge.
    const CampaignBuilding *info = campaignBuilding(&c, 509001);
    assert(c.minute == 951 && info->has && info->exactlyness == 10 && !surveys);
    assert(info->strike == strike && c.rng == rng);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    assert(c.minute == 951 && info->exactlyness == 10 && info->has);
    printf("Tante Emma at 15:51: %s\n", code);
    c = justin();
    play(&c, "ADADDDDA" "UUA" "CAAB");
    assert(c.day == 712898 && c.minute == 950 && info->exactlyness == 255 && info->strike);
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    printf("Tante Emma after 24 hours: %s\n", code);
}

static void restoreTrade(void)
{
    Campaign c = justin(), restored;
    play(&c, "ADADDDDA" "UUA" "BAB");
    campaignRetain(&c, 9602, 190);
    char code[PASSWORD_MAX+1], after[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &restored));
    for (int i = 0; i < 2; ++i)
    {
        Campaign *run = i ? &restored : &c;
        // Interrupt selection at Maloya and one cash offer. Extra browsing
        // after the restore must leave Matt with the same sale and next roll.
        current = run;
        held = frames = 0;
        keys = i ? "DDADUAABB" : "DDAABB";
        agencyTrade(run);
        assert(!*keys && !run->loot[2] && run->wallet.money > 129);
    }
    assert(passwordEncode(&c, code) && passwordEncode(&restored, after) && !strcmp(code, after));
    assert(gameDraw(&c.rng, 255) == gameDraw(&restored.rng, 255) && c.rng == restored.rng);
}

static void shops(void)
{
    Campaign c = justin();
    play(&c, "ADA" "RDDA" "DDA" "CDAB" "UAB");
    // C is ignored inside the shop. B from Handel resumes in the shop,
    // leaving then costs seven minutes in addition to the session's nine.
    assert(here == LONDON_WATLING && c.minute == 954 && c.wallet.money == 129);
    assert(marketContact(&c.contacts, MARKET_MARY)->flags & MARKET_KNOWS);
    assert(narrativeCount(&c.history, londonSceneId(LONDON_TOOLS)) == 1);
    c.minute = 1140 - 38; // open at departure, closed when Matt arrives
    play(&c, "ADA" "RDDA" "DDAB");
    assert(here == LONDON_TOOLS && c.minute == 1148);
    c.minute = 1141 - 38;
    play(&c, "ADA" "RDDA" "DDA" "CCCCCCCCCCCCC" "AB");
    assert(closed && here == LONDON_TOOLS && c.minute == 489 && c.day == 712898);
}

static void restrictions(void)
{
    Campaign c;
    assert(campaignCheckpoint(&c, 63, 0, CAMPAIGN_LONDON, 0, 1));
    narrativeRecord(&c.history, NARRATIVE_FREE_RIDE); // skip the first cab greeting
    play(&c, "ADAA" "UAAB"); // Palace guard refuses; observation never grants plans
    assert(here == 79 && strstr(rows[4], "Beobachten") && !music);
    assert(!campaignBuilding(&c, 509107)->has);
    assert(campaignCheckpoint(&c, 1 | (1UL << 24), 0, CAMPAIGN_LONDON, 0, 1));
    play(&c, "AUAUAB"); // completed Postzug still reachable on foot
    assert(here == LONDON_TRAIN && !strstr(rows[3], "Besichtigen"));
    assert(campaignCheckpoint(&c, 0, 0, CAMPAIGN_LONDON, 0, 0));
    play(&c, "AUAUAB"); // Postzug on foot before it unlocks
    assert(here == LONDON_TRAIN && !strstr(rows[3], "Besichtigen"));
    play(&c, "ADAB"); // B cancels first ticket before the taxi list
    assert(!narrativeCount(&c.history, NARRATIVE_FREE_RIDE));
    assert(!(marketContact(&c.contacts, 9821)->flags & MARKET_KNOWS));
    unsigned before = c.minute;
    play(&c, "ADA" "AAAB");
    assert(c.minute == before + 28 && here == LONDON_TAXI);
    assert(narrativeCount(&c.history, NARRATIVE_FREE_RIDE) == 1);
    assert(marketContact(&c.contacts, 9821)->flags & MARKET_KNOWS);

    c = justin();
    play(&c, "B");
    assert(c.minute == 892 && here == LONDON_ROOM);
    c.phase = CAMPAIGN_FLIGHT;
    play(&c, "");
    c.phase = CAMPAIGN_LONDON;
    ++c.burglaries;
    play(&c, "");
    --c.burglaries;
    c.ending = CAMPAIGN_PRISON;
    play(&c, "");
    assert(c.minute == 892);
}

static void interrupts(void)
{
    Campaign c;
    assert(campaignCheckpoint(&c, 31, 0, CAMPAIGN_LONDON, 0, 1));
    narrativeRecord(&c.history, NARRATIVE_FREE_RIDE);
    c.minute = 600;
    play(&c, "ADDDA" "AB"); // Maloya turns Matt away; no Handel or normal exit time
    assert(here == LONDON_HOLLAND && c.minute == 600 + 10 + 8 + 21);
    assert(narrativeCount(&c.history, 28049408) == 1);
    assert(!narrativeCount(&c.history, londonSceneId(LONDON_MALOYA)));
    play(&c, "ADDDA" "B"); // cancelling the speech also bars entry
    assert(c.minute == 639 + 18 && narrativeCount(&c.history, 28049408) == 1);
    assert(campaignScene(&c, 31981568, LONDON_ROOM, 0) == LONDON_ROOM);
    unsigned before = c.minute;
    play(&c, "ADAA" "A" "AAAAAAAAA" "AB"); // Lisson Grove -> Sabien -> Lisson, then locked
    assert(here == 61 && closed && c.minute == before + 38 + 33 + 187);
    assert(narrativeCount(&c.history, 32243712) == 1);
    assert(narrativeCount(&c.history, londonSceneId(61)) == 1);
    assert(!narrativeCount(&c.history, londonSceneId(62)));
}

int main(void)
{
    tanteEmma();
    inside();
    informationMenu();
    waiting();
    observe();
    restoreTrade();
    taxi();
    shops();
    restrictions();
    interrupts();
    puts("London streets: walking, waiting, taxi, surveys, trade and campaign gates passed");
    return 0;
}
