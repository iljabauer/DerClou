#include <genesis.h>
#include "audio.h"
#include "effects.h"
#include "kiosk.h"
#include "kiosk_art.h"
#include "panel.h"
#include "aftermath.h"
#include "career.h"
#include "streets.h"
#include "plan.h"
#include "save.h"

enum
{
    FLOOR = TILE_USER_INDEX,
    ACTOR = FLOOR + sizeof(floor_tiles) / 32,
    HUD = ACTOR + sizeof(actor_tiles) / 32,
    VIEW_ROWS = 22
};
enum { EDIT, PLAY, RESULT };
_Static_assert((HUD + PANEL_FONT_COUNT + FONT_LEN) * 32 <= 0xC000, "VRAM full");

static Plan plan;
static Replay replay;
static u16 mode;
static u16 cachedRows[32];
static u16 saved;
static bool adventure;

static void showPanel(const Burglar *actor)
{
    char number[8];
    panelClear();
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
        keys = plan.count ? "B Undo   C Sichern   START Abspielen" : "Kreuz Gehen   C Sichern   B Titel";
        if (planContext(actor) != NO_ACTION) keys = "A/C Aktion   B Undo   START Abspielen";
        if (plan.count == sizeof(plan.actions)) hint = "Plan voll";
        else switch (planContext(actor))
        {
            case OPEN_DOOR: hint = "A  T" UE "r mit Brecheisen " OE "ffnen"; break;
            case OPEN_TILL: hint = "A  Kasse mit Brecheisen " OE "ffnen"; break;
            case TAKE_CASH: hint = "A  Geld nehmen"; break;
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
        keys = adventure && actor->loot && atCar(actor) ? "A Weiter  B Plan  C Sichern" :
               "A Titel  B Plan  C Sichern  START Neu";
        hint = !atCar(actor) ? "Matt hat den Fiat nicht erreicht." :
               actor->loot ? "Mit der Beute entkommen!" : "Keine Beute. Versuch es nochmal!";
    }
    label(2, 3, saved ? "Spielstand und Plan gespeichert." : hint, PAL3);
    label(2, 5, keys, PAL1);
    panelShow();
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
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    PAL_setPalette(PAL0, floor_palette, CPU);
    PAL_setPalette(PAL2, actor_palette, CPU);
    VDP_loadTileData((const u32 *)floor_tiles, FLOOR, ACTOR - FLOOR, DMA);
    VDP_loadTileData((const u32 *)actor_tiles, ACTOR, HUD - ACTOR, DMA);
    panelInit(HUD, 28 - VIEW_ROWS);
    for (u16 i = 0; i < 32; ++i) cachedRows[i] = 0xffff;
    mode = EDIT;
    saved = 0;
    drawKiosk();
    nextFrame();
    VDP_setEnable(TRUE);
}

int loadKiosk(GameState *game)
{
    return slotMenu(game, &plan, 0);
}

void playKiosk(GameState *game, int resume)
{
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    u16 held = padRead(), repeat = 0;
    adventure = (game->events & GAME_ADVENTURE) != 0;
    if (adventure && (game->events & GAME_ESCAPED))
    {
        if (aftermath(game, &plan)) careerStart(game);
        streetStop();
        return;
    }
    if (!resume) planReset(&plan);
    audioPlay(MUSIC_HOTEL);
    initKiosk();
    while (TRUE)
    {
        u16 buttons = nextFrame();
        u16 pressed = buttons & ~held;
        held = buttons;
        if (saved && (--saved == 0 || pressed))
        {
            saved = 0;
            if (!pressed) { drawKiosk(); continue; }
        }
        if (pressed & BUTTON_B)
        {
            if (mode != EDIT)
            {
                mode = EDIT;
                effectsStop();
                audioPlay(MUSIC_HOTEL);
            }
            else if (plan.count) planUndo(&plan);
            else break;
            audioClick(TRUE, FALSE);
        }
        else if (mode == PLAY)
        {
            u16 before = replay.actor.ticks;
            u16 cursor = replay.cursor;
            if (replayFrame(&replay, &plan, hz))
            {
                mode = RESULT;
                bool escaped = atCar(&replay.actor) && replay.actor.loot;
                audioPlay(escaped ? MUSIC_OK : MUSIC_FAILED);
                effectsPlay(escaped ? SFX_CAR : SFX_KNOCK);
                if (escaped)
                    gameFinish(game, replay.actor.loot, replay.actor.ticks);
            }
            if (before == replay.actor.ticks) continue;
            if (cursor < plan.count)
            {
                u16 action = plan.actions[cursor];
                if (replay.elapsed == 1 && (action == OPEN_DOOR || action == OPEN_TILL))
                    effectsPlay(SFX_TOOL);
                if (replay.cursor != cursor && action >= OPEN_DOOR)
                    effectsPlay(action == OPEN_DOOR ? SFX_DOOR : action == OPEN_TILL ? SFX_TILL : SFX_LOOT);
            }
            if (mode == PLAY && before == plan.end.ticks / 5) audioPlay(MUSIC_BRUCH2);
        }
        else if ((pressed & BUTTON_C) && (mode == RESULT || planContext(&plan.end) == NO_ACTION))
        {
            if (slotMenu(game, &plan, 1)) saved = hz * 2;
            held = padRead();
        }
        else if ((pressed & BUTTON_START) && plan.count)
        {
            replayStart(&replay);
            mode = PLAY;
            audioPlay(MUSIC_BRUCH1);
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
    if (adventure && (game->events & GAME_ESCAPED))
    {
        if (aftermath(game, &plan)) careerStart(game);
        streetStop();
    }
}
