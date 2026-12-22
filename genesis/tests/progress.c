#include "progress.h"
#include "panel.h"
#include "storage.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Host link: progress storage campaign market narrative. All responses are
// provided to narrativePlay directly; no panel should be needed.
void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

static int opening(void *context, const NarrativeEvent *e)
{
    if (e->kind == NARRATIVE_CHOICE) return !strcmp(e->text->key, "HOTEL_MATT_2");
    campaignOpening(context, e);
    return 0;
}

static void reload(Campaign *c, unsigned short slot)
{
    assert(progressSave(slot, c));
    assert(progressPresent(slot));
    memset(c, 0xA5, sizeof(*c));
    assert(progressLoad(slot, c));
}

static void continueGame(Campaign *c)
{
    campaignInit(c);
    reload(c, 0);
    NarrativeFacts facts = {.money = c->wallet.money};
    assert(narrativePlay(NARRATIVE_ARRIVAL, &facts, opening, c));
    assert(narrativePlay(NARRATIVE_HOTEL, &facts, opening, c));
    assert(narrativePlay(NARRATIVE_MAMI, &facts, opening, c));
    assert(narrativePlay(NARRATIVE_BRIGGS, &facts, opening, c));
    reload(c, 1);
    assert(c->wallet.money == 18 && c->room == 2 && marketHas(&c->shop.owned, 15));
    assert(campaignBuilding(c, 509000UL)->strike == 5 && campaignTaxi(c, 68));

    static const uint32_t jobs[] = {
        509000UL,509006UL,509002UL,509104UL,509107UL,509008UL,509013UL,509017UL,509007UL
    };
    const PoliceReport report = {.escape = POLICE_ESCAPED, .minutes = 90};
    for (unsigned n = 0; n < 9; ++n)
    {
        uint32_t id = jobs[n];
        if (n && n != 4) assert(campaignInvestigate(c, id, 177, 19));
        if (n == 1) campaignRetain(c, CAMPAIGN_BONES, 1300);
        if (n == 3) campaignRetain(c, CAMPAIGN_DOCUMENT, 0);
        if (n == 8)
        {
            assert(campaignScene(c, 39321600UL, 3, 0) == 3); // agent pays for Jaguar
            assert(marketBuy(&c->shop, &c->wallet.money, 10, marketCar(10)->state) == MARKET_OK);
            campaignRetain(c, CAMPAIGN_CASE, 200000UL);
        }
        uint8_t location = campaignFinish(c, id, n == 8 ? 10 : 15, 9801, &report, 0);
        assert(location == (n == 2 ? 58 : 3));
        reload(c, 2); // before the interrupt: replaying a heist must not be possible
        uint32_t pending = campaignPending(c);
        assert(pending && campaignBuilding(c, id)->completed && !campaignBuilding(c, id)->has);
        assert(campaignScene(c, pending, location, 0) == (n == 3 ? 7 : location));
        reload(c, 2);
        assert(c->milestone == n + 1 && !campaignPending(c));
        assert(campaignScene(c, pending, location, 0) == LONDON_NONE);
        if (n == 1)
        {
            assert(campaignResident(c, 9842));
            marketContact(&c->contacts, 9842)->flags |= MARKET_KNOWS;
            assert(campaignHotel(c) == CAMPAIGN_SOLD_BONES);
        }
        if (n == 3)
        {
            assert(!campaignResident(c, 9842) && c->wallet.stolen == 2000);
            assert(campaignScene(c, 26738688UL, 7, 0) == 7);
            assert(campaignHotel(c) == CAMPAIGN_PALACE_PLANS);
        }
    }
    assert(c->suitcase && c->loot[CAMPAIGN_CASE - MARKET_LOOT] == 200000UL);
    assert(campaignScene(c, 44302336UL, 0, 0) == 0);
    assert(campaignScene(c, 40108032UL, 51, 0) == 1);
    assert(campaignScene(c, 41418752UL, 1, 0) == 63);
    campaignEnterSouth(c, 0, 0);
    for (unsigned i = 0; i < 10; ++i)
    {
        campaignSouth(c, 210);
        reload(c, 2);
    }
    assert(c->southMinutes == 2100 && campaignSouth(c, 180) == 8);
    reload(c, 2);
    assert(campaignForced(c)->building == CAMPAIGN_TOWER && c->share == 25);
    campaignRetain(c, CAMPAIGN_CROWN, 850000UL);
    assert(campaignFinal(c, CAMPAIGN_TOWER, 2, 0));
    reload(c, 2);
    assert(campaignForced(c)->building == CAMPAIGN_STARFORD && c->jewels);
    assert(campaignFinal(c, CAMPAIGN_STARFORD, 2, 1));
    reload(c, 2);
    assert(c->ending == CAMPAIGN_ALONE && !campaignForced(c));
}

