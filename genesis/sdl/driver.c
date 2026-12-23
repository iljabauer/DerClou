// Run the cartridge screen loops directly. Only the pad is scripted in --check.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "preview.h"
#include "aftermath.h"
#include "investigate.h"
#include "london.h"
#include "narrative.h"
#include "agency.h"
#include "chapters.h"
#include "opening_events.h"
#include "walk.h"
#include "kiosk_result.h"
#include "panel.h"
#include "plan.h"
#include "starford.h"
#include "travel.h"

static void check(int ok, const char *what)
{
    if (!ok) { fprintf(stderr, "Preview failed: %s\n", what); exit(EXIT_FAILURE); }
}

static const char *route, *post;
static int synchronized;

// One tap per screen, from the police report through the hotel. Check the
// actual text handed to the SDL backend, including the selected sailor reply.
static unsigned short postJob(const char rows[10][41])
{
    static const char *const speech[] = {
        "Napoleon", "Ben Riggley spricht", "Hi Matt!", "Ok, ich habe", "Melde Dich",
        "Seeteufel", "Mein Herr", "Mon cher", "Ich zeige Ihnen", "Ich weiss nicht", "Der gute Mann"
    };
    check(*post != 0, rows[0]);
    char key = *post++;
    unsigned left = strlen(post);
    enum { PAGES = sizeof speech / sizeof *speech, SALE_TAPS = 3 };
    check(left <= PAGES + SALE_TAPS, "unexpected post-job input");
    if (key == 'S' || left == PAGES + SALE_TAPS)
    {
        check(strstr(rows[0], "FAHNDUNG") && strstr(rows[3], "Matt") && strstr(rows[3], "26") &&
              strstr(rows[4], "Justin White") && strstr(rows[4], "15") && strstr(rows[5], "90") &&
              strstr(rows[7], "62%"), "police evidence");
    }
    else if (left >= SALE_TAPS)
    {
        int y = left == SALE_TAPS + 1 ? 3 : 1; // second reply follows a two-line first reply
        check(strstr(rows[y], speech[PAGES + SALE_TAPS - 1 - left]) != NULL, rows[y]);
        if (key == 'D' || y == 3) check(rows[y][1] == '>', "sailor selection");
    }
    else if (left == 2)
        check(strstr(rows[0], "HEHLER") && strstr(rows[2], "Maloya") && strstr(rows[6], "$169") &&
              strstr(rows[7], "62%") && strstr(rows[7], "$104"), "dealer quote");
    else if (left == 1)
        check(strstr(rows[0], "ABRECHNUNG") && strstr(rows[4], "$169") && strstr(rows[5], "$65") &&
              strstr(rows[6], "$104"), "payout");
    else check(strstr(rows[0], "HOTELZIMMER") && strstr(rows[2], "$116") && strstr(rows[3], "$0"), "hotel");
    return key == 'S' ? PAD_START : key == 'D' ? PAD_DOWN : PAD_A;
}

static unsigned short controller(const char rows[10][41])
{
    static int frames, calls;
    check(++frames < 5000, "script timeout");
    if (strstr(rows[0], "Starford"))
    {
        if (strstr(rows[7], "Jetzt Ken")) { ++calls; return PAD_C | PAD_A; }
        if (strstr(rows[7], "Jetzt Herbert")) return PAD_C | PAD_A | (++calls == 2 ? PAD_DOWN : 0);
        if (!strstr(rows[7], "Funkplan synchron")) return PAD_C;
        synchronized = calls == 3 && strstr(rows[1], "3/3");
        return PAD_B;
    }
    if (padRead()) return 0; // release between taps, including across screens
    if (post) return postJob(rows);
    check(*route != 0, rows[0]);
    switch (*route++)
    {
        case 'U': return PAD_UP;
        case 'D': return PAD_DOWN;
        case 'R': return PAD_RIGHT;
        case 'Y': return PAD_Y;
        case 'A': return PAD_A;
        case 'B': return PAD_B;
        default: return PAD_START;
    }
}

// Survey graphics and the plan editor are cartridge-only. Replay the fixed
// kiosk fixture through the portable simulation before entering settlement.
void investigate(unsigned long buildingId)
{
    (void)buildingId;
    puts("Investigation requires the cartridge.");
}

