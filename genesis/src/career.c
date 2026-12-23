#include "campaign.h"
#include "agency.h"
#include "chapters.h"
#include "followup.h"
#include "information.h"
#include "mission.h"
#include "opening_events.h"
#include "planner.h"
#include "replay_effects.h"
#include "password.h"
#include "starford_run.h"
#include <genesis.h>
#include "audio.h"
#include "career.h"
#include "ending.h"
#include "investigate.h"
#include "aftermath.h"
#include "kiosk_result.h"
#include "panel.h"
#include "streets.h"
#include "travel.h"
#include "walk.h"

static Campaign campaign;
static Mission mission;
static Job world;

void careerDemo(void)
{
    audioPlay(MUSIC_FINAL);
    starfordRun(&campaign, &mission, &world);
}

void plannerDraw(const Job *job, unsigned short selected)
{
    u16 x[FLOOR_ACTORS], y[FLOOR_ACTORS];
    u16 count = job->plan.burglars + job->plan.guards;
    if (selected >= count || count > FLOOR_ACTORS) return;
    unsigned long area = job->crew.actors[selected].area;
    const BuildingFloor *floor = buildingArea(area);
    if (!floor) return;
    for (u16 i = 0; i < count; ++i)
    {
        const CrewActor *actor = &job->crew.actors[i];
        x[i] = actor->area == area ? actor->x : 0xffff;
        y[i] = actor->area == area ? actor->y : 0xffff;
    }
    floorBags(job->bags);
    floorDraw(area, x, y, count, selected, job->plan.burglars, jobFloorStates(job, floor));
}

static void digits(u16 x, u16 y, unsigned long value)
{
    char n[20];
    uintToStr(value, n, 1);
    label(x, y, n, GOLD);
}

static u16 choose(const char *keys, u16 mask)
{
    u16 held = padRead();
    panelMenu(MENU_NORMAL, keys);
    for (;;)
    {
        u16 buttons = nextFrame();
        u16 pressed = buttons & ~held & mask;
        held = buttons;
        if (pressed) return pressed;
    }
}

static void notice(const char *text)
{
    panelClear();
    label(1, 0, "HINWEIS", GOLD);
    label(2, 2, text, PAPER);
    choose("A Weiter", PAD_A | PAD_B | PAD_START);
}

// A completed chapter may leave Matt at Victoria, the police station or
// another London stop. Start with that menu; chaptersNext handled arrival.
static void journey(u16 location)
{
    u16 stop = chaptersNext(&campaign, location);
    if (stop != LONDON_NONE && stop != LONDON_ROOM && campaign.phase == CAMPAIGN_LONDON)
        walkLondon(&campaign, stop);
}

// The first job still shows the opening's result and dealer screens until C6.
static void kioskResult(int success, u16 cigars)
{
    audioPlay(success ? MUSIC_OK : MUSIC_FAILED);
    effectsPlay(success ? SFX_CAR : SFX_KNOCK);
    plannerDraw(&world, world.selected);
    panelClear();
    hudTitle(1, "Kiosk / Ergebnis");
    hudRule(1);
    u32 value = jobLoot(&world, 0);
    label(2, 2, !success ? "Flucht gescheitert." :
          value ? "Mit der Beute entkommen!" : "Ohne Beute entkommen.", GOLD);
    label(2, 3, "Zeit (Sekunden)", PAPER);
    digits(23, 3, world.crew.ticks / 3);
    label(2, 4, "Beute ($)", PAPER);
    digits(23, 4, success ? value : 0);
    if (success && cigars) label(2, 5, "Davon Zigarren im Wert von $100", PAPER);
    hudHint(2, 6, "A", success ? "Weiter" : "Neu planen");
    panelShow();
    u16 held = padRead();
    for (;;)
    {
        u16 buttons = nextFrame();
        if (buttons & ~held & (BUTTON_A | BUTTON_START)) break;
        held = buttons;
    }
}

