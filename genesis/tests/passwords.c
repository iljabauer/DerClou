#include "panel.h"
#include "password_reject.h"
#include "residents.h"
#include <stdio.h>

void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

static unsigned roundTrip(const Campaign *c, Campaign *restored)
{
    char code[PASSWORD_MAX+1], again[PASSWORD_MAX+1];
    unsigned n = passwordEncode(c, code);
    assert(n && n == strlen(code) && n <= PASSWORD_MAX);
    memset(restored, 0xff, sizeof *restored);
    assert(passwordDecode(code, restored) && residentsValid(restored));
    assert(!memcmp(c->placements, restored->placements, sizeof c->placements));
    assert(!memcmp(c->residents, restored->residents, sizeof c->residents));
    assert(c->rng && c->rng == restored->rng);
    assert(passwordEncode(restored, again) == n && !strcmp(again, code));
    return n;
}

// Each old version in a row must lead to the same V3, even when V1 did
// not record the Briggs answer used to choose its compression defaults.
static void migrations(void)
{
    static const uint8_t initial[MARKET_PEOPLE-1] = {115,42,71,164,161,75,86,91,156,79,83,60};
    static const uint8_t late[MARKET_PEOPLE-1] = {172,85,81,115,42,71,164,161,75,86,91,156,60};
    FILE *f = fopen("genesis/tests/reference/passwords.tsv", "r");
    char line[3*PASSWORD_MAX+64], code[PASSWORD_MAX+1];
    assert(f && fgets(line, sizeof line, f));
    assert(!strncmp(line, "fixture\tV1\tV2\tV3", 16));
    unsigned v1 = 0, v2 = 0;
    while (fgets(line, sizeof line, f))
    {
        line[strcspn(line, "\r\n")] = 0;
        char *fields[4] = {line};
        for (unsigned i = 1; i < 4; ++i)
        {
            char *tab = strchr(fields[i-1], '\t');
            assert(tab);
            *tab = 0;
            fields[i] = tab + 1;
        }
        v1 += !!*fields[1];
        ++v2;
        for (unsigned i = *fields[1] ? 1 : 2; i <= 3; ++i)
        {
            Campaign c;
            assert(*fields[i] && passwordDecode(fields[i], &c) && residentsValid(&c));
            assert((unsigned)(strchr(passwordAlphabet, fields[i][0]) - passwordAlphabet) / 2 == i);
            assert(passwordEncode(&c, code) && !strcmp(code, fields[3]));
            assert(!memcmp(c.placements, c.milestone == 9 ? late : initial, sizeof c.placements));
            if (i == 1) assert(c.rng == CAMPAIGN_INITIAL_RNG);
            if (!strcmp(fields[0], "late")) assert(c.rng == 0x81234567UL && c.history.count[53] == 513);
            if (!strcmp(fields[0], "lookout")) assert(c.rng == 0x8c2);
        }
    }
    assert(feof(f) && v1 >= 8 && v2 >= 14);
    fclose(f);
    printf("V3: %u V1 and %u V2 migrations, exact reentry\n", v1, v2);
}

