#include "kiosk.h" // stdint.h before the SGDK aliases
#include <genesis.h>
#include "audio.h"
#include "effects.h"
#include "kiosk_art.h"
#include "kiosk_plan.h"
#include "kiosk_result.h"
#include "investigate.h"
#include "planner.h"
#include "panel.h"
#include "aftermath.h"
#include "streets.h"
#include "plan.h"

enum
{
    FLOOR = TILE_USER_INDEX,
    ACTOR = FLOOR + sizeof(floor_tiles) / 32,
    HUD = ACTOR + sizeof(actor_tiles) / 32,
    VIEW_ROWS = 22
};
enum { EDIT, PLAY, RESULT };
_Static_assert((HUD + HUD_TILES + FONT_LEN) * 32 <= 0xC000, "VRAM full");

static Plan zoomPlan;
static Replay replay;
static u16 mode;
static u16 cachedRows[32];
static bool practice, escaped;

static bool toPolice(const GameState *game)
{
    return (game->events & (GAME_ADVENTURE | GAME_ESCAPED)) == (GAME_ADVENTURE | GAME_ESCAPED);
}

static u16 editAction(void)
{
    return zoomPlan.count == sizeof(zoomPlan.actions) ? NO_ACTION : planContext(&zoomPlan.end);
}

static const char *editHint(u16 action)
{
    if (zoomPlan.count == sizeof(zoomPlan.actions)) return "Plan voll. Mit B Platz schaffen.";
    if (action == OPEN_DOOR) return "T" UE "r mit dem Brecheisen aufbrechen";
    if (action == OPEN_TILL) return "Kasse mit dem Brecheisen aufbrechen";
    if (action == TAKE_CASH) return "Geld aus der Kasse nehmen";
    if (zoomPlan.end.loot) return atCar(&zoomPlan.end) ? "Der Fluchtweg zum Wagen steht!" : "Mit der Beute zur" UE "ck zum Wagen!";
    if (zoomPlan.end.landscape == LOCKED) return "Geh vor die T" UE "r und schau nach oben.";
    return zoomPlan.end.landscape == INSIDE ? "Kasse rechts. C: auch zum Tresor." : "Zur" UE "ck zur offenen Kasse!";
}

static void showPlayback(bool fast)
{
    static const char *const steps[] = {
        "Matt geht nach oben.", "Matt geht nach unten.", "Matt geht nach rechts.", "Matt geht nach links.",
        "Matt bricht die T" UE "r auf.", "Matt bricht die Kasse auf.", "Matt nimmt das Geld.", "Plan beendet."
    };
    u16 action = replay.cursor < zoomPlan.count ? zoomPlan.actions[replay.cursor] : NO_ACTION;
    label(2, 2, steps[action], PAPER);
    if (action >= OPEN_DOOR && action != NO_ACTION)
    {
        u16 ticks = planDuration[action];
        u16 left = (ticks - replay.elapsed + 2) / 3;
        char number[8];
        uintToStr(left, number, 1);
        hudProgress(23 * replay.elapsed / ticks);
        label(29, 3, "noch    s", PAPER);
        label(left < 10 ? 35 : 34, 3, number, GOLD);
    }
    hudHint(2, 4, "C", fast ? "Tempo x32" : "halten: Tempo x32");
    hudHint(27, 4, "B", "Zum Plan");
}

static void showPanel(const Burglar *actor, bool fast, bool onward)
{
    char number[8];
    u16 seconds = actor->ticks / 3;
    panelClear();
    const char *title = mode == EDIT ? "KIOSK / PLAN" : mode == PLAY ? "EINBRUCH" : "ERGEBNIS";
    if (practice) title = mode == EDIT ? "TEST / PLAN" : mode == PLAY ? "PROBELAUF" : "TESTERGEBNIS";
    label(2, 0, title, GOLD);
    hudRule(1);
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
        if (action == NO_ACTION) label(2, 2, editHint(action), PAPER);
        else hudHint(2, 2, "A", editHint(action));
        if (zoomPlan.count < sizeof(zoomPlan.actions)) hudHint(2, 4, "*", "Gehen");
        hudHint(21, 4, "B", zoomPlan.count ? "Schritt zur" UE "ck" : onward ? "Weiter" : "Zum Hotel");
        if (!practice) hudHint(2, 5, "C", "Erweiterter Plan");
        if (zoomPlan.count) hudHint(21, 5, "S", practice ? "Probelauf" : "Einbruch");
    }
    else
    {
        const char *hint = escaped ? "Mit der Beute entkommen!" :
                           !actor->loot ? "Keine Beute! Erst zur Kasse." :
                           !atCar(actor) ? "Zu weit vom Wagen. Beute verloren!" : "Auftrag nicht abgeschlossen.";
        label(2, 2, hint, GOLD);
        hudHint(2, 4, "A", onward ? "Weiter" : "Zum Hotel");
        hudHint(21, 4, "B", "Zum Plan");
        hudHint(21, 5, "S", "Wiederholen");
    }
    panelShow();
}

static void drawKiosk(const GameState *game, bool fast)
{
    const Burglar *actor = mode == EDIT ? &zoomPlan.end : &replay.actor;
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
    hudInit(HUD, 28 - VIEW_ROWS);
    for (u16 i = 0; i < 32; ++i) cachedRows[i] = 0xffff;
    mode = EDIT;
    practice = FALSE;
    drawKiosk(game, FALSE);
    nextFrame();
    VDP_setEnable(TRUE);
}

