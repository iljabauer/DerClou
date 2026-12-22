#include "progress.h"
#include "storage.h"

// CA 1: clock, campaign flags, routes/residents, shop, wallet, contacts,
// retained loot, buildings and scene counts. IDs are implicit in the array
// order of campaign.h and TCSTORY.PC. Changing those tables requires migration.
enum {
    VERSION = 1, PREFIX = 3, BUILDINGS = 28,
    SIZE = PREFIX + 8 + 14 + 11 + 8 + 16 + 12 + 2 + 4 * MARKET_PEOPLE +
           4 * MARKET_LOOTS + 4 * BUILDINGS + 2 * NARRATIVE_SCENES
};
static unsigned char packed[SIZE];
static Campaign stage;
_Static_assert(SIZE == 876 && sizeof(packed) <= STORAGE_GAME_CAPACITY, "Campaign format changed");
_Static_assert(sizeof(packed) + sizeof(stage) <= 3072, "Campaign staging budget");
_Static_assert(sizeof(stage.buildings) / sizeof(stage.buildings[0]) == BUILDINGS &&
               sizeof(stage.taxi) == 11 && sizeof(stage.residents) == 8, "Campaign ID tables changed");

// One field list for both directions. No native struct images, unaligned
// accesses or assumptions about the width of int on the 68000.
static int transfer(int writing)
{
    unsigned char *p = packed + PREFIX;
#define BYTE(field) do { if (writing) *p++ = stage.field; else stage.field = *p++; } while (0)
#define HALF(field) do { \
    if (writing) { p[0] = stage.field >> 8; p[1] = stage.field; } \
    else stage.field = ((uint16_t)p[0] << 8) | p[1]; \
    p += 2; \
} while (0)
#define WORD(field) do { \
    if (writing) { \
        p[0] = stage.field >> 24; p[1] = stage.field >> 16; p[2] = stage.field >> 8; p[3] = stage.field; \
    } else stage.field = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; \
    p += 4; \
} while (0)
    WORD(day);
    HALF(minute);
    HALF(southMinutes);
    BYTE(room);
    BYTE(identityCard);
    BYTE(share);
    BYTE(burglaries);
    BYTE(milestone);
    BYTE(phase);
    BYTE(ending);
    BYTE(downingDocument);
    BYTE(present);
    BYTE(inLove);
    BYTE(suitcase);
    BYTE(jewels);
    BYTE(southEvents);
    BYTE(southStarted);
    for (unsigned i = 0; i < sizeof(stage.taxi); ++i) BYTE(taxi[i]);
    for (unsigned i = 0; i < sizeof(stage.residents); ++i) BYTE(residents[i]);
    WORD(shop.stock.tools);
    WORD(shop.stock.cars);
    WORD(shop.owned.tools);
    WORD(shop.owned.cars);
    WORD(wallet.money);
    WORD(wallet.stolen);
    WORD(wallet.myStolen);
    BYTE(contacts.jobOffers);
    BYTE(contacts.popularity);
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        HALF(contacts.people[i].capability);
        BYTE(contacts.people[i].known);
        BYTE(contacts.people[i].flags);
    }
    for (unsigned i = 0; i < MARKET_LOOTS; ++i) WORD(loot[i]);
    for (unsigned i = 0; i < BUILDINGS; ++i)
    {
        BYTE(buildings[i].exactlyness);
        BYTE(buildings[i].strike);
        BYTE(buildings[i].has);
        BYTE(buildings[i].completed);
    }
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i) HALF(history.count[i]);
#undef BYTE
#undef HALF
#undef WORD
    return p == packed + SIZE;
}

