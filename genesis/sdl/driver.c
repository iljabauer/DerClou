// Run the cartridge panels and a fixed kiosk plan. --check drives the SDL pad.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "preview.h"
#include "agency.h"
#include "chapters.h"
#include "investigate.h"
#include "mission.h"
#include "opening_events.h"
#include "panel.h"
#include "police_ui.h"
#include "starford.h"
#include "travel.h"
#include "walk.h"
#include "../tests/kiosk_trace.h"

static void check(int ok, const char *what)
{
    if (!ok) { fprintf(stderr, "Preview failed: %s\n", what); exit(EXIT_FAILURE); }
}

enum { JUSTIN = 9840 };
typedef struct { char key; unsigned row; const char *text; } Tap;

// Each tap checks the panel that receives it. Read the police details and
// every line, or skip each scene and try both skip buttons at the decision.
static const Tap full[] = {
    {'C', 0, "FAHNDUNG"}, {'R', 0, "FLUCHT"}, {'R', 0, "Matt Stuvysunt"},
    {'R', 0, "Justin White"}, {'R', 0, "VERH" OE "R"}, {'B', 0, "WAGENSUCHE"},
    {'A', 0, "FAHNDUNG"}, {'A', 1, "Napoleon"}, {'A', 1, "Ben Riggley spricht"},
    {'A', 1, "Hi Matt!"}, {'A', 1, "Ok, ich habe"}, {'A', 1, "Melde Dich"},
    {'A', 2, "> Holland Street"}, {'A', 1, "Seeteufel"}, {'A', 1, "Mein Herr"},
    {'A', 1, "Mon cher"}, {0}
};
static const Tap skip[] = {
    {'A', 0, "FAHNDUNG"}, {'S', 1, "Napoleon"}, {'S', 1, "Ben Riggley spricht"},
    {'A', 2, "> Holland Street"}, {'S', 1, "Seeteufel"},
    {'C', 1, "> Ich zeige Ihnen"}, {'S', 1, "> Ich zeige Ihnen"}, {0}
};
static const Tap trade[] = {
    {'D', 1, "> Ich zeige Ihnen"}, {'A', 3, "> Ich weiss nicht"}, {'A', 1, "Der gute Mann"},
    {'D', 2, "> Ugley Dog Hotel"}, {'D', 3, "> Taxi"}, {'D', 4, "> Mr. Pooly"},
    {'A', 5, "> Mr. Maloya"}, {'D', 2, "> Holland Street"}, {'A', 3, "> Handel"},
    {'D', 1, "> Womit handeln Sie"}, {'A', 2, "> Machen Sie mir ein Angebot"},
    {'A', 0, "Frank Maloya"}, {'A', 1, "> Gut, akzeptiert."}, {'B', 1, "> Womit handeln Sie"},
    {'U', 3, "> Handel"}, {'A', 2, "> Holland Street"}, {'A', 2, "> Ugley Dog Hotel"},
    {'A', 2, "> Hotelzimmer"}, {'B', 0, "Hotelzimmer"}, {0}
};

static Campaign campaign;
static const char *route;
static const Tap *story, *sale;
static int synchronized;

// cartridge.py: KIOSK_ORDER, then Gludo, then Maloya (newest first).
static void checkpoint(uint32_t day, unsigned minute, uint32_t rng, unsigned money,
                       unsigned newContacts, const char *what)
{
    static const uint8_t order[MARKET_PEOPLE - 1 + 2] = {13, 21, 23, 20, 39, 24, 4, 43};
    check(campaign.day == day && campaign.minute == minute && campaign.rng == rng &&
          campaign.wallet.money == money && !campaign.ending && campaign.phase == CAMPAIGN_LONDON,
          what);
    check(!memcmp(campaign.met, order + 2 - newContacts, sizeof campaign.met), "contact order");
}

static void balance(int sold)
{
    check(campaign.share == 62 && campaign.wallet.money == (sold ? 129 : 12) &&
          campaign.wallet.stolen == (sold ? 190 : 0) && campaign.wallet.myStolen == (sold ? 117 : 0) &&
          campaign.choices.kioskDealer == sold, "Maloya payment");
    for (unsigned i = 0; i < MARKET_LOOTS; ++i)
        check(campaign.loot[i] == (!sold && i == GAME_CASH - MARKET_LOOT ? 190 : 0), "kiosk loot");
}

