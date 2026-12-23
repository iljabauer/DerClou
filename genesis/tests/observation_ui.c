// Real watch, log, clock and eligibility; replace only the display and pad.
#include "mission.h"
#include "observation_ui.h"
#include "observation.h"
#include "observation_data.h"
#include "panel.h"
#include "streets.h"
#include "travel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { EMMA = 509001, PALACE = 509107 };
static Campaign c;
static char rows[10][41];
static unsigned colors[10][40], location, active, logs, summaries, thoughts, held;
static const char *keys;

void travelScene(unsigned short here) { location = here; }
void streetObserve(int on)
{
    assert(on == !active && location == 12);
    active = on;
}

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
    memset(colors, 0, sizeof colors);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40);
    for (; *text; ++x, ++text)
    {
        rows[y][x] = *text;
        colors[y][x] = color;
    }
}

void panelShow(void)
{
    if (strstr(rows[0], "Matt Stuvysunt"))
    {
        const char *thought = location == 79 ? observationPalace : observationFullDay;
        assert(active == (location != 79));
        for (unsigned row = 1; *thought; ++row)
        {
            size_t n = strcspn(thought, "\n");
            assert(row <= 8 && !strncmp(rows[row] + 1, thought, n));
            thought += n;
            if (*thought) ++thought;
        }
        ++thoughts;
        return;
    }
    assert(active);
    const CampaignBuilding *info = campaignBuilding(&c, EMMA);
    int ended = strstr(rows[0], "BEOBACHTUNG BEENDET") != NULL;
    unsigned row = ended ? 2 : 8;
    char field[4];
    snprintf(field, sizeof field, "%3u", info->exactlyness);
    assert(!strncmp(rows[row] + 10, field, 3));
    snprintf(field, sizeof field, "%3u", info->strike);
    assert(!strncmp(rows[row] + 34, field, 3));
    if (ended)
    {
        assert(strstr(rows[4], info->exactlyness >= 128 ? "Planung m" OE "glich." :
                      "Zur Planung fehlen noch Informationen."));
        ++summaries;
        return;
    }
    assert(strstr(rows[9], "A Weiter  C Bis zum Ende  B Abbruch"));
    // At 06:30 the fourth report must evict the 05:30 line. The previous
    // two remain legible even when the new line wraps onto a second row.
    if (logs == 3)
    {
        assert(c.minute == 390 && info->exactlyness == 30);
        assert(strstr(rows[2], "06:30  Zusteller bringen andere"));
        assert(strstr(rows[3], "Lebensmittel"));
        assert(strstr(rows[4], "06:06  Eine Patrouille f" AE "hrt vorbei..."));
        assert(strstr(rows[6], "06:00  Zusteller bringt frisches Obst"));
        assert(colors[2][8] == GOLD && colors[3][8] == GOLD &&
               colors[4][8] == PAPER && colors[6][8] == PAPER);
    }
    ++logs;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    // Leave the previous key held when a new page opens.
    if (held) return held = 0;
    assert(*keys);
    char key = *keys++;
    assert(strchr("ABCS", key));
    return held = key == 'A' ? PAD_A : key == 'B' ? PAD_B : key == 'C' ? PAD_C : PAD_START;
}

static void visit(unsigned id, const char *buttons, unsigned reports, unsigned notices)
{
    logs = summaries = thoughts = 0;
    keys = buttons;
    held = PAD_A;
    observationVisit(&c, id);
    assert(!*keys && !active && logs == reports && summaries == !!reports && thoughts == notices);
    assert(location == (id == PALACE ? 79 : 12));
}

static void fresh(unsigned minute)
{
    campaignInit(&c);
    c.minute = minute;
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_TAXI, .value = 12});
    marketSet(&c.shop.owned, 15, 1);
}

static void eligibility(void)
{
    Mission mission;
    CampaignCrew crew = {EMMA, {MARKET_MATT, 9802}, 9802, 15, 0};
    fresh(330);
    const CampaignBuilding *info = campaignBuilding(&c, EMMA);
    assert(!info->has && !info->exactlyness && !info->strike);
    assert(campaignCheck(&c, EMMA, 15, 9802) == CAMPAIGN_NO_BUILDING);
    assert(!missionPrepare(&mission, &c, &crew));
    visit(EMMA, "AAAAAAAAAAABA", 12, 0);
    assert(info->has && info->exactlyness == 120 && c.minute == 721);
    assert(campaignCheck(&c, EMMA, 15, 9802) == CAMPAIGN_NO_KNOWLEDGE);
    assert(!missionPrepare(&mission, &c, &crew));

    // Fresh run: B on report 13 counts that report and the final minute.
    fresh(330);
    visit(EMMA, "AAAAAAAAAAAABA", 13, 0);
    assert(info->exactlyness == 130 && c.minute == 733 && info->strike);
    assert(campaignCheck(&c, EMMA, 15, 9802) == CAMPAIGN_READY);
    assert(missionPrepare(&mission, &c, &crew) && mission.plan.uncertainty == 125);
}

int main(void)
{
    eligibility();
    // B persists through the search even when several patrols follow.
    // No watch minute is charged once the search reaches 05:30.
    fresh(1439);
    visit(EMMA, "BA", 1, 0);
    assert(c.day == 712879 && c.minute == 330 && c.buildings[1].exactlyness == 60);
    visit(EMMA, "BA", 1, 0);
    assert(c.minute == 331 && c.buildings[1].exactlyness == 70);
    // A/Start followed by C must have the same effect as a full watch.
    fresh(1439);
    Campaign expected = c;
    assert(observeBuilding(&expected, EMMA, NULL, NULL, NULL) == 2);
    visit(EMMA, "ASCAA", 3, 1);
    assert(c.day == 712880 && c.minute == 330 && c.buildings[1].exactlyness == 255);
    assert(!memcmp(&c, &expected, sizeof c));

    // Profi's Palace warning replaces the entire watch, even with plans.
    fresh(330);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_TAXI, .value = 79});
    expected = c;
    visit(PALACE, "B", 0, 1);
    assert(!memcmp(&c, &expected, sizeof c) && !campaignBuilding(&c, PALACE)->has);
    campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
    assert(campaignHotel(&c) == CAMPAIGN_PALACE_PLANS);
    expected = c;
    visit(PALACE, "A", 0, 1);
    assert(!memcmp(&c, &expected, sizeof c) && campaignBuilding(&c, PALACE)->exactlyness == 255);
    assert(campaignCheck(&c, PALACE, 15, 9802) == CAMPAIGN_READY);
    puts("Observation UI: 120 blocked, 130 eligible, rolling log, stop, full watch and Palace passed");
    return 0;
}
