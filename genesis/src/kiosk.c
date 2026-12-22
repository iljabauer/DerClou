#include <genesis.h>
#include "audio.h"
#include "effects.h"
#include "kiosk.h"
#include "kiosk_art.h"
#include "panel.h"
#include "aftermath.h"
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
static bool practice, escaped;

static bool toPolice(const GameState *game)
{
    return (game->events & (GAME_ADVENTURE | GAME_ESCAPED)) == (GAME_ADVENTURE | GAME_ESCAPED);
}

static u16 editAction(void)
{
    return plan.count == sizeof(plan.actions) ? NO_ACTION : planContext(&plan.end);
}

static const char *editHint(u16 action)
{
    if (plan.count == sizeof(plan.actions)) return "Plan voll. Mit B Platz schaffen.";
    if (action == OPEN_DOOR) return "T" UE "r mit dem Brecheisen aufbrechen";
    if (action == OPEN_TILL) return "Kasse mit dem Brecheisen aufbrechen";
    if (action == TAKE_CASH) return "Geld aus der Kasse nehmen";
    if (plan.end.loot) return atCar(&plan.end) ? "Der Fluchtweg zum Fiat steht!" : "Mit der Beute zur" UE "ck zum Fiat!";
    if (plan.end.landscape == LOCKED) return "Geh vor die T" UE "r und schau nach oben.";
    return plan.end.landscape == INSIDE ? "Zur Kasse rechts am Tresen." : "Zur" UE "ck zur offenen Kasse!";
}

static void showPlayback(bool fast)
{
    static const char *const steps[] = {
        "Matt geht nach oben.", "Matt geht nach unten.", "Matt geht nach rechts.", "Matt geht nach links.",
        "Matt bricht die T" UE "r auf.", "Matt bricht die Kasse auf.", "Matt nimmt das Geld.", "Plan beendet."
    };
    u16 action = replay.cursor < plan.count ? plan.actions[replay.cursor] : NO_ACTION;
    label(2, 2, steps[action], PAPER);
    if (action >= OPEN_DOOR && action != NO_ACTION)
    {
        static const char bar[] = "#######################";
        enum { WIDTH = sizeof(bar) - 1 };
        u16 ticks = planDuration[action];
        u16 left = (ticks - replay.elapsed + 2) / 3;
        u16 filled = WIDTH * replay.elapsed / ticks;
        char number[8];
        uintToStr(left, number, 1);
        label(2, 3, "[-----------------------]", PAPER);
        label(3, 3, bar + WIDTH - filled, GOLD);
        label(29, 3, "noch    s", PAPER);
        label(left < 10 ? 35 : 34, 3, number, GOLD);
    }
    label(2, 5, fast ? "Tempo x32" : "C halten: Tempo x32", fast ? GOLD : PAPER);
    label(27, 5, "B Zum Plan", GOLD);
}

static void showPanel(const Burglar *actor, bool fast, bool onward)
{
    char number[8];
    u16 seconds = actor->ticks / 3;
    panelClear();
    const char *title = mode == EDIT ? "KIOSK / PLAN" : mode == PLAY ? "EINBRUCH" : "ERGEBNIS";
    if (practice) title = mode == EDIT ? "TEST / PLAN" : mode == PLAY ? "PROBELAUF" : "TESTERGEBNIS";
    label(2, 0, title, GOLD);
    uintToStr(seconds / 60, number, 2);
    number[2] = ':';
    uintToStr(seconds % 60, number + 3, 2);
    label(16, 0, "Zeit", PAPER);
    label(21, 0, number, GOLD);
    label(28, 0, "Beute $", PAPER);
    uintToStr(mode == RESULT && !escaped ? 0 : actor->loot, number, 1);
    label(35, 0, number, GOLD);

    if (mode == PLAY) showPlayback(fast);
    else if (mode == EDIT)
    {
        u16 action = editAction();
        label(2, 2, editHint(action), PAPER);
        if (plan.count < sizeof(plan.actions)) label(2, 4, "Kreuz Gehen", GOLD);
        label(21, 4, plan.count ? "B Schritt zur" UE "ck" : onward ? "B Weiter" : "B Zum Titel", GOLD);
        label(2, 5, action == NO_ACTION ? "C Speichern" : "A/C Aktion", GOLD);
        if (plan.count) label(21, 5, practice ? "Start Probelauf" : "Start Einbruch", GOLD);
    }
    else
    {
        const char *hint = escaped ? "Mit der Beute entkommen!" :
                           !actor->loot ? "Keine Beute! Erst zur Kasse." :
                           !atCar(actor) ? "Zu weit vom Fiat. Beute verloren!" : "Auftrag nicht abgeschlossen.";
        label(2, 2, hint, PAPER);
        label(2, 4, onward ? "A Weiter" : "A Zum Titel", GOLD);
        label(21, 4, "B Zum Plan", GOLD);
        label(2, 5, "C Speichern", GOLD);
        label(21, 5, "Start Wiederholen", GOLD);
    }
    if (saved) label(2, 3, "Spielstand und Plan gespeichert.", PAPER);
    panelShow();
}