static int validRelations(const Campaign *c)
{
    if ((c->shop.stock.tools | c->shop.owned.tools) >> MARKET_TOOLS ||
        (c->shop.stock.cars | c->shop.owned.cars) >> MARKET_CARS ||
        c->residents[7] >> (MARKET_PEOPLE - 56) || c->taxi[10] >> (LONDON_COUNT - 80)) return 0;
    unsigned crew = 0;
    const CampaignCrew *forced = campaignForced(c);
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        const MarketContact *p = &c->contacts.people[i];
        if (!p->capability || p->capability > 1 + 6 * 255 ||
            (p->flags & ~(MARKET_JOB | MARKET_KNOWS | MARKET_FILE | MARKET_JOIN | MARKET_CREW))) return 0;
        if (p->flags & MARKET_CREW)
        {
            if (crew >= CREW_BURGLARS || (forced && forced->people[crew] != MARKET_MATT + i)) return 0;
            ++crew;
        }
    }
    if (!(c->contacts.people[0].flags & MARKET_CREW) || (forced && crew != CREW_BURGLARS)) return 0;
    unsigned completed = 0;
    for (unsigned i = 0; i < BUILDINGS; ++i)
    {
        const CampaignBuilding *b = &c->buildings[i];
        if (b->has > 1 || b->completed > 1) return 0;
        if (i == 18 || i == 19) continue; // Tower and Starford keep their has relations
        if (b->completed && b->has) return 0;
        completed += b->completed;
    }
    return completed == c->burglaries;
}

static int validHistory(const Campaign *c)
{
    static const uint32_t jobs[] = {
        NARRATIVE_FIRST_JOB, 25690112UL, 25952256UL, 26214400UL, 26476544UL,
        28573696UL, 28835840UL, 29097984UL, 29360128UL
    };
    if (c->burglaries > 9 || c->milestone > c->burglaries || c->burglaries > c->milestone + 1 ||
        (c->milestone == 9) != (c->phase != CAMPAIGN_LONDON)) return 0;
    // Fahndung is recorded once, then reset when its delayed interrupt runs.
    if (narrativeCount(&c->history, NARRATIVE_SEARCH) != c->burglaries - c->milestone) return 0;
    for (unsigned i = 0; i < 9; ++i)
        if (narrativeCount(&c->history, jobs[i]) != (i < c->milestone)) return 0;
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
        if (narrativeScenes[i].location == -1 && c->history.count[i] > narrativeScenes[i].limit) return 0;
    return 1;
}

static int valid(const Campaign *c)
{
    if (c->day < 712878UL || c->minute >= 1440 || c->room > 2 || !c->share || c->share > 100 ||
        c->wallet.myStolen > c->wallet.stolen || c->phase > CAMPAIGN_LAST_JOB ||
        c->ending > CAMPAIGN_WITH_SABIEN || c->identityCard > 1 || c->downingDocument > 1 ||
        c->present > 1 || c->inLove > 1 || c->suitcase > 1 || c->jewels > 1 || c->southStarted > 1) return 0;
    unsigned t = c->southMinutes;
    unsigned events = (t > 420) | ((t > 1020) << 1) | ((t > 1500) << 2) | ((t > 2100) << 3);
    if (t > 2399 || (t && (!c->southStarted || t < 180)) || c->southEvents != events ||
        (c->southStarted && c->phase < CAMPAIGN_SOUTH) || (t > 2100) != (c->phase >= CAMPAIGN_TOWER_JOB) ||
        c->buildings[18].has != (c->phase >= CAMPAIGN_TOWER_JOB) ||
        c->buildings[18].completed != (c->phase == CAMPAIGN_LAST_JOB) ||
        c->buildings[19].has != (c->phase == CAMPAIGN_LAST_JOB) ||
        c->buildings[19].completed != (c->ending == CAMPAIGN_ALONE || c->ending == CAMPAIGN_WITH_SABIEN)) return 0;
    return validHistory(c) && validRelations(c);
}

int progressPresent(unsigned short slot)
{
    return storageRead(slot, STORAGE_GAME, packed, SIZE) == SIZE &&
           packed[0] == 'C' && packed[1] == 'A' && packed[2] == VERSION && transfer(0) && valid(&stage);
}

const Campaign *progressPreview(unsigned short slot)
{
    return progressPresent(slot) ? &stage : 0;
}

int progressLoad(unsigned short slot, Campaign *campaign)
{
    if (!campaign || !progressPresent(slot)) return 0;
    *campaign = stage;
    return 1;
}

int progressSave(unsigned short slot, const Campaign *campaign)
{
    if (!campaign || !valid(campaign)) return 0;
    stage = *campaign;
    packed[0] = 'C';
    packed[1] = 'A';
    packed[2] = VERSION;
    return transfer(1) && storageWrite(slot, STORAGE_GAME, packed, SIZE);
}
