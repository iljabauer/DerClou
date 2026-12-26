#include "starford_run.h"
#include "investigate.h"
#include "panel.h"
#include "planner.h"
#include "replay_effects.h"
#include "reports.h"

#ifdef __m68k__
#include <genesis.h>
#elif !defined(IS_PAL_SYSTEM)
#define IS_PAL_SYSTEM 0
#endif

static void digits(char *end, unsigned value, unsigned width)
{
    while (width--)
    {
        *--end = (char)('0' + value % 10);
        value /= 10;
    }
}

static const char *status(const CrewActor *a)
{
    static const char *const action[] = {
        "Bereit", "Geht", "Wartet", "Funkt", "H" OE "rt zu", "Arbeitet",
        "Nimmt Beute", "Legt ab", OE "ffnet", "Schliesst", "Pr" UE "ft"
    };
    return a->ended ? "Fertig" : action[a->action.type];
}

static void draw(const Job *job, int fast, int won)
{
    static const char *const names[] = {"Matt", "Ken", "Herbert", "Marc"};
    const Crew *crew = &job->crew;
    int done = crew->result != CREW_RUNNING;
    plannerDraw(job, 0);
    panelClear();
    hudTitle(1, "Starford / Musterplan");
    char time[] = "00:00  #0000";
    unsigned seconds = crew->ticks / 3;
    digits(time + 2, seconds / 60, 2);
    digits(time + 5, seconds % 60, 2);
    digits(time + 12, crew->ticks, 4);
    label(27, 0, time, GOLD);
    if (done || !reportsNotice(job))
    {
        for (unsigned i = 0; i < 4; ++i)
        {
            unsigned x = i & 1 ? 21 : 1, y = 1 + i / 2;
            label(x, y, names[i], GOLD);
            label(x + 8, y, status(crew->actors + i), PAPER);
        }
        char guards[] = "Wachen K.O. 0/3";
        for (unsigned i = 4; i < 7; ++i)
            if (crew->actors[i].guardState == CREW_KO) ++guards[12];
        char calls[] = "Funksignale 00";
        digits(calls + 14, crew->calls, 2);
        label(1, 3, guards, PAPER);
        label(21, 3, calls, PAPER);
        int left = !(jobState(job, CAMPAIGN_LEFT) & CREW_OFF);
        int right = jobState(job, CAMPAIGN_RIGHT) & CREW_OFF;
        label(1, 4, left ? "Links: Ein" : "Links: Aus", left ? GOLD : PAPER);
        label(21, 4, right ? "Rechts: Aus" : "Rechts: Ein", right ? GOLD : PAPER);
    }
    int document = jobLoot(job, CAMPAIGN_DOCUMENT) != 0;
    label(1, 5, document ? "Dokument gesichert" : "Dokument im Tresor", document ? GOLD : PAPER);
    if (done)
    {
        label(1, 6, won ? "Ziel erreicht! Drei am Fluchtwagen." : "Ziel verfehlt!", GOLD);
        hudHint(1, 7, "A/B", "Zur" UE "ck");
    }
    else
    {
        reportsSpeed(6, fast);
        hudHint(22, 6, "X", " Meldungen");
        hudHint(1, 7, "B", "Zur" UE "ck");
    }
    hudHint(21, 7, "S", "Neustart");
    panelShow();
}

static int finish(Campaign *c, Mission *m, Job *job)
{
    PoliceReport report;
    missionFinish(m, c, job, &report);
    return !m->ready && c->ending == CAMPAIGN_ALONE && report.escape == POLICE_ESCAPED;
}

void starfordRun(Campaign *c, Mission *m, Job *job)
{
    const unsigned hz = IS_PAL_SYSTEM ? 50 : 60;
    if (!starfordReference(c, m, job) || !floorBegin(CAMPAIGN_STARFORD)) return;
    unsigned held = padRead(), phase = 0;
    reportsReset();
    draw(job, 0, 0);
    for (;;)
    {
        unsigned keys = nextFrame(), pressed = keys & ~held, changed = keys ^ held;
        held = keys;
        int fast = reportsFast(keys);
        int done = job->crew.result != CREW_RUNNING;
        if ((pressed & PAD_B) || (done && (pressed & PAD_A))) break;
        if (pressed & PAD_START)
        {
            if (!starfordReference(c, m, job)) break;
            phase = 0;
            reportsReset();
            draw(job, keys & PAD_C, 0);
            continue;
        }
        if (done) continue;
        if (pressed & PAD_X)
        {
            held = reportsBrowse(job, keys);
            draw(job, reportsFast(held), 0);
            continue;
        }
        phase += fast ? 96 : 3;
        if (!reportsAge() && phase < hz && !(changed & PAD_C)) continue;
        while (phase >= hz)
        {
            phase -= hz;
            if (replayTick(job) != CREW_RUNNING) break;
            if (reportsCollect(job, hz, fast))
            {
                if (fast) phase = 0;
                fast = 0;
                break;
            }
        }
        draw(job, fast, job->crew.result != CREW_RUNNING && finish(c, m, job));
    }
    floorEnd();
}