static void rejected(Campaign *live)
{
    unsigned char before[sizeof(*live)];
    memcpy(before, live, sizeof(before));
    assert(!progressPresent(1) && !progressLoad(1, live));
    assert(!memcmp(before, live, sizeof(before)));
}

static void faults(Campaign *live)
{
    unsigned char data[877];
    const unsigned short size = storageRead(1, STORAGE_GAME, data, sizeof(data));
    assert(size == 876 && data[0] == 'C' && data[1] == 'A' && data[2] == 1);
    assert(data[60] == 0 && data[61] == 0 && data[62] == 0 && data[63] == 18); // BE wallet
    storageHostSRAM[STORAGE_GAME_CAPACITY + STORAGE_PLAN_CAPACITY + 63] ^= 1; // CRC mismatch
    rejected(live);
    // Rewrite through storageWrite to give malformed payloads valid CRCs.
    static const struct { unsigned short offset; unsigned char value; } invalid[] = {
        {0, 1}, {1, 'X'}, {2, 2}, {7, 6}, {11, 3}, {13, 101}, {14, 2}, {15, 1},
        {16, CAMPAIGN_LAST_JOB}, {17, 255}, {18, 2}, {23, 8}, {35, 4}, {43, 4},
        {44, 0x10}, {56, 8}, {74, 0xff}, {77, 0x80}, {504, 2}, {505, 1}
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i)
    {
        unsigned char *p = data + invalid[i].offset;
        unsigned char original = *p;
        *p = invalid[i].value;
        assert(storageWrite(1, STORAGE_GAME, data, size));
        rejected(live);
        *p = original;
    }
    data[size] = 0;
    assert(storageWrite(1, STORAGE_GAME, data, size + 1));
    rejected(live);
    assert(storageWrite(1, STORAGE_GAME, data, size - 1));
    rejected(live);
    for (unsigned schema = 1; schema <= 2; ++schema)
    {
        data[0] = schema;
        assert(storageWrite(1, STORAGE_GAME, data, schema == 1 ? 29 : 40));
        rejected(live);
    }
    assert(progressSave(1, live));
    Campaign bad = *live;
    bad.minute = 1440;
    assert(!progressSave(1, &bad) && progressPresent(1));
    storageHostWritesLeft = 32;
    assert(!progressSave(1, live));
    storageHostWritesLeft = -1;
    rejected(live);
    assert(progressLoad(0, live) && !live->burglaries && live->wallet.money == 3);
    assert(progressLoad(2, live) && live->ending == CAMPAIGN_ALONE);
}

int main(void)
{
    Campaign c;
    const unsigned char plan[] = {7, 9, 3};
    unsigned char copy[sizeof(plan)];
    assert(!progressPresent(0) && !progressLoad(0, &c));
    assert(!progressSave(0, 0) && !progressLoad(0, 0));
    assert(storageWrite(2, STORAGE_PLAN, plan, sizeof(plan)));
    continueGame(&c);
    assert(!progressPresent(3) && !progressSave(3, &c) && !progressLoad(3, &c));
    faults(&c);
    assert(storageRead(2, STORAGE_PLAN, copy, sizeof(copy)) == sizeof(plan));
    assert(!memcmp(plan, copy, sizeof(plan)));
    puts("CA1: nine jobs, Southampton, finale, slot isolation, corrupt saves and interrupted writes passed");
    return 0;
}
