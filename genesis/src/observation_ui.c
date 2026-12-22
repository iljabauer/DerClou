#include "observation_ui.h"
#include "observation.h"
#include "observation_data.h"
#include "buildings.h"
#include "panel.h"
#include "streets.h"
#include "travel.h"

typedef struct {
    const CampaignBuilding *info;
    const char *entries[3];
    uint16_t times[3];
    unsigned skip;
} Logbook;

static void number(unsigned x, unsigned y, unsigned value)
{
    char text[] = "000";
    if (value >= 100) text[0] += value / 100;
    else text[0] = ' ';
    if (value >= 10) text[1] += value / 10 % 10;
    else text[1] = ' ';
    text[2] += value % 10;
    label(x, y, text, GOLD);
}

static void totals(const CampaignBuilding *info, unsigned row)
{
    label(1, row, "Kenntnis", PAPER);
    number(10, row, info->exactlyness);
    label(13, row, "/255", PAPER);
    label(20, row, "Auff" AE "lligkeit", PAPER);
    number(34, row, info->strike);
}

static unsigned prompt(const char *hint, unsigned mask)
{
    unsigned held = padRead();
    panelMenu(MENU_NORMAL, hint);
    for (;;)
    {
        unsigned now = nextFrame(), pressed = now & ~held & mask;
        if (pressed) return pressed;
        held = now;
    }
}

// A timestamp and 31 columns leave room for every original event in two
// rows. Retain the previous two reports without copying the text out of ROM.
static void entry(unsigned row, uint16_t minute, const char *text, unsigned color)
{
    clockLabel(1, row, minute, color);
    char line[32];
    unsigned n = 0, space = 0;
    while (text[n] && n < 31)
    {
        if (text[n] == ' ') space = n;
        line[n] = text[n];
        ++n;
    }
    if (text[n] && text[n] != ' ' && space) n = space;
    line[n] = 0;
    label(8, row, line, color);
    while (text[n] == ' ') ++n;
    if (text[n]) label(8, row+1, text+n, color);
}

static int report(void *context, uint16_t minute, const char *text)
{
    Logbook *log = context;
    // The original search can show more patrols before it checks for
    // cancellation. A single B must dismiss all of them on a controller.
    if (log->skip) return log->skip & PAD_B;
    for (unsigned i = 2; i; --i)
    {
        log->entries[i] = log->entries[i-1];
        log->times[i] = log->times[i-1];
    }
    log->entries[0] = text;
    log->times[0] = minute;
    panelClear();
    label(1, 0, "BEOBACHTUNG", GOLD);
    for (unsigned i = 0; i < 3 && log->entries[i]; ++i)
        entry(2 + 2*i, log->times[i], log->entries[i], i ? PAPER : GOLD);
    totals(log->info, 8);
    unsigned key = prompt("A Weiter  C Bis zum Ende  B Abbruch", PAD_A | PAD_START | PAD_B | PAD_C);
    log->skip = key & (PAD_C | PAD_B);
    return key & PAD_B;
}

static void thought(const char *text)
{
    NarrativeText line = {.speaker = "Matt Stuvysunt", .text = text, .portrait = 7};
    narrativePanel(0, &(NarrativeEvent){.kind = NARRATIVE_SAY, .text = &line});
}

void observationVisit(Campaign *c, uint32_t building)
{
    const BuildingDef *target = buildingFind(building);
    if (!c || !target || c->ending) return;
    travelScene(target->location);
    if (building == 509107UL)
    {
        thought(observationPalace);
        return;
    }
    Logbook log = {.info = campaignBuilding(c, building)};
    streetObserve(1);
    int result = observeBuilding(c, building, report, 0, &log);
    if (result)
    {
        if (result == 2) thought(observationFullDay);
        panelClear();
        label(1, 0, "BEOBACHTUNG BEENDET", GOLD);
        clockLabel(34, 0, c->minute, PAPER);
        totals(log.info, 2);
        label(1, 4, building == CAMPAIGN_TOWER || log.info->exactlyness >= 128 ? "Planung m" OE "glich." :
              "Zur Planung fehlen noch Informationen.", PAPER);
        prompt("A Weiter", PAD_A | PAD_B | PAD_START);
    }
    streetObserve(0);
}
