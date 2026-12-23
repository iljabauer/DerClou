#include "organize.h"
#include "campaign.h"
#include "panel.h"
#include "random_game.h"
#include "travel.h"

// The temporary kiosk settlement screen remains until ordinary dealer
// visits take over. All preparation uses the London agency and shops.
static unsigned short input(const char *footer)
{
    unsigned short held = padRead();
    if (footer) panelMenu(MENU_NORMAL, footer);
    for (;;)
    {
        unsigned short buttons = nextFrame();
        unsigned short pressed = buttons & ~held;
        held = buttons;
        if (pressed & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_A | PAD_B | PAD_C | PAD_START)) return pressed;
    }
}

static int move(int index, int count, unsigned short key)
{
    if (count && (key & PAD_UP)) return index ? index - 1 : count - 1;
    if (count && (key & PAD_DOWN)) return index + 1 == count ? 0 : index + 1;
    return index;
}

// Right-align the number through column end, including any currency/percent sign.
static void number(unsigned end, unsigned row, uint32_t value, char unit, unsigned color)
{
    char text[12];
    unsigned i = sizeof(text) - 1;
    text[i] = 0;
    if (unit == '%') text[--i] = unit;
    do
    {
        text[--i] = '0' + value % 10;
        value /= 10;
    } while (value);
    if (unit == '$') text[--i] = unit;
    label(end + 1 - (sizeof(text) - 1 - i), row, text + i, color);
}

static void heading(const char *text, uint32_t money)
{
    panelClear();
    label(1, 0, text, GOLD);
    number(38, 0, money, '$', PAPER);
}

static unsigned option(int row, int selected, const char *name)
{
    unsigned color = selected ? GOLD : PAPER;
    if (selected) label(1, row, ">", GOLD);
    label(3, row, name, color);
    return color;
}

void settle(GameState *game)
{
    if (!(game->events & GAME_ESCAPED) || (game->events & GAME_SETTLED) || !game->loot || !game->share) return;
    MarketContacts contacts;
    if (game->opening && game->opening->live) contacts = game->opening->live->contacts;
    else marketInitContacts(&contacts);
    uint32_t cash = game->loot;
    int cursor = 0;
    for (;;)
    {
        const MarketDealer *dealer = &marketDealers[cursor];
        travelScene(dealer->location);
        // Comparing dealers is free here. Commit the selected quote once.
        uint8_t type = marketLoot(GAME_CASH)->type;
        uint32_t rng = game->opening && game->opening->rng ? game->opening->rng : CAMPAIGN_INITIAL_RNG;
        MarketQuote quote = marketQuote(&contacts, dealer->location, type,
                                        gameDraw(&rng, dealer->base[type] / 4 + 1));
        uint32_t offer = marketLootOffer(cash, quote.rate);
        heading("HEHLER / BEUTE", game->money);
        for (int i = 0; i < MARKET_DEALERS; ++i)
            option(2 + i, cursor == i, marketPerson(marketDealers[i].person)->name);
        label(3, 5, "Bargeld", PAPER);
        number(36, 5, cash, '$', PAPER);
        if (offer)
        {
            label(3, 6, "Angebot", PAPER);
            number(36, 6, offer, '$', PAPER);
            label(3, 7, "Matts Anteil", GOLD);
            number(22, 7, game->share, '%', GOLD);
            number(36, 7, marketPayout(offer, game->share), '$', GOLD);
        }
        else label(3, 7, "Kein Interesse an Bargeld.", PAPER);
        unsigned key = input("A Verkaufen  B Zur" UE "ck");
        if (key & PAD_B) return;
        if (!offer || !(key & (PAD_A | PAD_START)))
        {
            cursor = move(cursor, MARKET_DEALERS, key);
            continue;
        }
        MarketWallet wallet = {.money = game->money};
        if (!marketSellLoot(&contacts, &wallet, quote, GAME_CASH, &cash, game->share) ||
            !gameSettle(game, wallet.money)) return;
        if (game->opening)
        {
            game->opening->rng = rng;
            game->opening->dealer = quote.location;
            game->opening->rate = quote.rate;
            openingVisit(game->opening, quote.location);
        }
        heading("KIOSK / ABRECHNUNG", game->money);
        label(3, 2, marketPerson(dealer->person)->name, GOLD);
        label(3, 4, "Verkaufserl" OE "s", PAPER);
        number(36, 4, wallet.stolen, '$', PAPER);
        label(3, 5, game->replay.count > 2 ? "Komplizen" : "Fahrer", PAPER);
        number(36, 5, wallet.stolen - wallet.myStolen, '$', PAPER);
        label(3, 6, "Matts Gewinn", GOLD);
        number(36, 6, wallet.myStolen, '$', GOLD);
        panelMenu(MENU_NORMAL, "A Weiter");
        while (!(input(0) & (PAD_A | PAD_B | PAD_START))) {}
        return;
    }
}