static void malformed(void)
{
    Campaign c, live;
    campaignInit(&c);
    campaignInit(&live);
    campaignAdvance(&live, 1000);
    char code[PASSWORD_MAX+1];
    // Swap only the first two relations. With a fresh campaign the V2
    // fields take 143 bits, then a change bit, six count bits and 12 bytes.
    unsigned a = c.placements[0], b = c.placements[1];
    assert(a == 115 && b == 42 && c.placements[11] && !c.placements[12]);
    c.placements[0] = b;
    c.placements[1] = a;
    assert(passwordEncode(&c, code) == 52);
    assert(!strcmp(code, "GACRDQ8P3AAAAAAAACD6APUAAAAACNFK3WRKFBKPMFZHCRLN8ANF"));
    reject(&live, code, 143, 1, 0); // unexpected whole symbols
    reject(&live, code, 144, 6, 58);
    reject(&live, code, 144, 6, 13); // truncated token
    reject(&live, code, 150, 8, 0);
    reject(&live, code, 150, 8, 215);
    reject(&live, code, 150, 8, a);
    reject(&live, code, 150, 8, 112); // same person as 115 in another place
    reject(&live, code, 150, 8, 1); // missing a required initial person
    reject(&live, code, 150, 16, (a << 8) | b); // redundant explicit defaults
    reject(&live, code, 238, 8, 0); // zero inside count, even in last position
    reject(&live, code, 246, 1, 1); // padding
    assert(passwordDecode(code, &live) && !memcmp(c.placements, live.placements, sizeof c.placements));
    c.placements[0] = 0;
    assert(!passwordEncode(&c, code)); // gap
    c.placements[0] = 255;
    assert(!passwordEncode(&c, code));
    c.placements[0] = a;
    assert(!passwordEncode(&c, code));
    c.placements[0] = b;
    c.placements[11] = 0;
    assert(!passwordEncode(&c, code)); // missing initial person
}

static void ordered(void)
{
    Campaign c, restored;
    campaignInit(&c);
    unsigned count = 0;
    for (unsigned id = MARKET_MATT+1; id < MARKET_MATT+MARKET_PEOPLE; ++id)
        for (unsigned loc = 0; loc < LONDON_COUNT; ++loc)
            if (residentsPlace(&c, id, loc))
            {
                roundTrip(&c, &restored);
                assert(residentsLocation(&restored, id) == loc);
                ++count;
            }
    assert(count == 214);
    for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
        assert(residentsPlace(&c, MARKET_MATT+i, LONDON_WALRUS));
    assert(residentsPlace(&c, MARKET_MATT+1, LONDON_WALRUS));
    unsigned n = roundTrip(&c, &restored);
    uint16_t ids[MARKET_PEOPLE-1];
    assert(residentsHere(&restored, LONDON_WALRUS, ids, MARKET_PEOPLE-1) == MARKET_PEOPLE-1);
    assert(ids[0] == MARKET_MATT+1);
    for (unsigned i = 1; i < MARKET_PEOPLE-1; ++i)
        assert(ids[i] == MARKET_MATT+MARKET_PEOPLE-i);
    for (unsigned i = 0; i < 512; ++i)
    {
        campaignAdvance(&c, i);
        campaignAdvance(&restored, i);
        assert(c.rng == restored.rng && !memcmp(c.placements, restored.placements, sizeof c.placements));
    }
    printf("V3: %u placements, full Talk order (%u characters), 512 advances\n", count, n);
}

static void dense(void)
{
    Campaign c, restored;
    assert(campaignCheckpoint(&c, 0x1ff, 0, CAMPAIGN_LAST_JOB, 1, 1));
    c.day = c.rng = UINT32_MAX;
    c.southStarted = 1;
    c.southMinutes = 2399;
    c.southEvents = 15;
    c.wallet = (MarketWallet){UINT32_MAX, UINT32_MAX, UINT32_MAX};
    c.shop.owned = c.shop.stock = (MarketInventory){(1UL << MARKET_TOOLS)-1, (1UL << MARKET_CARS)-1};
    c.taxi[0] ^= 1;
    for (unsigned i = 0; i < MARKET_LOOTS; ++i) c.loot[i] = UINT32_MAX-i;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i) c.history.count[i] = UINT16_MAX;
    for (unsigned i = 0; i < 28; ++i) c.buildings[i].strike = 254;
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        c.contacts.people[i] = (MarketContact){1531, 254, 31};
        c.residents[i/8] ^= 1u << (i%8);
        if (i) assert(residentsPlace(&c, MARKET_MATT+i, RESIDENT_NIRVANA));
    }
    unsigned n = roundTrip(&c, &restored);
    assert(n > 1600 && !memcmp(c.taxi, restored.taxi, sizeof c.taxi));
    printf("V3: dense synthetic checkpoint %u/%u characters\n", n, PASSWORD_MAX);
}

int main(void)
{
    migrations();
    malformed();
    ordered();
    dense();
    return 0;
}