static void playFrame(GameState *game, u16 hz, bool fast)
{
    // Run the same 3 Hz clock at either speed. Process cues on each tick,
    // but draw and service audio just once per video frame.
    for (u16 frames = fast ? 32 : 1; frames; --frames)
    {
        u16 before = replay.actor.ticks;
        u16 cursor = replay.cursor;
        if (replayFrame(&replay, &zoomPlan, hz))
        {
            mode = RESULT;
            escaped = atCar(&replay.actor) && replay.actor.loot &&
                      (practice || kioskFinishQuick(game, replay.actor.loot, replay.actor.ticks));
            audioPlay(escaped ? MUSIC_OK : MUSIC_FAILED);
            effectsPlay(escaped ? SFX_CAR : SFX_KNOCK);
            break;
        }
        if (before == replay.actor.ticks) continue;
        u16 action = zoomPlan.actions[cursor];
        if (replay.elapsed == 1 && (action == OPEN_DOOR || action == OPEN_TILL))
            effectsPlay(SFX_TOOL);
        if (replay.cursor != cursor && action >= OPEN_DOOR)
            effectsPlay(action == OPEN_DOOR ? SFX_DOOR : action == OPEN_TILL ? SFX_TILL : SFX_LOOT);
        if (before == zoomPlan.end.ticks / 5) audioPlay(MUSIC_BRUCH2);
    }
}

static int copySteps(Editor *editor)
{
    return kioskImport(editor, &zoomPlan);
}

// B on an empty track abandons this copy. The zoom editor still owns its
// steps, including the ones that were undone in the full planner.
static int expandedPlan(GameState *game, Job *world, u16 hz)
{
    KioskPlan session;
    if (!kioskPrepare(&session, game) || !floorBegin(GAME_KIOSK)) return 0;
    int result = playPlanFrom(&session.config, hz, world, copySteps);
    nextFrame();
    int success = result > 0 && kioskFinishPlan(game, world);
    if (result)
    {
        audioPlay(success ? MUSIC_OK : MUSIC_FAILED);
        effectsPlay(success ? SFX_CAR : SFX_KNOCK);
        plannerDraw(world, world->selected);
        panelClear();
        hudTitle(1, "Kiosk / Ergebnis");
        hudRule(1);
        u32 value = jobLoot(world, 0);
        label(2, 2, !success ? "Flucht gescheitert." :
              value ? "Mit der Beute entkommen!" : "Ohne Beute entkommen.", GOLD);
        char number[11];
        uintToStr(world->crew.ticks / 3, number, 1);
        label(2, 3, "Zeit (Sekunden)", PAPER);
        label(23, 3, number, GOLD);
        label(2, 4, "Beute ($)", PAPER);
        uintToStr(success ? value : 0, number, 1);
        label(23, 4, number, GOLD);
        if (success && game->cigars) label(2, 5, "Davon Zigarren im Wert von $100", PAPER);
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
    floorEnd();
    return success ? 1 : result ? -1 : 0;
}

static void editKiosk(GameState *game, Job *world)
{
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    u16 held = padRead(), repeat = 0;
    planReset(&zoomPlan);
    audioPlay(MUSIC_HOTEL);
    // The quick actions are specifically timed and drawn for the crowbar.
    // Alternative equipment goes directly to the shared tool-aware planner.
    if (!gameRelation(game, GAME_HAS, GAME_CROWBAR))
    {
        int result;
        do { result = expandedPlan(game, world, hz); } while (result < 0);
        return;
    }
    initKiosk(game);
    while (TRUE)
    {
        u16 buttons = nextFrame();
        u16 pressed = buttons & ~held;
        bool fast = (buttons & BUTTON_C) != 0;
        bool speedChanged = ((buttons ^ held) & BUTTON_C) != 0;
        held = buttons;
        if (pressed & BUTTON_B)
        {
            if (mode != EDIT)
            {
                mode = EDIT;
                practice = (game->events & GAME_ESCAPED) != 0;
                effectsStop();
                audioPlay(MUSIC_HOTEL);
            }
            else if (zoomPlan.count) planUndo(&zoomPlan);
            else break;
            audioClick(TRUE, FALSE);
        }
        else if (mode == PLAY)
        {
            u16 before = replay.actor.ticks;
            playFrame(game, hz, fast);
            if (before == replay.actor.ticks && !speedChanged) continue;
        }
        else if ((pressed & BUTTON_START) && zoomPlan.count)
        {
            practice = (game->events & GAME_ESCAPED) != 0;
            replayStart(&replay);
            mode = PLAY;
            effectsStop();
            audioPlay(MUSIC_BRUCH1);
            audioClick(FALSE, FALSE);
        }
        else if (mode == RESULT)
        {
            if (pressed & BUTTON_A) break;
            continue;
        }
        else if ((pressed & BUTTON_C) && !practice)
        {
            if (expandedPlan(game, world, hz) > 0) break;
            effectsStop();
            audioPlay(MUSIC_HOTEL);
            initKiosk(game);
            held = padRead();
            repeat = 0;
            continue;
        }
        else if (pressed & BUTTON_A)
        {
            if (editAction() == NO_ACTION) continue;
            audioClick(!planRecord(&zoomPlan, editAction()), FALSE);
        }
        else if (buttons & BUTTON_DIR)
        {
            if (!(pressed & BUTTON_DIR) && repeat) { --repeat; continue; }
            repeat = (pressed & BUTTON_DIR) ? 10 : 3;
            u16 dir = buttons & BUTTON_UP ? GO_UP : buttons & BUTTON_DOWN ? GO_DOWN :
                      buttons & BUTTON_RIGHT ? GO_RIGHT : GO_LEFT;
            if (!planRecord(&zoomPlan, dir)) continue;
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
}

int playKiosk(GameState *game, Job *world)
{
    editKiosk(game, world);
    if (!toPolice(game)) return 0;
    int next = aftermath(game);
    streetStop();
    return next;
}
