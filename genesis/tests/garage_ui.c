// Drive original-priced garage visits in the 50 and 60 Hz menu loops.
#include "garage_ui.h"
#include "panel.h"
#include "password.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static char rows[10][41];
static unsigned held, waits, polls, timeouts, painted, quotes;
static const char *keys;
static const Campaign *current;

void streetIllustration(unsigned short picture) { (void)picture; assert(0); }

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short ink)
{
    assert(y < 10 && x + strlen(text) <= 40 && (ink == GOLD || ink == PAPER));
    while (*text)
    {
        assert(rows[y][x] == ' ');
        rows[y][x++] = *text++;
    }
}

void panelShow(void)
{
    assert(!waits);
    if (strstr(rows[9], "Anhalten"))
    {
        assert(strstr(rows[5], "Kosten (Pfund)") && strstr(rows[6], "Geld (Pfund)"));
        unsigned value = 0;
        assert(sscanf(rows[6] + 27, "%u", &value) == 1 && value == current->wallet.money);
        ++polls;
        if (*keys == '.')
        {
            ++keys;
            ++timeouts;
            waits = IS_PAL_SYSTEM ? 25 : 30;
        }
    }
    else if (strstr(rows[0], "Fiat") && strstr(rows[9], "A Weiter"))
    {
        assert(strstr(rows[4], "Blau"));
        ++painted;
        waits = IS_PAL_SYSTEM ? 150 : 180;
    }
    else if (strstr(rows[0], "Marc Smith"))
    {
        if (strstr(rows[3], "191 Pfund")) quotes |= 1;
        if (strstr(rows[2], "8 Pfund")) quotes |= 2;
        if (strstr(rows[1], "Jaguar")) quotes |= 4;
        if (strstr(rows[1], "Falls Sie")) quotes |= 8;
    }
    else if (strstr(rows[0], "Matt Stuvysunt") && strstr(rows[1], "Tja,")) quotes |= 16;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    if (waits) { --waits; return held = 0; }
    if (held) return held = 0;
    switch (*keys++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        default: assert(0);
    }
}

static void visit(Campaign *c, const char *script, unsigned cost, unsigned minutes, int selected)
{
    Campaign expected = *c;
    keys = script;
    current = c;
    held = polls = timeouts = 0;
    assert(garageVisit(c) == selected);
    assert(!*keys && !waits);
    assert(expected.wallet.money - cost == c->wallet.money);
    assert(expected.minute + minutes == c->minute);
    for (unsigned i = 0; i < polls; ++i) campaignAdvance(&expected, 3);
    if (minutes >= 137 + 9) campaignAdvance(&expected, 137);
    if (selected) campaignAdvance(&expected, 9);
    assert(c->rng == expected.rng && !memcmp(c->placements, expected.placements, sizeof c->placements));
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(c, code) && passwordDecode(code, &expected));
    assert(!memcmp(expected.cars, c->cars, sizeof c->cars));
}

int main(void)
{
    Campaign c;
    campaignInit(&c);
    c.wallet.money = 500;
    visit(&c, "A", 0, 0, 0);
    marketSet(&c.shop.owned, 15, 1);
    marketSet(&c.shop.stock, 15, 0);
    // Three increments of each part, a click to stop each, then blue.
    // Same starting funds and work as repair-paint-sell-rebuy in b6.tsv.
    visit(&c, "DA...BDA...BDA...BDAAADAB", 32, 182, 1);
    assert(polls == 12 && timeouts == 9 && painted == 1);
    CampaignCar *fiat = &c.cars[14];
    assert(fiat->state == 83 && fiat->motor == 83 && fiat->body == 73 &&
           fiat->tyres == 93 && fiat->color == 8);
    visit(&c, "AAABB", 6, 12, 1); // immediate stop
    visit(&c, "AADAB", 0, 9, 1); // decline overhaul
    visit(&c, "UUAAABB", 8, 146, 1); // cancel after paint payment
    assert(fiat->color == 8);
    c.wallet.money = 0;
    visit(&c, "DAAB", 0, 9, 1);
    marketSet(&c.shop.owned, 10, 1);
    marketSet(&c.shop.stock, 10, 0);
    visit(&c, "ABA", 0, 0, 0);
    visit(&c, "AAUUAAB", 0, 9, 1); // Jaguar
    assert(quotes == 31);
    printf("Garage %d Hz: selection, timed work, paint, interruptions and restore passed\n",
           IS_PAL_SYSTEM ? 50 : 60);
}