void investigateInterior(unsigned long buildingId, unsigned char knowledge)
{
    (void)knowledge;
    investigate(buildingId);
}

static void kiosk(GameState *game, Plan *plan)
{
    static const unsigned char steps[][2] = {
        {GO_RIGHT,23}, {GO_UP,5}, {OPEN_DOOR,1}, {GO_UP,32}, {GO_RIGHT,5},
        {OPEN_TILL,1}, {TAKE_CASH,1}, {GO_LEFT,5}, {GO_DOWN,37}, {GO_LEFT,23}
    };
    Replay replay;
    planReset(plan);
    for (unsigned i = 0; i < sizeof steps / sizeof *steps; ++i)
        for (int j = 0; j < steps[i][1]; ++j) check(planRecord(plan, steps[i][0]), "kiosk route");
    replayStart(&replay);
    while (!replayFrame(&replay, plan, 60)) check(replay.actor.ticks <= 215, "replay timeout");
    check(atCar(&replay.actor) && kioskFinishQuick(game, replay.actor.loot, replay.actor.ticks), "escape");
}

static int adventure(const char *buttons)
{
    int test = buttons != NULL;
    route = "AAAAD" "AAAAAAAAAA" "UU" "AAAAAAA" "AAAAAAAA" "AAAAAAAA" // Goldberg, Briggs, room
            "AUUAYDDAADAAAAB" // hire Justin at Fat Man's
            "ADAAAARADDADADDDAAB" "UADADDAAAB" // Mary and home
            "DAAS"; // choose driver, start
    Plan plan;
    GameState game;
    Campaign campaign;
    CampaignCrew crew;
    Opening opening;
    campaignInit(&campaign);
    walkLondon(&campaign, openingArrive(&campaign, LONDON_STATION));
    if (campaign.choices.briggs != 1 || !openingPlan(&campaign) ||
        !agencyCrew(&campaign, GAME_KIOSK, &crew) ||
        !gameFromLondon(&game, &opening, &campaign, crew.car, crew.driver)) return 0;
    if (!gameRelation(&game, GAME_HAS, GAME_CROWBAR))
    {
        puts("The SDL preview uses the crowbar route. Use the cartridge for other kiosk plans.");
        return 0;
    }
    if (test) check(game.driver == 9840 && game.share == 53 && game.money == 12 && game.minute == 863 &&
                    campaign.rng == 0xa2619c90UL, "Justin White, 53%, GBP 12 at 14:23");
    kiosk(&game, &plan);
    if (test) check(!*route && game.ticks == 215 && game.loot == 190 && game.day == 712897 &&
                    game.minute == 666, "kiosk replay at 11:06");
    post = buttons;
    aftermath(&game);
    if (test)
    {
        check(!*post && gameValid(&game) && (game.events & GAME_CLEARED) && (game.events & GAME_SETTLED) &&
              game.day == 712897 && game.minute == 937 && game.share == 62 && !game.loot && game.money == 116,
              "settlement at 15:37");
        check(chaptersResume(&campaign, &game) && campaign.rng == 0x1d97006eUL &&
              campaign.burglaries == 1 && campaign.wallet.money == 116, "London handoff");
        printf("Police %s: 11:06 Matt 26, Justin 15, Fiat 90; 15:37 GBP 104 (62%%), balance GBP 116\n", buttons);
    }
    post = NULL;
    return 1;
}

int main(int argc, char **argv)
{
    int test = argc == 2 && !strcmp(argv[1], "--check");
    int radio = argc == 2 && !strcmp(argv[1], "--starford");
    check(argc == 1 || test || radio, "usage: preview [--check | --starford]");
    previewInit(test ? controller : NULL);
    if (test)
    {
        check(adventure("AAAAAAAAA" "D" "AAAAA"), "full adventure");
        check(adventure("SDAAAAA"), "Start stops at the sailor choice");
    }
    else if (!radio) adventure(NULL);
    if (radio || test)
    {
        travelScene(LONDON_NONE);
        starfordPractice();
        if (test) check(synchronized, "Starford radio");
    }
    if (test) puts("SDL2: travel, Briggs, organization, kiosk (215 ticks), aftermath, Starford 3/3 passed");
    return 0;
}
