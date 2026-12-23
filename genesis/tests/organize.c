// Host pad/panel harness for kiosk organization.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "campaign.h"
#include "london.h"
#include "market.h"
#include "organize.h"
#include "panel.h"
#include "travel.h"

static const char *script;
static char rows[10][41];
static unsigned short held, repeat, scene;
static int inspected, soldOut, broke, refused, result, soldCar, boughtCar;
static int axeOnly, hammerOnly, pair, reset, toolHint, warnings;
static int crowbarInfo, axeInfo;
static int toolPages, carPages;
extern unsigned short shownPortrait;

void travelScene(unsigned short location) { scene = location; }
void investigate(unsigned long buildingId)
{
    assert(buildingId == GAME_KIOSK);
    ++inspected;
}

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40);
    assert(color == GOLD || color == PAPER);
    while (*text)
    {
        unsigned char glyph = *text++;
        assert(glyph >= 32 && glyph < PANEL_FONT_COUNT + 32);
        assert(rows[y][x] == ' ');
        rows[y][x++] = glyph;
    }
}

void panelShow(void)
{
    if (strstr(rows[0], "FAHRER / ZWEIERTEAM"))
    {
        assert(strstr(rows[8], "Aufpassen"));
        assert(strstr(rows[8], strstr(rows[3], "> Justin White") ? " 0 " : " 240 "));
    }
    if (strstr(rows[0], "Mary Bolton"))
    {
        assert(scene == LONDON_TOOLS && shownPortrait == 136);
        if (strstr(rows[2], "Brecheisen")) ++crowbarInfo;
        if (strstr(rows[1], "Axt")) ++axeInfo;
    }
    if (strstr(rows[0], "Mary / Werkzeuge"))
    {
        assert(scene == LONDON_TOOLS);
        if (strstr(rows[2], "Batterie"))
            assert(strstr(rows[3], "$19") && !strstr(rows[1], "/")); // next offer on a £20 battery
        if (strstr(rows[1], "4/4")) assert(strstr(rows[6], "Holzkiste"));
        ++toolPages;
    }
    if (strstr(rows[0], "Marc / Autos"))
    {
        assert(scene == LONDON_PARKING && strstr(rows[2], "Fiat Topolino 1936"));
        if (!carPages) assert(strstr(rows[3], "$260"));
        else assert(strstr(rows[6], "Motor") && strstr(rows[6], "40"));
        ++carPages;
    }
    if (strstr(rows[0], "MARY / WERKZEUGE") || strstr(rows[0], "AUTOKAUF")) assert(strstr(rows[9], "S Info"));
    else assert(!strstr(rows[9], "S Info"));
    if (strstr(rows[7], "Ausverkauft")) ++soldOut;
    if (strstr(rows[7], "Nicht genug")) ++broke;
    if (strstr(rows[7], "Kein Interesse")) { assert(scene == LONDON_PARKER); ++refused; }
    if (strstr(rows[0], "ABRECHNUNG")) ++result;
    if (scene == LONDON_PARKING && strstr(rows[0], "$433")) ++soldCar;
    if (scene == LONDON_PARKING && strstr(rows[0], "$173")) ++boughtCar;
    if (strstr(rows[0], "KIOSK / ORGANISATION"))
    {
        if (strstr(rows[2], "Dir fehlen Werkzeuge"))
        {
            assert(strstr(rows[4], "Brecheisen oder Axt und Hammer"));
            assert(strstr(rows[9], "Start Trotzdem planen") && strstr(rows[9], "B Zur" UE "ck"));
            ++warnings;
        }
        if (strstr(rows[2], "Nur Axt")) ++axeOnly;
        if (strstr(rows[2], "Nur Hammer")) ++hammerOnly;
        if (strstr(rows[2], "Axt und Hammer")) ++pair;
        if (strstr(rows[0], "$1 ") && strstr(rows[9], "C Handel zur" UE "ck")) ++reset;
    }
    if (scene == LONDON_TOOLS && strstr(rows[8], "Brecheisen oder Axt und Hammer")) ++toolHint;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    // A held button across a scene change must not confirm again.
    if (repeat) { --repeat; return held; }
    if (held) return held = 0;
    repeat = 2;
    switch (*script++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'L': return held = PAD_LEFT;
        case 'R': return held = PAD_RIGHT;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'S': return held = PAD_START;
        default: fprintf(stderr, "Unexpected prompt: %s\n", rows[0]); assert(0); return 0;
    }
}