static void drawKiosk(const GameState *game, bool fast)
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
    if (mode != RESULT && actor->ticks && (mode == EDIT || !replay.elapsed))
        frame += 1 + ((actor->x + actor->y) >> 1 & 1);
    VDP_setSpriteFull(0, 2 * actor->x - 34, 2 * actor->y - 66 - scroll, SPRITE_SIZE(4, 4),
                      TILE_ATTR_FULL(PAL2, 0, 0, 0, ACTOR + frame * 16), 1);
    VDP_setSpriteFull(1, 2 * CAR_X - 34, 2 * CAR_Y - 66 - scroll, SPRITE_SIZE(4, 4),
                      TILE_ATTR_FULL(PAL2, 0, 0, 0, ACTOR + 12 * 16), 0);
    VDP_updateSprites(2, DMA_QUEUE);
    showPanel(actor, fast, toPolice(game));
}

static void initKiosk(const GameState *game)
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
    practice = (game->events & GAME_ESCAPED) != 0;
    drawKiosk(game, FALSE);
    nextFrame();
    VDP_setEnable(TRUE);
}

int loadKiosk(GameState *game)
{
    return slotMenu(game, &plan, 0);
}

static void playFrame(GameState *game, u16 hz, bool fast)
{
    // Run the same 3 Hz clock at either speed. Process cues on each tick,
    // but draw and service audio just once per video frame.
    for (u16 frames = fast ? 32 : 1; frames; --frames)
    {
        u16 before = replay.actor.ticks;
        u16 cursor = replay.cursor;
        if (replayFrame(&replay, &plan, hz))
        {
            mode = RESULT;
            escaped = atCar(&replay.actor) && replay.actor.loot &&
                      (practice || gameFinish(game, replay.actor.loot, replay.actor.ticks));
            audioPlay(escaped ? MUSIC_OK : MUSIC_FAILED);
            effectsPlay(escaped ? SFX_CAR : SFX_KNOCK);
            break;
        }
        if (before == replay.actor.ticks) continue;
        u16 action = plan.actions[cursor];
        if (replay.elapsed == 1 && (action == OPEN_DOOR || action == OPEN_TILL))
            effectsPlay(SFX_TOOL);
        if (replay.cursor != cursor && action >= OPEN_DOOR)
            effectsPlay(action == OPEN_DOOR ? SFX_DOOR : action == OPEN_TILL ? SFX_TILL : SFX_LOOT);
        if (before == plan.end.ticks / 5) audioPlay(MUSIC_BRUCH2);
    }
}

int playKiosk(GameState *game, int resume)
{
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    u16 held = padRead(), repeat = 0;
    if (toPolice(game))
    {
        int next = aftermath(game, &plan);
        streetStop();
        return next;
    }
    if (!resume) planReset(&plan);
    audioPlay(MUSIC_HOTEL);
    initKiosk(game);
    while (TRUE)
    {
        u16 buttons = nextFrame();
        u16 pressed = buttons & ~held;
        bool fast = (buttons & BUTTON_C) != 0;
        bool speedChanged = ((buttons ^ held) & BUTTON_C) != 0;
        held = buttons;
        if (saved && !pressed && !--saved)
        {
            drawKiosk(game, FALSE);
            continue;
        }
        if (pressed & BUTTON_B)
        {
            saved = 0;
            if (mode != EDIT)
            {
                mode = EDIT;
                practice = (game->events & GAME_ESCAPED) != 0;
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
            playFrame(game, hz, fast);
            if (before == replay.actor.ticks && !speedChanged) continue;
        }
        else if ((pressed & BUTTON_START) && plan.count)
        {
            saved = 0;
            practice = (game->events & GAME_ESCAPED) != 0;
            replayStart(&replay);
            mode = PLAY;
            effectsStop();
            audioPlay(MUSIC_BRUCH1);
            audioClick(FALSE, FALSE);
        }
        else if ((pressed & BUTTON_C) && (mode == RESULT || editAction() == NO_ACTION))
        {
            saved = slotMenu(game, &plan, 1) ? hz * 2 : 0;
            held = padRead();
        }
        else if (mode == RESULT)
        {
            if (pressed & BUTTON_A) break;
            continue;
        }
        else if (pressed & (BUTTON_C | BUTTON_A))
        {
            saved = 0;
            audioClick(!planRecord(&plan, editAction()), FALSE);
        }
        else if (buttons & BUTTON_DIR)
        {
            if (!(pressed & BUTTON_DIR) && repeat) { --repeat; continue; }
            repeat = (pressed & BUTTON_DIR) ? 10 : 3;
            u16 dir = buttons & BUTTON_UP ? GO_UP : buttons & BUTTON_DOWN ? GO_DOWN :
                      buttons & BUTTON_RIGHT ? GO_RIGHT : GO_LEFT;
            if (!planRecord(&plan, dir)) continue;
            saved = 0;
        }
        else continue;
        drawKiosk(game, fast);
    }
    VDP_setEnable(FALSE);
    VDP_clearSprites();
    VDP_updateSprites(1, DMA);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    if (toPolice(game))
    {
        int next = aftermath(game, &plan);
        streetStop();
        return next;
    }
    return 0;
}
