// German Profi SDL history/forgotten snapshots. Use the actual mission,
// settlement and password paths; only the final actor counters and draws
// are supplied. d7_gx.py drives real controller playback separately.
#include "mission.h"
#include "password.h"
#include "police_ui.h"
#include "panel.h"
#include "random_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t first[] = {
    4,6,21,25,0,0,0,20,1,1,1,0,2,3,41,20,1,0,4,5,43,0,5,1,4,0,6,1,6,1,3,
    0,6,4,11,3,1,3,0,2,0,4,1,2,0,5,0,4,10,209,199
};
static const uint8_t second[] = {
    6,3,39,1,0,0,41,0,1,1,6,1,4,1,2,1,5,8,54,26,0,3,0,1,1,5,0,0,9,51,35,
    0,0,6,56,13,1,1,0,42,32,0,5,7,3,21,0,2,0,2,0,3,15,30,20,2,29,5,19,28,47,31,10,39,30,20
};
static const uint8_t control[] = {
    6,3,39,1,0,0,41,0,1,1,6,1,4,1,2,1,5,0,1,1,1,1,40,6,1,5,0,0,9,51,35,
    0,0,6,56,13,1,1,0,0,0,5,1,4,1,4,8,30,20
};
static const uint8_t *roll;
static unsigned remaining, draws;
static uint32_t expectedRng;
static uint16_t draw(void *context, uint16_t bound)
{
    Job *j = context;
    if (draws++ == 2) // after the chase, the room consumes two resident draws
    {
        gameDraw(&expectedRng, MARKET_PEOPLE-1);
        gameDraw(&expectedRng, MARKET_PEOPLE-1);
    }
    assert(expectedRng == j->plan.rng);
    gameDraw(&expectedRng, bound);
    gameDraw(&j->plan.rng, bound);
    assert(remaining && *roll < bound);
    --remaining;
    return *roll++;
}

static const char *buttons;
static unsigned seen;
void panelClear(void) {}
void panelShow(void) {}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    static int held;
    held = !held;
    if (!held) return 0;
    assert(*buttons);
    char ch = *buttons++;
    return ch == 'A' ? PAD_A : ch == 'C' ? PAD_C : ch == 'B' ? PAD_B : PAD_RIGHT;
}
void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    (void)color;
    assert(y < 10 && x + strlen(s) <= 39);
    const char *const fields[] = {"Gehen", "Warten", "Arbeiten", "Kampf", "Stimme", "Fotos", "Akten",
                                  "Wagen beschlagnahmt!", "Gestanden", "Geschwiegen", "Geflohen",
                                  "Wagen erkannt, nicht gefunden.", "Verrat durch", "Vorsprung (m)",
                                  "Die Polizei hat uns eingeholt!", "Die Polizei hat uns umstellt!"};
    for (unsigned i = 0; i < sizeof fields / sizeof *fields; ++i)
        if (!strcmp(fields[i], s)) seen |= 1u << i;
}

static void display(const PoliceReport *r)
{
    uint16_t ids[] = {9801,9840};
    PoliceReport before = *r;
    buttons = r->escape == POLICE_ESCAPED ? "CRRRRBA" : "CBA";
    policePanel(r, ids, 2, 15, 128, 62, 0);
    assert(!*buttons && !memcmp(&before, r, sizeof before));
}

