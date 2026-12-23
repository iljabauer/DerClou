// Host panel driver. A advances each non-interactive dialogue page; scripts
// supply just the menu actions. First A is still held from the station menu.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "london.h"
#include "campaign.h"
#include "opening.h"
#include "panel.h"
#include "travel.h"

static const char *script;
static char rows[10][41], keys[128];
static unsigned short held, heldFrames, count;
static int closed, ticket, loan, fortune, pub;
static unsigned short picture;

void travelScene(unsigned short location)
{
    assert(londonLocation(location)->picture);
    if (location == LONDON_PUB) ++pub;
}

void panelClear(void)
{
    picture = 0;
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
}

void panelPortrait(unsigned short id, unsigned short hints)
{
    assert(hints == (strstr(rows[9], "Antworten") ? HINT_REPLY :
                     strstr(rows[9], "Fahren") ? HINT_TAXI : HINT_SPEAK));
    picture = id;
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    for (; *text; ++text)
    {
        assert((unsigned char)*text >= 32 && (unsigned char)*text < 32 + PANEL_FONT_COUNT);
        rows[y][x++] = *text;
    }
}

void panelShow(void)
{
    if (strstr(rows[0], "Ben Riggley")) assert(picture == 70);
    else if (strstr(rows[0], "Dan Stanford")) assert(picture == 63);
    else if (strstr(rows[0], "John Gludo")) assert(picture == 83);
    else if (strstr(rows[0], "Jim Danner")) assert(picture == 129);
    else if (strstr(rows[2], "Home Sweet Home") || strstr(rows[2], "rde man nun")) assert(picture == 125);
    else if (strstr(rows[2], "Hallo Mami.") || strstr(rows[9], "Antworten")) assert(picture == 7);
    else if (strstr(rows[9], "A Gehen")) assert(!picture);
    if (strstr(rows[2], "Es ist geschlossen!")) ++closed;
    if (strstr(rows[2], "Ueberraschung!!!")) ++ticket;
    if (strstr(rows[0], "$13")) ++loan;
    if (strstr(rows[0], "$23")) ++fortune;
}

unsigned short padRead(void) { return held; }

unsigned short nextFrame(void)
{
    if (heldFrames)
    {
        --heldFrames;
        return held;
    }
    if (held) return held = 0;
    char key = strstr(rows[9], "A Weiter") ? 'A' : *script++;
    assert(key && count < sizeof(keys) - 1);
    keys[count++] = key;
    keys[count] = 0;
    heldFrames = 2;
    switch (key)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'S': return held = PAD_START;
        default: assert(0); return 0;
    }
}

static int drive(GameState *game, const char *actions)
{
    script = actions;
    count = closed = ticket = loan = fortune = pub = 0;
    held = PAD_A;
    heldFrames = 2;
    int result = travel(game);
    assert(!*script);
    return result;
}

