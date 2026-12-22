// Run the cartridge screen loops directly. Only the pad is scripted in --check.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "preview.h"
#include "investigate.h"
#include "london.h"
#include "narrative.h"
#include "organize.h"
#include "panel.h"
#include "plan.h"
#include "starford.h"
#include "travel.h"

static void check(int ok, const char *what)
{
    if (!ok) { fprintf(stderr, "Preview failed: %s\n", what); exit(EXIT_FAILURE); }
}

static const char *route = "AAADA" "AUUA" /* Goldberg, then pub */
                           "A" /* accept */ "AAB" "AA" "AA" "S" /* Mary, Justin, Fiat */
                           "A"; /* Maloya */
static int synchronized;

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
    if (strstr(rows[9], "A Weiter")) return PAD_A;
    check(*route != 0, rows[0]);
    switch (*route++)
    {
        case 'U': return PAD_UP;
        case 'D': return PAD_DOWN;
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

static void kiosk(GameState *game)
{
    static const unsigned char steps[][2] = {
        {GO_RIGHT,23}, {GO_UP,5}, {OPEN_DOOR,1}, {GO_UP,32}, {GO_RIGHT,5},
        {OPEN_TILL,1}, {TAKE_CASH,1}, {GO_LEFT,5}, {GO_DOWN,37}, {GO_LEFT,23}
    };
    Plan plan;
    Replay replay;
    planReset(&plan);
    for (unsigned i = 0; i < sizeof steps / sizeof *steps; ++i)
        for (int j = 0; j < steps[i][1]; ++j) check(planRecord(&plan, steps[i][0]), "kiosk route");
    replayStart(&replay);
    while (!replayFrame(&replay, &plan, 60)) check(replay.actor.ticks <= 215, "replay timeout");
    check(atCar(&replay.actor) && gameFinish(game, replay.actor.loot, replay.actor.ticks), "escape");
}

static int adventure(int test)
{
    GameState game;
    gameNew(&game);
    if (!travel(&game)) return 0;
    if (test) check(game.minute == 627 && game.location == LONDON_PUB, "pub at 10:27");
    travelScene(LONDON_PUB);
    if (narrativePlay(NARRATIVE_BRIGGS, NULL, NULL, NULL) != londonSceneId(LONDON_PUB)) return 0;
    check(gameAccept(&game), "accept offer");
    if (!organize(&game)) return 0;
    if (test) check(game.driver == 9840 && game.share == 53 && game.money == 12 && game.minute == 819,
                    "Justin White, 53%, GBP 12 at 13:39");
    kiosk(&game);
    if (test) check(game.ticks == 215 && game.loot == 190, "kiosk replay");
    settle(&game);
    if (test) check(!*route && gameValid(&game) && !game.loot && game.money == 104, "settlement");
    return 1;
}

int main(int argc, char **argv)
{
    int test = argc == 2 && !strcmp(argv[1], "--check");
    int radio = argc == 2 && !strcmp(argv[1], "--starford");
    check(argc == 1 || test || radio, "usage: preview [--check | --starford]");
    previewInit(test ? controller : NULL);
    if (!radio && !adventure(test)) check(!test, "unexpected cancellation");
    if (radio || test)
    {
        travelScene(LONDON_NONE);
        starfordPractice();
        if (test) check(synchronized, "Starford radio");
    }
    if (test) puts("SDL2: travel, Briggs, organization, kiosk (215 ticks), settlement (GBP 104), Starford 3/3 passed");
    return 0;
}
