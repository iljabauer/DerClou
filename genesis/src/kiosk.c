#include <genesis.h>
#include "audio.h"
#include "kiosk.h"
#include "kiosk_art.h"
#include "plan.h"

enum
{
    FLOOR = TILE_USER_INDEX,
    ACTOR = FLOOR + sizeof(floor_tiles) / 32,
    HUD = ACTOR + sizeof(actor_tiles) / 32,
    VIEW_ROWS = 22
};
enum { EDIT, PLAY, RESULT };
_Static_assert((HUD + sizeof(hud_tiles) / 32 + FONT_LEN) * 32 <= 0xC000, "VRAM full");

static Plan plan;
static Replay replay;
static u16 mode;
static u16 panel[6 * 40];
static u16 cachedRows[32];

// Extra MENU.FNT glyphs after ASCII; the dollar tile holds a pound sign.
#define AE "\177"
#define OE "\200"
#define UE "\201"

static void label(u16 x, u16 y, const char *text, u16 palette)
{
    while (*text && x < 40)
        panel[y * 40 + x++] = TILE_ATTR_FULL(palette, 1, 0, 0, HUD + (u8)*text++ - 32);
}

static void showPanel(const Burglar *actor)
{
    char number[8];
    for (u16 i = 0; i < 6 * 40; ++i) panel[i] = TILE_ATTR_FULL(PAL3, 1, 0, 0, HUD);
    label(2, 1, mode == EDIT ? "KIOSK / PLAN" : mode == PLAY ? "EINBRUCH" : "ERGEBNIS", PAL1);
    uintToStr(actor->ticks / 3, number, 3);
    label(17, 1, number, PAL3);
    label(21, 1, "Sek. Beute: $", PAL3);
    uintToStr(actor->loot, number, 3);
    label(34, 1, number, PAL1);

    const char *hint;
    const char *keys;
    if (mode == EDIT)
    {
        keys = plan.count ? "B R" UE "ckg" AE "ngig        START Abspielen" : "Steuerkreuz: Gehen     B Zum Titel";
        if (plan.count == sizeof(plan.actions)) hint = "Plan voll";
        else switch (planContext(actor))
        {
            case OPEN_DOOR: hint = "C  T" UE "r mit Brecheisen " OE "ffnen"; break;
            case OPEN_TILL: hint = "C  Kasse mit Brecheisen " OE "ffnen"; break;
            case TAKE_CASH: hint = "C  Geld nehmen"; break;
            default:
                if (actor->loot) hint = atCar(actor) ? "Flucht bereit. Plan jetzt abspielen!" : "Zur" UE "ck zum Fiat!";
                else hint = actor->landscape == LOCKED ? "Geh zur T" UE "r und schau nach oben." : "Zur Kasse rechts am Tresen.";
        }
    }
    else if (mode == PLAY)
    {
        keys = "B  Zur" UE "ck zum Plan";
        u16 action = replay.cursor < plan.count ? plan.actions[replay.cursor] : NO_ACTION;
        if (action == OPEN_DOOR) hint = "Matt bricht die T" UE "r auf ...";
        else if (action == OPEN_TILL) hint = "Matt bricht die Kasse auf ...";
        else if (action == TAKE_CASH) hint = "Matt nimmt das Geld ...";
        else hint = actor->loot ? "Auf dem Weg zum Fiat ..." : "Matt folgt dem Plan ...";
    }
    else
    {
        keys = "A Titel   B Plan   START Nochmal";
        hint = !atCar(actor) ? "Matt hat den Fiat nicht erreicht." :
               actor->loot ? "Mit der Beute entkommen!" : "Keine Beute. Versuch es nochmal!";
    }
    label(2, 3, hint, PAL3);
    label(2, 5, keys, PAL1);
    VDP_setTileMapDataRect(BG_A, panel, 0, VIEW_ROWS, 40, 6, 40, DMA_QUEUE);
}

