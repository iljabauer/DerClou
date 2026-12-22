// Host panel and three-button driver. Use the real password and ROM tables.
#include "information.h"
#include "panel.h"
#include "password.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static char rows[10][41];
static const char *keys;
static unsigned short held;
static unsigned frames;

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    // panelMenu reads columns 1..38. Catch overlap, including long names
    // and the largest possible right-aligned currency amounts.
    assert(x && x + strlen(text) <= 39 && y < 10 && (color == PAPER || color == GOLD));
    while (*text)
    {
        assert(rows[y][x] == ' ' && (unsigned char)*text >= 32 && (unsigned char)*text <= 129);
        rows[y][x++] = *text++;
    }
}

enum { MAX_SCREENS = 64 };
static char screens[MAX_SCREENS][10][41];
static unsigned shown;

void panelShow(void)
{
    assert(shown < MAX_SCREENS && strstr(rows[9], "B Zur" UE "ck"));
    memcpy(screens[shown++], rows, sizeof rows);
}

unsigned short padRead(void) { return held; }

unsigned short nextFrame(void)
{
    // Hold each button into the next panel, then release before a new edge.
    assert(++frames < 500);
    if (held && frames % 3 == 2) return held;
    if (held) return held = 0;
    switch (*keys++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'L': return held = PAD_LEFT;
        case 'R': return held = PAD_RIGHT;
        case 'A': return held = PAD_A;
        case 'S': return held = PAD_START;
        case 'B': return held = PAD_B;
        default: fprintf(stderr, "Unexpected prompt: %s\n", rows[0]); assert(0); return 0;
    }
}

static void play(const Campaign *c, const char *script)
{
    Campaign saved;
    memcpy(&saved, c, sizeof saved);
    held = frames = shown = 0;
    keys = script;
    information(c);
    assert(!*keys && !memcmp(&saved, c, sizeof saved));
}

static void expect(unsigned screen, unsigned row, const char *text)
{
    assert(screen < shown && row < 10);
    if (!strstr(screens[screen][row], text))
    {
        fprintf(stderr, "Screen %u row %u: expected '%s' in '%s'\n",
                screen, row, text, screens[screen][row]);
        assert(0);
    }
}

static void checkpoint(void)
{
    Campaign c;
    assert(passwordDecode("CJAE8BG56EBH2ASFEZAAKT", &c));
    play(&c, "ASRBB");
    expect(0, 0, "Information");
    expect(0, 2, "> Allgemeines");
    expect(1, 2, "Matt Stuvysunt");
    expect(1, 3, "$129");
    expect(1, 4, "$190");
    expect(1, 5, "$117");
    expect(1, 6, "62%");
    expect(1, 7, "Einbr" UE "che");
    expect(1, 7, "1");
    expect(2, 7, "240");
    expect(2, 8, "60");
    expect(3, 3, "Schl" OE "sser");
    expect(3, 3, "40");
    play(&c, "DAARBBB");
    expect(1, 3, "> Eigene Autos");
    expect(2, 2, "> Fiat Topolino 1940");
    expect(3, 3, "$530");
    expect(3, 6, "2");
    expect(4, 3, "80");
    expect(5, 2, "> Fiat Topolino 1940");
    play(&c, "DDAABUUARBBB");
    expect(3, 2, "> Herbert Briggs");
    expect(4, 4, "Mehr weiss ich noch nicht.");
    assert(!strstr(screens[4][1], "/") && !strstr(screens[4][7], "Sympathie"));
    expect(7, 7, "> Justin White");
    expect(8, 2, "Justin White");
    expect(8, 7, "24");
    expect(9, 3, "Autos");
    expect(9, 3, "110");
    expect(10, 7, "> Justin White");
    play(&c, "DDDADALRASABBB");
    expect(4, 2, "> Hand");
    expect(5, 3, "> Brecheisen");
    expect(6, 1, "< 1/4 >");
    expect(6, 3, "$6");
    expect(6, 4, "35");
    expect(6, 5, "67");
    expect(7, 1, "< 4/4 >");
    expect(7, 6, "Holzkiste");
    expect(8, 1, "< 1/4 >");
    expect(9, 4, "Gruft");
    expect(9, 4, "01:00");
    expect(9, 6, "Holzt" UE "r");
    expect(9, 6, "00:15");
    expect(9, 7, "Kasse");
    expect(9, 7, "00:10");
    expect(10, 4, "Schreibtisch");
    expect(10, 8, "Kr" OE "hnungsstuhl");
    expect(11, 4, "Kiste");
    expect(11, 5, "grosser Koffer");
    expect(11, 6, "00:11");
    expect(12, 3, "> Brecheisen");
    // A taxi stop (Tante Emma) and an old target (kiosk) do not imply has.
    play(&c, "UUADUBB");
    expect(3, 0, "Geb" AE "ude");
    expect(3, 4, "Habe ich noch nicht.");
    assert(campaignInvestigate(&c, 509001, 128, 5));
    play(&c, "UUAARBBB");
    expect(3, 2, "> Tante Emma Laden");
    expect(4, 3, "128");
    expect(4, 4, "Auff" AE "lligkeit");
    expect(4, 4, "5");
    expect(4, 5, "700");
    expect(5, 3, "Wachen");
    expect(5, 3, "0");
    expect(5, 4, "30");
    expect(5, 7, "120");
    play(&c, "UARBB");
    expect(2, 8, "$0");
    expect(3, 8, "$0");
}