static int runMission(const CampaignCrew *crew)
{
    static Opening opening;
    static GameState game;
    int first = !campaign.burglaries && crew->building == GAME_KIOSK && campaign.choices.briggs == 1;
    if (!missionPrepare(&mission, &campaign, crew) ||
        (first && !gameFromLondon(&game, &opening, &campaign, crew->car, crew->driver)))
    {
        notice("Plan nicht verf" UE "gbar.");
        return 1;
    }
    if (first) streetStop();
    for (;;)
    {
        if (!floorBegin(crew->building))
        {
            travelScene(LONDON_ROOM);
            notice("Plan nicht verf" UE "gbar.");
            return 1;
        }
        int result = playDraft(&mission.plan, &mission.crew, IS_PAL_SYSTEM ? 50 : 60, &world);
        nextFrame();
        int success = first && result > 0 && kioskFinishPlan(&game, &world);
        if (first && result) kioskResult(success, game.cigars);
        floorEnd();
        if (!result) return 1;
        if (!first) break;
        if (!success) continue;
        int onward = aftermath(&game);
        streetStop();
        return onward && chaptersResume(&campaign, &game);
    }
    static PoliceReport report;
    report = (PoliceReport){0};
    u16 location = missionFinish(&mission, &campaign, &world, &report);
    replayCarEffect(&report);
    if (campaign.ending) return 1;
    if (crew->building == CAMPAIGN_TOWER)
    {
        chaptersNext(&campaign, 66);
        return 1;
    }
    travelScene(LONDON_POLICE_OFFICE);
    panelClear();
    label(1, 0, "FAHNDUNG", GOLD);
    label(2, 2, "Zeit (Sekunden)", PAPER);
    digits(27, 2, report.seconds);
    label(2, 3, "Beute ($)", PAPER);
    digits(27, 3, jobLoot(&world, 0));
    label(2, 4, "Verdacht gegen Matt", PAPER);
    digits(27, 4, report.people[0].knownToPolice);
    label(2, 6, report.carFound ? "Wagen beschlagnahmt!" : "Flucht gelungen.", GOLD);
    choose("A Weiter", PAD_A | PAD_B | PAD_START);
    if (location != LONDON_NONE) journey(location);
    return 1;
}

// Cycle only destinations unlocked by story events. The grave's taxi stop is
// Highgate, one scene before its exterior. Palace access requires the plans.
static const BuildingDef *target(int from, int delta)
{
    int count = buildingCount();
    for (int i = 0; i < count; ++i)
    {
        from = (from + delta + count) % count;
        const BuildingDef *b = buildingAt(from);
        const CampaignBuilding *info = campaignBuilding(&campaign, b->id);
        if (info && !info->completed && (info->has ||
            (b->id != 509107UL && campaignTaxi(&campaign, b->location == 23 ? 22 : b->location))))
            return b;
    }
    return 0;
}

static int buildings(void)
{
    const BuildingDef *b = target(-1, 1);
    if (!b) { notice("Keine weiteren Objekte bekannt."); return 1; }
    for (;;)
    {
        unsigned index = 0;
        while (buildingAt(index) != b) ++index;
        const CampaignBuilding *info = campaignBuilding(&campaign, b->id);
        panelClear();
        // Some facades have addresses longer than the entire text plane.
        const char *address = londonName(b->location);
        char name[39];
        u16 n = 0;
        while (*address && *address != ',' && n < 38) name[n++] = *address++;
        name[n] = 0;
        label(1, 0, name, GOLD);
        if (*address == ',') label(2, 2, address + 2, GOLD);
        label(2, 3, "Wert ($)", PAPER);
        digits(26, 3, b->value);
        label(2, 4, "Kenntnis / 255", PAPER);
        digits(26, 4, info->exactlyness);
        label(2, 5, "Polizei (Sek.)", PAPER);
        digits(26, 5, b->policeSeconds);
        label(2, 7, "Beobachten vor Ort in London", GOLD);
        u16 pressed = choose("A Planen  <> Objekt  B Hotel", 0xffff);
        if (pressed & PAD_B) return 1;
        if (pressed & (PAD_LEFT | PAD_RIGHT))
        {
            const BuildingDef *next = target(index, pressed & PAD_LEFT ? -1 : 1);
            if (next != b) audioClick(FALSE, TRUE);
            b = next;
        }
        else if (pressed & (PAD_A | PAD_START))
        {
            if (!info->has || info->exactlyness < 128) notice("Zuerst vor Ort beobachten!");
            else
            {
                CampaignCrew crew = {0};
                if (!agencyCrewFrom(&campaign, b->id, &crew, plannerCrew())) return 1;
                return runMission(&crew);
            }
        }
    }
}