static void drawKiosk(void)
{
    const Burglar *actor = mode == EDIT ? &plan.end : &replay.actor;
    // The 40-row map scrolls through a 32-row plane. Only replace rows
    // entering the viewport or changed by the door/register.
    s16 scroll = 2 * (s16)actor->y - 64 + 14 - VIEW_ROWS * 4;
    scroll = clamp(scroll, 0, (40 - VIEW_ROWS) * 8);
    for (u16 y = scroll / 8; y < (scroll + 7) / 8 + VIEW_ROWS; ++y)
    {
        u16 row = floor_rows[actor->landscape * 40 + y];
        if (cachedRows[y & 31] == row) continue;
        cachedRows[y & 31] = row;
        VDP_setTileMapDataRowEx(BG_B, floor_map + row * 32, FLOOR, y & 31, 4, 32, DMA_QUEUE);
    }
    VDP_setVerticalScrollVSync(BG_B, scroll);
    u16 frame = actor->facing * 3;
    if (mode != RESULT && actor->ticks) frame += 1 + ((actor->x + actor->y) >> 1 & 1);
    VDP_setSpriteFull(0, 2 * actor->x - 34, 2 * actor->y - 66 - scroll, SPRITE_SIZE(4, 4),
                      TILE_ATTR_FULL(PAL2, 0, 0, 0, ACTOR + frame * 16), 1);
    VDP_setSpriteFull(1, 2 * CAR_X - 34, 2 * CAR_Y - 66 - scroll, SPRITE_SIZE(4, 4),
                      TILE_ATTR_FULL(PAL2, 0, 0, 0, ACTOR + 12 * 16), 0);
    VDP_updateSprites(2, DMA_QUEUE);
    showPanel(actor);
}

static void initKiosk(void)
{
    static const u16 gold[16] = {0, 0x222, 0x4ae};
    static const u16 paper[16] = {0, 0x222, 0xcee};
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    PAL_setPalette(PAL0, floor_palette, CPU);
    PAL_setPalette(PAL1, gold, CPU);
    PAL_setPalette(PAL2, actor_palette, CPU);
    PAL_setPalette(PAL3, paper, CPU);
    VDP_loadTileData((const u32 *)floor_tiles, FLOOR, ACTOR - FLOOR, DMA);
    VDP_loadTileData((const u32 *)actor_tiles, ACTOR, HUD - ACTOR, DMA);
    VDP_loadTileData((const u32 *)hud_tiles, HUD, sizeof(hud_tiles) / 32, DMA);
    for (u16 i = 0; i < 32; ++i) cachedRows[i] = 0xffff;
    planReset(&plan);
    mode = EDIT;
    drawKiosk();
    SYS_doVBlankProcess();
    audioTick();
    VDP_setEnable(TRUE);
}

void playKiosk(void)
{
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    u16 held = JOY_readJoypad(JOY_1), repeat = 0;
    initKiosk();
    while (TRUE)
    {
        SYS_doVBlankProcess();
        audioTick();
        u16 buttons = JOY_readJoypad(JOY_1);
        u16 pressed = buttons & ~held;
        held = buttons;
        if (pressed & BUTTON_B)
        {
            if (mode != EDIT) mode = EDIT;
            else if (plan.count) planUndo(&plan);
            else break;
            audioClick(TRUE, FALSE);
        }
        else if (mode == PLAY)
        {
            u16 before = replay.actor.ticks;
            if (replayFrame(&replay, &plan, hz)) mode = RESULT;
            if (before == replay.actor.ticks) continue;
        }
        else if ((pressed & BUTTON_START) && plan.count)
        {
            replayStart(&replay);
            mode = PLAY;
            audioClick(FALSE, FALSE);
        }
        else if (mode == RESULT)
        {
            if (pressed & BUTTON_A) break;
            continue;
        }
        else if (pressed & (BUTTON_C | BUTTON_A))
        {
            audioClick(!planRecord(&plan, planContext(&plan.end)), FALSE);
        }
        else if (buttons & BUTTON_DIR)
        {
            if (!(pressed & BUTTON_DIR) && repeat) { --repeat; continue; }
            repeat = (pressed & BUTTON_DIR) ? 10 : 3;
            u16 dir = buttons & BUTTON_UP ? GO_UP : buttons & BUTTON_DOWN ? GO_DOWN :
                      buttons & BUTTON_RIGHT ? GO_RIGHT : GO_LEFT;
            if (!planRecord(&plan, dir)) continue;
        }
        else continue;
        drawKiosk();
    }
    VDP_setEnable(FALSE);
    VDP_clearSprites();
    VDP_updateSprites(1, DMA);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
}