static Opening route;

static GameState prepareTrip(const char *keys, int commit, unsigned char trip)
{
    GameState game;
    gameNew(&game);
    route = (Opening){.rng = CAMPAIGN_INITIAL_RNG};
    game.opening = &route;
    assert(gameAdvance(&game, 77) && gamePub(&game, trip) && gameAccept(&game));
    assert(game.minute == 660 && game.money == gameTripMoney(trip) + 15u);
    assert(!gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    GameState original = game;
    script = keys;
    warnings = 0;
    held = PAD_A;
    repeat = 2;
    assert(organize(&game) == commit && !*script && gameValid(&game));
    if (!commit) assert(!memcmp(&game, &original, sizeof(game)) && route.rng == CAMPAIGN_INITIAL_RNG);
    else
    {
        assert(gameKioskTools(game.tools) || warnings);
        assert(game.driver != MARKET_MATT && marketPerson(game.driver)->ability[0]);
        assert(gameRelation(&game, GAME_JOINED_BY, game.driver));
        assert(!organize(&game));
    }
    return game;
}

static GameState prepare(const char *keys, int commit) { return prepareTrip(keys, commit, 0); }

int main(void)
{
    // Even two Start presses cannot bypass the driver or car choice.
    prepare("SB", 0);
    prepare("DAA" "SSB", 0);
    assert(!warnings);
    prepare("DDAA" "SSB", 0);
    assert(!warnings);
    prepare("AABSB", 0);
    prepare("AACABB", 0); // draft sale cancelled with the rest of the organization
    prepare("AABAASB", 0);
    prepare("AABAA" "ACCABB", 0); // sell the car then cancel the whole draft

    // Inspect; buy the crowbar; Justin White and the 1940 Fiat. SDL clock
    // and balance from tests/reference/pc_story.json, with a legal driver.
    GameState game = prepare("UUA" "AAB" "AA" "AA" "S", 1);
    assert(inspected == 1 && game.driver == 9840 && game.share == 53);
    assert(!warnings && gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(game.minute == 819 && game.money == 12);
    assert(route.balance == 12 && route.hired[0] == 9840 && !route.hired[1]);
    assert(route.visits[LONDON_TOOLS] == 1 && route.visits[LONDON_PUB] == 1 &&
           route.visits[LONDON_PARKING] == 1 && !route.visits[LONDON_TAXI]);
    settle(&game); // no escape yet
    assert(gameFinish(&game, 190, 215));
    GameState standalone = game;
    standalone.opening = NULL;
    script = "B";
    settle(&standalone);
    assert(!*script && standalone.loot == 190);
    assert(gameClear(&game, 62, 262)); // post-investigation share for Justin
    script = "UAB"; // Parker refuses money, leave the loot intact
    settle(&game);
    assert(refused && !*script && game.money == 12 && game.loot == 190);
    assert(!route.dealer && !route.rate);
    assert(game.opening->rng == CAMPAIGN_INITIAL_RNG);
    script = "DUAA"; // compare Pooly, return to Maloya: 168 gross, 104 for Matt
    settle(&game);
    assert(!*script && result == 1 && !game.loot && game.money == 116 && gameValid(&game));
    assert(game.opening->rng == 0x510c4619UL && game.opening->rate == 226);
    settle(&game);
    assert(route.dealer == LONDON_MALOYA && route.visits[route.dealer] == 1);
    assert(result == 1 && game.money == 116 && game.opening->rng == 0x510c4619UL);

    // Cancel crowbar info, finish axe info with Start, buy the axe. Switch
    // with C, sell with Start, then read the crowbar text to the end with A.
    game = prepare("ASB" "UUSSABA" "CSC" "DDDSALBAB" "AA" "AS" "S", 1);
    assert(crowbarInfo == 2 && axeInfo == 1 && toolPages == 4 && !soldOut);
    assert(gameRelation(&game, GAME_HAS, GAME_CROWBAR) && !gameRelation(&game, GAME_HAS, 9504));
    assert(game.money == 12 && game.minute == 819 + 18);
    assert(game.opening->rng == 0xe02e553eUL);

    // After buying the crowbar, inspect a battery and an unaffordable Fiat.
    // B returns to stock. Start still selects the gifted car in the owned list.
    game = prepare("AADSABB" "AA" "ACDDDSAB" "CCS" "S", 1);
    assert(toolPages == 5 && carPages == 2 && !broke);
    assert(game.minute == 819 && game.money == 12 && gameRelation(&game, GAME_HAS, GAME_FIAT));
    assert(game.opening->rng == CAMPAIGN_INITIAL_RNG);

    // Duplicate and unaffordable purchases; sell and rebuy the crowbar.
    game = prepare("AAADACACDDDAB" "ADA" "AA" "A", 1);
    assert(soldOut && broke && game.money == 12 && game.minute == 819 + 18);
    assert(game.driver == MARKET_MALOYA && game.share == 10);
    assert(gameFinish(&game, 190, 215));
    script = "DAA"; // Pooly: 143 gross, 14 for Matt
    settle(&game);
    assert(!*script && result == 2 && game.money == 26 && gameValid(&game));
    assert(game.opening->rng == 0x7bb98f3aUL && game.opening->rate == 193);
    assert(marketDealer(route.dealer)->person == MARKET_POOLY && route.visits[route.dealer] == 1);

    // Replace Justin with Maloya. Both job offers survive organization.
    game = prepare("AAB" "AA" "UADA" "AA" "S", 1);
    assert(game.driver == MARKET_MALOYA && route.hired[0] == 9840 && route.hired[1] == MARKET_MALOYA);
    assert(route.visits[LONDON_PUB] == 2);

    // Sell the gifted car and purchase the 1936 Fiat. Undo the trades from
    // the job menu, keeping the driver. Buy a pair of gloves as well.
    game = prepare("AACACDDDAB" "AUA" "ACCACCDDDACCA" "C" "AAUAB" "AA" "A", 1);
    assert(soldCar && boughtCar && game.driver == 9851);
    assert(game.money == 10 && game.minute == 828 && gameRelation(&game, GAME_HAS, 9506));
    assert(game.opening->rng == CAMPAIGN_INITIAL_RNG); // resetting also undoes the draft tool sale

    // With Justin and the Fiat, Start warns about an incomplete tool set.
    // B cancels the warning; a separate B discards the draft.
    prepare("DAA" "DDAA" "AUUABSBB", 0);
    assert(warnings == 1 && axeOnly);
    prepare("DAA" "DDAA" "AUUUABSBB", 0);
    assert(warnings == 1 && hammerOnly && toolHint);
    game = prepare("AUUAUAB" "AA" "AA" "S", 1);
    assert(!warnings && pair && !gameRelation(&game, GAME_HAS, GAME_CROWBAR));
    assert(game.driver == 9840 && game.share == 53 && game.money == 11 && game.minute == 828);

    // Only a new Start edge commits. A on Plan zeichnen also opens the
    // warning. A cancelled draft keeps the driver and Fiat for shopping.
    game = prepare("DAA" "DDAA" "SS", 1);
    assert(warnings == 1 && game.tools == marketInitial.owned.tools && game.driver == 9840);
    assert(game.minute == 810 && game.money == 18 && game.share == 53);
    game = prepare("DAA" "DDAA" "AUUUAB" "UAS", 1);
    assert(warnings == 1 && !gameKioskTools(game.tools) && gameRelation(&game, GAME_HAS, 9503));
    assert(game.minute == 819 && game.money == 16);
    game = prepare("DAA" "DDAA" "SASCSLSRSUSDSB" "AABS", 1);
    assert(warnings == 7 && game.money == 12 && game.minute == 819);
    assert(gameRelation(&game, GAME_HAS, GAME_CROWBAR));

    // Danner's gift leaves £28 after Briggs. Battery, gloves and axe leave
    // £1, too little for the hammer. C resets purchases and time, keeping Justin.
    int before = broke;
    game = prepareTrip("DAA" "ADAUUAUAUAB" "C" "AUUAUAB" "AA" "S", 1,
                       GAME_FREE_RIDE | GAME_BADGE | GAME_DANNER | GAME_GIFT | GAME_PAID_ROOM);
    assert(broke > before && reset && game.driver == 9840 && game.money == 21 && game.minute == 828);
    assert(!gameRelation(&game, GAME_HAS, 9518) && !gameRelation(&game, GAME_HAS, 9506));
    puts("Organization: kiosk tools, explicit override, trade reset, crew, clock and settlement passed");
    return 0;
}