static char postJob(const char rows[10][41])
{
    const Tap *tap = story->key ? story++ : sale++;
    check(tap->key != 0, rows[0]);
    check(strstr(rows[tap->row], tap->text) != NULL, tap->text);
    if (strstr(rows[0], "FAHNDUNG"))
        check(strstr(rows[3], " 71 ") && strstr(rows[4], " 190 ") && strstr(rows[5], " 62 ") &&
              strstr(rows[6], " 26 ") && strstr(rows[8], " 187 "), "police summary");
    else if (tap->key == 'R' && strstr(rows[0], "Matt Stuvysunt"))
        check(strstr(rows[0], "-> 26 ") && strstr(rows[4], " 39 "), "Matt's evidence");
    else if (strstr(rows[0], "Justin White"))
        check(strstr(rows[0], "-> 0 ") && strstr(rows[3], " 0 "), "Justin's evidence");
    else if (strstr(rows[0], "WAGENSUCHE"))
        check(strstr(rows[2], "Fiat Topolino") && strstr(rows[3], " 50 ") && strstr(rows[4], " 61 ") &&
              strstr(rows[5], " 3 ") && strstr(rows[7], " 255 "), "Fiat search");
    else if (tap->key == 'D' && strstr(rows[2], "> Ugley Dog Hotel"))
    {
        checkpoint(712897, 1104, 0x506970f2, 12, 1, "Holland Street at 18:24");
        check(campaign.choices.sailor == 2, "sailor denial");
    }
    else if (strstr(rows[0], "Frank Maloya"))
        check(strstr(rows[1], "Sie haben Geld") && strstr(rows[2], "Wert von 190 Pfund") &&
              strstr(rows[3], "Ich biete Ihnen 190 Pfund") && strstr(rows[4], "Matt: $117"), "Maloya bid");
    else if (strstr(rows[1], "> Gut, akzeptiert."))
    {
        checkpoint(712897, 1112, 0xe8c314ff, 12, 2, "unaccepted bid at 18:32");
        balance(0);
    }
    else if (tap->key == 'B' && strstr(rows[1], "Womit handeln Sie")) balance(1);
    return tap->key;
}

