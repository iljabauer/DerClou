#include <assert.h>
#include <string.h>
#include "progress.h"
#include "planfile.h"
#include "audio.h"
#include "career.h"
#include "panel.h"
#include "save.h"
#include "storage.h"

static Campaign campaign;
static GameState game;
static Plan plan;
static char rows[6][41];
static const char *keys;

int careerLoad(u16 slot) { return progressLoad(slot, &campaign); }
int careerSave(u16 slot) { return progressSave(slot, &campaign); }
void audioClick(bool back, bool moving) { (void)back; (void)moving; }
void panelShow(void) {}
void panelClear(void)
{
    for (unsigned y = 0; y < 6; ++y) memset(rows[y], ' ', 40);
}

void label(u16 x, u16 y, const char *text, u16 color)
{
    assert(y < 6 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    while (*text)
    {
        assert(rows[y][x] == ' ');
        rows[y][x++] = *text++;
    }
}

u16 padRead(void) { return PAD_C; }
u16 nextFrame(void)
{
    switch (*keys++)
    {
        case 'u': return PAD_UP;
        case 'd': return PAD_DOWN;
        case 'a': return PAD_A;
        case 's': return PAD_START;
        case 'b': return PAD_B;
        case ' ': return 0;
        default: assert(0); return 0;
    }
}

enum { LOAD, KIOSK_SAVE, CAREER_SAVE };
static int menu(int mode, const char *input)
{
    keys = input;
    int result = mode == CAREER_SAVE ? slotMenu(0, 0, 1) : slotMenu(&game, &plan, mode == KIOSK_SAVE);
    assert(!*keys);
    return result;
}

int main(void)
{
    gameNew(&game);
    assert(gameAccept(&game));
    planReset(&plan);
    campaignInit(&campaign);
    assert(!menu(LOAD, "ub") && strstr(rows[0], "Platz 3/3") && strstr(rows[2], "Freier"));
    assert(menu(KIOSK_SAVE, "us") == 1);
    assert(planRecord(&plan, GO_RIGHT));
    assert(!menu(KIOSK_SAVE, "uab") && strstr(rows[4], "Kiosk samt Plan"));
    assert(strstr(rows[3], "0 Schritte") && plan.count == 1);
    assert(menu(KIOSK_SAVE, "ua a") == 1);

    static Editor editor;
    const JobPlan job = {.building = GAME_KIOSK};
    const CrewTrack matt = {.id = MARKET_MATT};
    assert(editorInit(&editor, GAME_KIOSK, &matt, 1));
    assert(planFile(&editor, &job, 0, 1, 0) == PLANFILE_OK);
    assert(!menu(LOAD, "b") && strstr(rows[2], "Nur Bandenplan"));
    assert(!menu(KIOSK_SAVE, "ab") && strstr(rows[4], "Bandenplan ersetzen?"));
    campaign.wallet.money = UINT32_MAX;
    campaign.minute = 5;
    assert(menu(CAREER_SAVE, "a") == 1 && planFilePresent(0));
    assert(!menu(CAREER_SAVE, "ab") && strstr(rows[4], "Plan bleibt"));
    assert(!menu(KIOSK_SAVE, "ab") && strstr(rows[4], "Spiel und Bandenplan"));
    assert(strstr(rows[2], "London") && strstr(rows[2], "00:05") && strstr(rows[3], "$4294967295"));

    campaign.wallet.money = 42;
    planReset(&plan);
    gameNew(&game);
    assert(!menu(LOAD, "dub") && strstr(rows[4], "Bandenplan"));
    assert(!menu(LOAD, "ub") && strstr(rows[3], "1 Schritt") && strstr(rows[3], "$18"));
    assert(campaign.wallet.money == 42 && game.money == 3 && !plan.count);
    assert(menu(LOAD, "s") == 2 && campaign.wallet.money == UINT32_MAX);
    assert(menu(LOAD, "ua") == 1 && game.money == 18 && plan.count == 1);
    // Moving away cancels confirmation. The surviving half of an old kiosk
    // pair is neither a separate crew plan nor a broken campaign.
    assert(!menu(CAREER_SAVE, "auab") && strstr(rows[4], "Kiosk samt Plan"));
    assert(menu(CAREER_SAVE, "ua a") == 1);
    assert(!menu(LOAD, "ub") && strstr(rows[2], "Karriere") && !strstr(rows[4], "Bandenplan"));
    assert(menu(KIOSK_SAVE, "a a") == 1 && !planFilePresent(0));

    storageHostSRAM[0] ^= 1;
    assert(!menu(LOAD, "ab") && strstr(rows[2], "unlesbar"));
    assert(!menu(CAREER_SAVE, "ab") && strstr(rows[4], "Unlesbare"));
    storageHostWritesLeft = 10;
    assert(!menu(CAREER_SAVE, "dab") && strstr(rows[4], "Schreibfehler"));
    storageHostWritesLeft = -1;
    assert(!menu(LOAD, "db") && strstr(rows[2], "unlesbar"));
    puts("Slots: 40x6 previews, controller flow, shared plans, failed writes and live state passed");
}