static void run(const char *actions, int expected, const Opening *history)
{
    GameState game;
    gameNew(&game);
    GameU32 start = game.day;
    Opening actual;
    memset(&actual, 0xa5, sizeof(actual));
    if (history) game.opening = &actual;
    int result = drive(&game, actions);
    assert(result == (expected != 0));
    assert(gameValid(&game));
    if (result)
    {
        printf("Briggs at %02d:%02d: %s\n", game.minute / 60, game.minute % 60, keys);
        assert(game.location == LONDON_PUB && gameRelation(&game, GAME_KNOWS, GAME_BRIGGS));
        assert(game.minute == expected % 1440 && game.day == start + expected / 1440);
        assert(!!(game.trip & GAME_FREE_RIDE) == !!ticket);
        assert(!!(game.trip & GAME_GIFT) == !!fortune);
        assert(game.money == (fortune ? 13u : 3u));
        assert(gameAccept(&game) && gameValid(&game));
        assert(game.money == (fortune ? 28u : 18u));
        assert(game.minute == (expected + 33) % 1440); // don't pay station twice
        assert((game.events & GAME_ADVENTURE) && !gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    }
    else
    {
        assert(game.location == LONDON_STATION && game.events == GAME_ARRIVED);
        assert(game.day == start && game.minute == 550 && !game.trip && game.money == 3);
    }
    assert(game.opening == (history ? &actual : NULL));
    if (history) assert(!memcmp(&actual, history, sizeof(actual)));
}

int main(void)
{
    // Headless SDL PlayStory traces. Both start at 09:10 after ST_30_OLD.
    // Holland -> hotel -> Goldberg -> room -> Holland -> Fat Man's.
    Opening goldberg = {
        .visits = {[LONDON_STATION] = 1, [LONDON_HOLLAND] = 2, [LONDON_ROOM] = 1},
        .receptions = 1, .hotel = 1, .name = 2, .rng = CAMPAIGN_INITIAL_RNG
    };
    run("AAADA" "AUUA", 627, &goldberg);
    assert(!pub && !ticket);
    run("AAADA" "AUUA", 627, NULL); // Optional history.
    // Refused -> taxi/Watling -> police loan -> taxi/Holland -> paid room.
    Opening police = {
        .visits = {[LONDON_STATION] = 1, [LONDON_HOLLAND] = 4, [LONDON_ROOM] = 1,
                   [LONDON_TAXI] = 2, [LONDON_WATLING] = 2},
        .receptions = 2, .hotel = 2, .gludo = 1, .rng = CAMPAIGN_INITIAL_RNG
    };
    run("AADA" "DA" "DA" "DDDA" "A" "DA" "DDA" "A" "AUUA", 746, &police);
    assert(ticket == 1 && loan && !fortune);

    // Entering the pub before ST_31 just gives the normal exit to Holland.
    Opening detour = goldberg;
    ++detour.visits[LONDON_HOLLAND];
    ++detour.visits[LONDON_PUB];
    run("AUUA" "A" "AADA" "AUUA", 627 + 8 + 15, &detour);
    assert(pub == 1);
    // Cancel a cab, then take another one. One free-ticket event, two fares in time.
    detour = goldberg;
    ++detour.visits[LONDON_STATION];
    detour.visits[LONDON_TAXI] = 2;
    run("DA" "B" "DA" "DA" "AADA" "AUUA", 627 + 50 + 20, &detour);
    assert(ticket == 1);
    // Wait until after closing; dealer entry rejected. Cross midnight on foot.
    run("CCCCCCCCCCCCCCC" "S" "DDA" "UUAADA" "AUUA", 627 + 15 * 60, &goldberg);
    assert(closed == 1);
    // Wrong name, another refusal, then ordinary visits after the interruptions.
    detour = police;
    detour.hotel = 1;
    detour.name = 5;
    ++detour.receptions;
    ++detour.visits[LONDON_HOLLAND];
    ++detour.visits[LONDON_WATLING];
    ++detour.visits[LONDON_POLICE];
    ++detour.visits[LONDON_ROOM];
    ++detour.visits[LONDON_HOTEL];
    run("AAAUA" "A" "DA" "DA" "DDDA" "A" "DDDA" "A" "DA" "DDA" "A" "DAA" "AUUA",
        746 + 18 + 13 + 13, &detour);
    // No police loan -> Jim Danner at Cars & Vans -> hotel. B rolls back.
    Opening unchanged;
    memset(&unchanged, 0xa5, sizeof(unchanged));
    run("AADA" "DA" "DA" "DDDA" "UA" "DA" "UA" "A" "DA" "UUA" "A" "B", 0, &unchanged);
    assert(fortune && ticket == 1);
    detour = police;
    ++detour.visits[LONDON_TAXI];
    ++detour.visits[LONDON_CARS];
    detour.gludo = 4;
    detour.danner = 1;
    run("AADA" "DA" "DA" "DDDA" "UA" "DA" "UA" "A" "DA" "UUA" "A" "AUUA", 746 + 36 + 5 + 20, &detour);
    assert(fortune && ticket == 1);
    // Different replies, identical stops, timing and cash.
    detour.hotel = 5;
    detour.gludo = 2;
    detour.danner = 3;
    run("AAUA" "DA" "DA" "DDDA" "DA" "DA" "UA" "UA" "DA" "UUA" "A" "AUUA", 746 + 36 + 5 + 20, &detour);
    // Same stops with a loan: no Danner question.
    detour.hotel = 2;
    detour.gludo = 1;
    detour.danner = 0;
    run("AADA" "DA" "DA" "DDDA" "A" "DA" "UA" "DA" "UUA" "A" "AUUA", 746 + 36 + 5 + 20, &detour);
    run("B", 0, &unchanged);
    run("AAAB", 0, &unchanged);

    // Clock overflow on the last walk must discard the whole trip.
    GameState game;
    gameNew(&game);
    game.day = ~(GameU32)0;
    game.minute = 1440 - (627 - 550);
    game.opening = &police;
    Opening before = police;
    assert(!drive(&game, "AAADA" "AUUA"));
    assert(game.day == ~(GameU32)0 && game.minute == 1440 - (627 - 550));
    assert(game.opening == &police && !memcmp(&police, &before, sizeof(before)));
    puts("Travel: controller, dialogue, time and state checks passed");
    return 0;
}