static void showCrew(const CampaignCrew *crew)
{
    panelClear();
    label(1, 0, "ORGANISATION", GOLD);
    for (u16 i = 0; i < CREW_BURGLARS; ++i)
    {
        u16 id = crew->people[i];
        label(2, 2+i, marketPerson(id)->name, PAPER);
        if (id == crew->driver) label(24, 2+i, "Fahrer", GOLD);
        else if (i && crew->mandatoryPlan) label(24, 2+i, "Pflichtplan", GOLD);
    }
    label(2, 6, "Fluchtwagen", GOLD);
    label(16, 6, marketCar(crew->car)->name, PAPER);
    label(2, 7, "Kenntnis / 255", GOLD);
    digits(24, 7, campaignBuilding(&campaign, crew->building)->exactlyness);
    choose("A Zur" UE "ck", PAD_A | PAD_B | PAD_START);
}

static void careerResume(void)
{
    static const char *const options[] = {"Objekt planen", "London erkunden",
                                         "Information (1 Min.)", "Passwort anzeigen"};
    static const char *const finale[] = {"Einbruch planen", "Objekt besichtigen", "Team und Fluchtwagen",
                                        "Information", "Passwort anzeigen"};
    static const char *const tower[] = {"Einbruch planen", "Objekt besichtigen", "Team und Fluchtwagen",
                                        "Tower beobachten", "Information", "Passwort anzeigen"};
    static const char *const onward[] = {"Reise fortsetzen", "Passwort anzeigen"};
    u16 row = 0;
    while (!campaign.ending)
    {
        const CampaignCrew *forced = campaignForced(&campaign);
        int interrupted = !forced && (campaign.phase != CAMPAIGN_LONDON || campaignPending(&campaign));
        int atTower = forced && forced->building == CAMPAIGN_TOWER;
        u16 count = interrupted ? 2 : atTower ? 6 : forced ? 5 : 4;
        if (row >= count) row = 0;
        travelScene(forced ? (forced->mandatoryPlan ? 66 : 63) : LONDON_ROOM);
        panelClear();
        if (forced) label(1, 0, forced->mandatoryPlan ? "STARFORD KASERNE" : "TOWER OF LONDON", GOLD);
        else
        {
            label(1, 0, "EINBR" UE "CHE: ", GOLD);
            digits(12, 0, campaign.burglaries);
        }
        label(21, 0, "Geld: $", PAPER);
        digits(28, 0, campaign.wallet.money);
        const char *const *menu = atTower ? tower : forced ? finale : interrupted ? onward : options;
        for (u16 i = 0; i < count; ++i)
            label(3, i+2, menu[i], i == row ? GOLD : PAPER);
        label(1, row + 2, ">", GOLD);
        u16 key = choose("A W" AE "hlen  C Passwort  B Titel", 0xffff);
        if (key & PAD_B) break;
        if (key & (PAD_UP | PAD_DOWN))
        {
            row = (row + (key & PAD_UP ? count-1 : 1)) % count;
            audioClick(FALSE, TRUE);
        }
        else if ((key & PAD_C) || ((key & (PAD_A | PAD_START)) && row == count-1))
        {
            passwordShow(&campaign);
        }
        else if (key & (PAD_A | PAD_START))
        {
            if (!interrupted && row == count-2)
            {
                // Only StdHandle(INFO) charges time. The two finale scenes
                // call Information directly.
                if (!forced) campaignAdvance(&campaign, 1);
                information(&campaign);
            }
            else if (forced)
            {
                if (!row) runMission(forced);
                else if (row == 1)
                {
                    investigate(forced->building);
                    if (atTower) chaptersTowerSurvey(&campaign, 0);
                }
                else if (atTower && row == 3) chaptersTowerSurvey(&campaign, 1);
                else showCrew(forced);
            }
            else if (interrupted) journey(LONDON_ROOM);
            else if (!row)
            {
                if (!campaign.burglaries && !openingPlan(&campaign)) continue;
                if (!buildings()) break;
            }
            else walkLondon(&campaign, LONDON_ROOM);
        }
    }
    if (campaign.ending == CAMPAIGN_ALONE || campaign.ending == CAMPAIGN_WITH_SABIEN)
        playEnding(campaign.ending == CAMPAIGN_WITH_SABIEN);
    else if (campaign.ending) chaptersEnding(&campaign);
    streetStop();
}

int careerPassword(TitleUnlock *unlock)
{
    if (!passwordEnter(&campaign, unlock)) return 0;
    careerResume();
    return 1;
}

void careerNew(void)
{
    campaignInit(&campaign);
    walkLondon(&campaign, openingArrive(&campaign, LONDON_STATION));
    careerResume();
}