static void tools(void)
{
    Campaign c;
    campaignInit(&c);
    // Show each tool alone, even without the equipment or ability it needs.
    unsigned equipment = 0, skills = 0, uses = 0;
    for (unsigned id = MARKET_TOOL; id < MARKET_TOOL + MARKET_TOOLS; ++id)
    {
        c.shop.owned = (MarketInventory){0};
        marketSet(&c.shop.owned, id, 1);
        const MarketTool *tool = marketTool(id);
        unsigned pages = (tool->useCount + 4) / 5;
        char script[17] = "DDDAAA";
        assert(pages <= 8);
        memset(script + 6, 'A', pages);
        strcpy(script + 6 + pages, "BB");
        play(&c, script);
        expect(5, 2, tool->name);
        expect(6 + pages, 2, "> ");
        if (!pages) assert(!strstr(screens[5][1], "/"));
        unsigned row = 6;
        for (unsigned i = 0; i < 2 && tool->required[i]; ++i)
        {
            expect(5, row, i ? "oder" : "Ben" OE "tigt");
            expect(5, row++, marketTool(tool->required[i])->name);
            ++equipment;
        }
        if (tool->ability)
        {
            expect(5, row, "Erfordert Wissen " UE "ber");
            expect(5, row, tool->ability);
            ++skills;
        }
        for (unsigned i = 0; i < tool->useCount; ++i)
        {
            unsigned screen = 6 + i / 5;
            expect(screen, 2, tool->name);
            expect(screen, 3, "Anzuwenden auf");
            expect(screen, 4 + i % 5, tool->uses[i].name);
            ++uses;
        }
        if (id == 9520)
        {
            expect(5, 6, "Batterie");
            expect(5, 7, "Stromgenerator");
            expect(5, 8, "Elektronik  20");
            expect(6, 4, "Alarmanlage X3");
            expect(6, 4, "00:37");
            expect(6, 5, "Alarmanlage Z3");
            expect(6, 5, "01:14");
        }
        if (id == 9515)
        {
            expect(5, 6, "Schutzanzug");
            expect(5, 7, "Safes");
            expect(5, 7, "90");
            expect(6, 6, "Tresorraum");
            expect(6, 6, "22:30");
        }
    }
    assert(equipment == 7 && skills == 14 && uses == 56);
}

static void inventory(void)
{
    Campaign c;
    campaignInit(&c);
    c.contacts.people[1].flags = MARKET_FILE; // a file alone does not grant knows
    play(&c, "DDABB");
    expect(3, 4, "Habe ich noch nicht.");
    play(&c, "DABB");
    expect(2, 4, "Habe ich noch nicht.");
    c.shop.owned = (MarketInventory){0};
    play(&c, "DDDABB");
    expect(4, 4, "Habe ich noch nicht.");

    c.wallet.money = c.wallet.stolen = c.wallet.myStolen = UINT32_MAX;
    play(&c, "ABB");
    expect(1, 5, "$4294967295");
    campaignRetain(&c, CAMPAIGN_CROWN, 850000);
    campaignRetain(&c, 9634, 320);
    campaignRetain(&c, 9625, 100);
    play(&c, "UALRBB");
    expect(2, 5, "Juwelen");
    expect(2, 5, "$850320");
    expect(3, 4, "Historische Kunstobjekte");
    expect(3, 4, "$100");
    expect(3, 8, "$850420");
    c.loot[9625 - MARKET_LOOT] = UINT32_MAX - 850320;
    play(&c, "UARBB");
    expect(3, 8, "$4294967295");

    // The ninth page has a single entry. Test wrap in both directions
    // and a return from details without losing the selection.
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        c.contacts.people[i].flags = MARKET_KNOWS | MARKET_FILE;
    play(&c, "DDALRUALBBB");
    expect(3, 1, "< 1/9 >");
    expect(3, 2, "> Paul O Conner");
    expect(4, 1, "< 9/9 >");
    expect(4, 2, "> Pere Ubu");
    expect(5, 1, "< 1/9 >");
    expect(6, 2, "> Pere Ubu");
    expect(7, 2, "Pere Ubu");
    expect(8, 3, "Keine besonderen F" AE "higkeiten.");
    expect(9, 2, "> Pere Ubu");
    c.shop.owned = (MarketInventory){UINT32_MAX, UINT32_MAX};
    play(&c, "DALDDABBB");
    expect(5, 4, "> Bentley Continental Typ R 1952");
    expect(6, 2, "Bentley Continental Typ R 1952");
    play(&c, "DDDAUABBB");
    expect(5, 1, "< 4/4 >");
    expect(6, 2, "Stechkarte");
    for (unsigned i = 0; i < buildingCount(); ++i) c.buildings[i].has = 1;
    assert(strlen(londonName(43)) > 40);
    play(&c, "UUARRDDABBB");
    expect(7, 4, "> Victoria & Albert Museum");
    expect(8, 2, "Victoria & Albert Museum");
    assert(!strchr(screens[8][2], ','));
}

static void tower(void)
{
    Campaign c;
    assert(campaignCheckpoint(&c, 511, 0, CAMPAIGN_TOWER_JOB, 0, 1));
    marketSet(&c.shop.owned, campaignForced(&c)->car, 1);
    assert(campaignInvestigate(&c, CAMPAIGN_TOWER, 255, 10));
    play(&c, "UUAARBBB");
    expect(4, 2, "Tower of London");
    expect(4, 3, "255");
    expect(4, 4, "10");
    expect(5, 3, "2");
    expect(5, 4, "230");
    expect(5, 5, "120");
    expect(5, 6, "250");
    play(&c, "ALBB");
    expect(2, 3, "210");
    expect(2, 5, "251");
    play(&c, "DAARBBB");
    expect(3, 2, "Cadillac Club 1952");
    expect(4, 3, "255");
    expect(4, 4, "180");
}

int main(void)
{
    checkpoint();
    tools();
    inventory();
    tower();
    puts("Campaign information: categories, access, paging, counters and panel bounds passed.");
    return 0;
}