static PoliceReport settle(Campaign *c, int shop, int forgotten)
{
    static Job j;
    Mission m;
    CampaignCrew crew = {509000UL+shop,{9801,9840},9840,15,0};
    c->buildings[shop] = (CampaignBuilding){255,shop ? 255 : 5,1,0};
    assert(marketRecruit(&c->contacts, 9840, 1));
    assert(missionPrepare(&m, c, &crew));
    assert(m.car.strike == (shop && !forgotten ? 90 : 50));
    assert(m.people[1].knownToPolice == (shop && !forgotten ? 42 : 0));
    assert(jobInit(&j, &m.plan));
    assert(missionCommit(&m,c,&j) && !missionCommit(&m,c,&j));
    uint32_t start = c->day * 1440UL + c->minute;
    unsigned visits = narrativeCount(&c->history, narrativeLocation(LONDON_ROOM)->id);
    j.lookout.mood = 220;
    j.crew.flags = shop ? 0 : CREW_EMERGENCY;
    j.crew.ticks = shop ? 173 : 215;
    j.crew.result = CREW_FINISHED;
    j.crew.actors[0].walkTicks = shop ? 88 : 130;
    j.crew.actors[0].workTicks = 84;
    j.crew.actors[1].waitTicks = shop ? 90 : 214;
    j.scheduler.randomBelow = draw;
    expectedRng = j.plan.rng;
    draws = 0;
    roll = !shop ? first : forgotten ? control : second;
    remaining = !shop ? sizeof first : forgotten ? sizeof control : sizeof second;
    PoliceReport r;
    assert(missionFinish(&m, c, &j, &r) == LONDON_ROOM && !remaining);
    assert(j.plan.rng == expectedRng);
    gameDraw(&expectedRng, MARKET_PEOPLE-1);
    gameDraw(&expectedRng, MARKET_PEOPLE-1);
    assert(c->rng == expectedRng);
    assert(narrativeCount(&c->history,narrativeLocation(LONDON_ROOM)->id) == visits + 1);
    assert(c->day * 1440UL + c->minute == start + 10 + r.minutes + 47);
    assert(campaignPending(c) && !c->choices.sailor && !c->choices.kioskDealer);
    assert(r.oldStrike == m.car.strike && r.people[1].previous == m.people[1].knownToPolice);
    Campaign saved = *c;
    assert(missionFinish(&m, c, &j, &r) == LONDON_NONE);
    display(&r);
    assert(!memcmp(&saved, c, sizeof saved));
    assert(c->recognition[0] == (!shop ? 48 : forgotten ? 21 : 23));
    assert(c->recognition[39] == (!shop ? 42 : forgotten ? 6 : 8));
    assert(c->carStrike[14] == 90 && r.carFound == (shop && !forgotten));
    assert(marketHas(&c->shop.owned, 15) == !r.carFound);
    assert(r.minutes == (!shop ? 14 : forgotten ? 19 : 275));
    if (shop)
    {
        assert(r.carHours == (forgotten ? 0 : 4) && r.effectiveStrike == (forgotten ? 61 : 112));
        for (unsigned i = 0; i < 2; ++i) assert(r.people[i].trail[POLICE_PAPER] == (forgotten ? 0 : 5));
    }
    return r;
}

int main(void)
{
    Campaign direct, restored;
    assert(campaignCheckpoint(&direct, 0, 0, CAMPAIGN_LONDON, 0, 1));
    direct.wallet.money = 5000;
    marketSet(&direct.shop.owned, 15, 1);
    marketSet(&direct.shop.stock, 15, 0);
    settle(&direct, 0, 0);
    assert(campaignScene(&direct, NARRATIVE_FIRST_JOB, LONDON_ROOM, 0) == LONDON_ROOM);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&direct, code) && passwordDecode(code, &restored));
    assert(!memcmp(direct.recognition,restored.recognition,sizeof direct.recognition));
    assert(!memcmp(direct.carStrike,restored.carStrike,sizeof direct.carStrike));
    Campaign forgotten = restored;
    forgotten.recognition[0] = forgotten.recognition[39] = 0;
    forgotten.carStrike[14] = 50;
    PoliceReport r = settle(&direct, 1, 0), other = settle(&restored, 1, 0);
    assert(!memcmp(&r, &other, sizeof r));
    assert(direct.rng == restored.rng && direct.minute == restored.minute &&
           !memcmp(direct.placements, restored.placements, sizeof direct.placements));
    char again[PASSWORD_MAX+1];
    assert(passwordEncode(&direct, code) && passwordEncode(&restored, again) && !strcmp(code, again));
    settle(&forgotten, 1, 1);
    // Exercise additional UI paths without changing the saved resolution.
    r.people[0].status = r.people[1].status = POLICE_JAILED;
    r.people[1].confessed = r.caught = r.pursuit = 1;
    r.traitor = 9840;
    r.carFound = 0;
    display(&r);
    r.people[0].status = POLICE_FLED;
    display(&r);
    r.escape = POLICE_NOT_ESCAPED;
    display(&r);
    r.timeLeft = r.pursuit = 0;
    display(&r);
    assert(seen == 0xffff);
    puts("D7: Matt + Justin 48/42 -> 23/8; restored Fiat seized at 112 vs 80, control kept at 61; report navigation passed");
}