static unsigned short controller(const char rows[10][41])
{
    static int frames, calls;
    check(++frames < 5000, "script timeout");
    if (strstr(rows[0], "Starford"))
    {
        if (strstr(rows[7], "Jetzt Ken") || strstr(rows[7], "Jetzt Herbert"))
        {
            check(calls < 3 && strstr(rows[7], calls ? "Jetzt Herbert" : "Jetzt Ken"), "radio order");
            return PAD_C | PAD_A | (++calls == 2 ? PAD_DOWN : 0);
        }
        if (!strstr(rows[7], "Funkplan synchron")) return PAD_C;
        synchronized = calls == 3 && strstr(rows[1], "3/3");
        return PAD_B;
    }
    if (padRead()) return 0; // release between taps, including across screens
    if (!story) check(*route != 0, rows[0]);
    switch (story ? postJob(rows) : *route++)
    {
        case 'U': return PAD_UP;
        case 'D': return PAD_DOWN;
        case 'R': return PAD_RIGHT;
        case 'Y': return PAD_Y;
        case 'A': return PAD_A;
        case 'B': return PAD_B;
        case 'C': return PAD_C;
        case 'S':
            if (!story) check(strstr(rows[3], "Justin White") && strstr(rows[6], "53%") &&
                              strstr(rows[7], "Fiat Topolino"), "organization quote");
            return PAD_START;
        default: check(0, "unknown button"); return 0;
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

static int adventure(const Tap *buttons)
{
    int test = buttons != NULL;
    story = NULL;
    route = "AAAAD" "AAAAAAAAAA" "UU" "AAAAAAA" "AAAAAAAA" "AAAAAAAA" // Goldberg, Briggs, room
            "AUUAYDDAADAAAAB" // hire Justin at Fat Man's
            "ADAAAARADDADADDDAAB" "UADADDAAAB" // Mary and home
            "DAAS"; // choose driver, start
    Mission mission;
    CampaignCrew crew;
    campaignInit(&campaign);
    walkLondon(&campaign, openingArrive(&campaign, LONDON_STATION));
    if (campaign.choices.briggs != 1 || !openingPlan(&campaign) ||
        !agencyCrew(&campaign, GAME_KIOSK, &crew) ||
        !missionPrepare(&mission, &campaign, &crew)) return 0;
    if (!marketHas(&campaign.shop.owned, GAME_CROWBAR) || mission.plan.burglars != 2)
    {
        puts("The SDL preview uses the two-person crowbar route. Use the cartridge for other plans.");
        return 0;
    }
    if (test)
    {
        checkpoint(712878, 863, 0xa2619c90, 12, 0, "organization at 14:23");
        check(!*route && campaign.choices.hotel == 1 && campaign.choices.name == 2 &&
              crew.driver == JUSTIN && crew.car == GAME_FIAT &&
              marketMattShare(&campaign.contacts) == 53, "Justin, Fiat and Matt's initial share");
    }

    // Use Matt's ten register actions. The shared fixture also records a
    // 214-tick WAIT; cartridge.py leaves Justin's track empty instead.
    static Job job;
    PoliceReport report = {0};
    if (!registerPlan(&job, &mission.plan, 10)) return 0;
    mission.slots[0] = job.tracks[0];
    if (!jobInit(&job, &mission.plan) || !missionCommit(&mission, &campaign, &job)) return 0;
    if (test) checkpoint(712897, 656, 0x10a75839, 12, 0, "commit at 10:56");
    while (jobTick(&job) == CREW_RUNNING)
        if (job.crew.ticks >= 215) return 0;
    if (test) check(job.crew.ticks == 215 && jobAtCar(&job) && !job.crew.actors[1].waitTicks &&
                    jobLoot(&job, GAME_CASH) == 190 && job.practice[0].uses[1] == 2, "register replay");
    unsigned here = missionFinish(&mission, &campaign, &job, &report);
    if (!report.escape) return 0;
    if (test)
    {
        checkpoint(712897, 900, 0x29146331, 12, 0, "inquiry at 15:00");
        check(here == LONDON_ROOM && campaignPending(&campaign) == NARRATIVE_FIRST_JOB &&
              job.plan.rng == 0xbd39eb9a && mission.retained == 190 && !mission.discarded &&
              campaign.skills[0] == 55 && campaign.skills[80] == 121, "settlement and learning");
        check(report.escape == POLICE_ESCAPED && !report.caught && !report.carFound && report.carHours == 3 &&
              campaign.recognition[0] == 26 && !campaign.recognition[JUSTIN - MARKET_MATT] &&
              campaign.carStrike[GAME_FIAT - MARKET_CAR] == 255 && marketHas(&campaign.shop.owned, GAME_FIAT),
              "police records");
        balance(0);
    }
    story = buttons;
    sale = trade;
    travelScene(LONDON_POLICE_OFFICE);
    policePanel(&report, crew.people, mission.plan.burglars, crew.car, mission.retained,
                campaign.share, campaign.ending == CAMPAIGN_DEADLOCK);
    if (here == LONDON_NONE) return 0;
    if (test) checkpoint(712897, 900, 0x29146331, 12, 0, "reading police report");
    here = chaptersNext(&campaign, here);
    if (test)
    {
        checkpoint(712897, 1067, 0x4b29234a, 12, 0, "hotel before sailor at 17:47");
        check(here == LONDON_ROOM && campaign.burglaries == 1 && campaign.milestone == 1 &&
              !campaign.choices.sailor && narrativeCount(&campaign.history, NARRATIVE_FIRST_JOB) == 1 &&
              narrativeCount(&campaign.history, NARRATIVE_CALL) == 1, "first job and Briggs's call");
        balance(0);
    }
    // The preview goes straight to London erkunden from the hotel.
    walkLondon(&campaign, here);
    if (test)
    {
        checkpoint(712897, 1148, 0x88a8ec34, 129, 2, "hotel after Maloya at 19:08");
        check(!story->key && !sale->key && campaign.choices.sailor == 2 &&
              narrativeCount(&campaign.history, NARRATIVE_SAILOR) == 1 &&
              narrativeCount(&campaign.history, londonSceneId(LONDON_MALOYA)) == 1, "London handoff");
        balance(1);
        printf("%s: 15:00 police Matt/Justin/Fiat 26/0/255; Maloya GBP 190, net 117 (62%%); "
               "19:08 balance GBP 129, RNG %08lx\n",
               buttons == full ? "Full" : "Skip", (unsigned long)campaign.rng);
    }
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
        check(adventure(full), "full adventure");
        check(adventure(skip), "Start stops at the sailor choice");
    }
    else if (!radio) adventure(NULL);
    if (radio || test)
    {
        travelScene(LONDON_NONE);
        starfordPractice();
        if (test) check(synchronized, "Starford radio");
    }
    if (test) puts("SDL2: travel, Briggs, organization, kiosk (215 ticks), police, sale, Starford 3/3 passed");
    return 0;
}
