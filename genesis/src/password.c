#include "password.h"
#include "residents.h"

// All versions use Profidisk table order and scripted compression defaults.
// Changing either requires a new version. V3 adds ordered person/location
// relations to V2's exact visits, confirmed answers and gameplay RNG. V4
// adds changed vehicles. V5 appends skills, V6 police memory. V7 changes
// the contact index encoding and appends the order of new acquaintances.
// Skip I, O, 0 and 1. Two symbols carry a CRC-10 over the padded payload.
const char passwordAlphabet[33] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
enum { VERSION = 7, V1_MAX = 1040, V2_MAX = 1600, V3_MAX = 1680, V4_MAX = 1960 };
enum { FIRST_DAY = 712878, TOWER = 18, STARFORD = 19 };
static Campaign stage;

// Fixed upper bound: header + completed mask 41, four wide amounts,
// minute and stolen flag 148, share/offers/popularity and story flags 42,
// four inventory masks 122 and three list terminators. Keep the historical
// ten spare bits in the V3 estimate. Mask widths are all at least 5 * 5.
// V2 adds RNG, answers, room, optional taxi mask and a history selector.
// A dense history takes at most 1 presence + 3 prefix + 16 bits per scene.
_Static_assert(NARRATIVE_SCENES <= 256, "history index");
_Static_assert(MARKET_TOOLS == 28 && MARKET_CARS == 27 && MARKET_DEALERS == 3, "V3 fields");
_Static_assert(sizeof stage.placements < 64, "placement count");
enum { V3_BITS = 366 + 32 + 27 + 2 + 1 + LONDON_COUNT + 1 + 20 * NARRATIVE_SCENES +
                 41 * MARKET_LOOTS + 23 * 28 + 35 * MARKET_PEOPLE +
                 1 + 6 + 8 * sizeof stage.placements };
_Static_assert(5 * (V3_MAX - 2) >= V3_BITS, "V3 password buffer");
_Static_assert(MARKET_CARS <= 32, "car index");
enum { V4_BITS = V3_BITS + 42 * MARKET_CARS + 1,
       V5_BITS = V4_BITS + 5 + MARKET_PEOPLE + 8 * CAMPAIGN_SKILLS };
_Static_assert(5 * (V4_MAX - 2) >= V4_BITS, "V4 password buffer");
_Static_assert(MARKET_PEOPLE <= 64 && 1 + 3 * 9 < 32, "V5 participant encoding");

// Compression defaults from the Justin/Maloya tutorial route (driver.json).
// Using a fixed reference saves ~20 characters even many jobs later. The
// actual driver, dealer, earnings and all subsequent changes override it.
static void tutorialDefaults(void)
{
    MarketContacts *people = &stage.contacts;
    people->people[0] = (MarketContact){186, 240, MARKET_JOIN | MARKET_CREW};
    *marketContact(people, 9840) = (MarketContact){122, 24, MARKET_JOB | MARKET_KNOWS | MARKET_FILE};
    marketContact(people, 9821)->flags |= MARKET_KNOWS;
    marketContact(people, 9822)->flags |= MARKET_KNOWS;
    marketContact(people, MARKET_POOLY)->flags |= MARKET_KNOWS;
    marketContact(people, MARKET_MALOYA)->flags |= MARKET_KNOWS;
    marketContact(people, MARKET_MALOYA)->known = 31;
    marketContact(people, MARKET_POOLY)->known = 29;
    marketContact(people, MARKET_PARKER)->known = 59;
    stage.wallet.stolen = 190;
    stage.wallet.myStolen = 117;
}

typedef struct {
    char *out;
    const char *in;
    unsigned bit, limit;
    int error;
} Bits;

static unsigned symbol(char ch)
{
    unsigned i = 0;
    while (i < 32 && passwordAlphabet[i] != ch) ++i;
    return i;
}

static unsigned checksum(const char *s, unsigned n)
{
    unsigned crc = 1023;
    for (unsigned i = 0; i < n; ++i)
    {
        unsigned value = symbol(s[i]);
        if (value == 32) return 1024;
        crc ^= value << 5;
        for (unsigned j = 0; j < 5; ++j)
            crc = (crc << 1) ^ ((crc & 512) ? 0x633 : 0);
    }
    return crc;
}

// One field order for both directions. Keep partially written symbols
// numeric until the final pass. No unaligned accesses or native bitfields.
static uint32_t field(Bits *b, uint32_t v, unsigned width)
{
    if (b->error || b->bit + width > b->limit || (b->out && width < 32 && v >> width))
    {
        b->error = 1;
        return 0;
    }
    uint32_t result = 0;
    while (width--)
    {
        unsigned i = b->bit / 5, shift = 4 - b->bit % 5;
        if (b->out)
        {
            if (shift == 4) b->out[i] = 0;
            b->out[i] |= ((v >> width) & 1) << shift;
        }
        else result = (result << 1) | ((symbol(b->in[i]) >> shift) & 1);
        ++b->bit;
    }
    return b->out ? v : result;
}

static uint32_t amount(Bits *b, uint32_t v)
{
    unsigned extra = field(b, v > 0xffffff ? 3 : v > 65535 ? 2 : v > 255, 2);
    return field(b, v, 8 * (extra + 1));
}

// A few purchases or completed buildings cost just five bits each.
// Dense sets fall back to their full mask.
static uint32_t mask(Bits *b, uint32_t v, unsigned width)
{
    unsigned n = 0;
    for (uint32_t t = v; t; t &= t-1) ++n;
    n = field(b, n > 5 ? 6 : n, 3);
    if (n == 6) return field(b, v, width);
    if (n > 5 || v >> width) b->error = 1;
    uint32_t result = 0;
    unsigned i = 0;
    while (n-- && !b->error)
    {
        if (b->out) while (i < width && !(v & (1UL << i))) ++i;
        unsigned index = field(b, i, 5);
        if (index >= width || index < i) { b->error = 1; return 0; }
        result |= 1UL << index;
        i = index + 1;
    }
    return result;
}

// Legacy codes only described one-shot interrupts beyond the checkpoint.
static void historyV1(Bits *b)
{
    for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
    {
        const NarrativeScene *s = &narrativeScenes[i];
        if (s->location != -1 || stage.history.count[i] || s->limit != 1) continue;
        // An event whose required milestone hasn't happened cannot have
        // fired yet. Only skip dependencies already processed in ROM order.
        unsigned j = 0;
        for (; j < s->required; ++j)
        {
            const NarrativeScene *p = narrativeLink(s, NARRATIVE_REQUIRED, j);
            if (p < s && !stage.history.count[p - narrativeScenes]) break;
        }
        if (j == s->required)
            stage.history.count[i] = field(b, 0, 1);
    }
}

// Sparse lists use a presence bit followed by an ascending index. Reject
// duplicate/out-of-range indices before touching any campaign array.
static unsigned next(Bits *b, unsigned i, unsigned end, unsigned width)
{
    if (!field(b, i < end, 1)) return end;
    unsigned index = field(b, i, width);
    if (index < i || index >= end) { b->error = 1; return end; }
    return index;
}

// XOR against the checkpoint so a visit can also *clear* a scripted default.
// A single toggle costs one bit, 2..4 cost three, larger changes use 16 more.
static unsigned counter(Bits *b, unsigned delta)
{
    if (!field(b, delta != 1, 1)) return 1;
    unsigned n = field(b, delta >= 2 && delta <= 4 ? delta - 2 : 3, 2);
    if (n < 3) return n + 2;
    unsigned value = field(b, delta, 16);
    if (value <= 4) b->error = 1;
    return value;
}

// Use sorted 8-bit indices with presence bits and a terminator until a
// bitmap is cheaper. Both forms cover all locations and repeatable events.
static void historyV2(Bits *b, const Campaign *src)
{
    const uint16_t *from = src->history.count;
    uint16_t *to = stage.history.count;
    unsigned changes = 0;
    if (b->out)
        for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
            changes += from[i] != to[i];
    unsigned dense = field(b, 9 * changes + 1 >= NARRATIVE_SCENES, 1);
    changes = 0;
    for (unsigned i = 0; !b->error; ++i)
    {
        if (dense)
        {
            if (i == NARRATIVE_SCENES) break;
            if (!field(b, from[i] != to[i], 1)) continue;
        }
        else
        {
            if (b->out) while (i < NARRATIVE_SCENES && from[i] == to[i]) ++i;
            i = next(b, i, NARRATIVE_SCENES, 8);
            if (i == NARRATIVE_SCENES) break;
        }
        to[i] ^= counter(b, from[i] ^ to[i]);
        ++changes;
    }
    if (dense != (9 * changes + 1 >= NARRATIVE_SCENES)) b->error = 1;
}

static unsigned answer(Bits *b, unsigned value, unsigned last)
{
    unsigned n = field(b, value, last > 3 ? 3 : 2);
    if (n > last) b->error = 1;
    return n;
}

static void choices(Bits *b, CampaignChoices *q, const CampaignChoices *p)
{
    q->hotel = answer(b, p->hotel, 5);
    q->name = answer(b, p->name, 5);
    q->gludo = answer(b, p->gludo, 4);
    q->danner = answer(b, p->danner, 3);
    q->sailor = answer(b, p->sailor, 2);
    q->briggs = answer(b, p->briggs, 2);
    q->monastery = answer(b, p->monastery, 2);
    q->pooly = answer(b, p->pooly, 3);
    q->raid = answer(b, p->raid, 3);
    q->dart = answer(b, p->dart, 2);
    q->confession = answer(b, p->confession, 2);
    q->kioskDealer = answer(b, p->kioskDealer, MARKET_DEALERS);
}

static void taxis(Bits *b, const Campaign *src)
{
    unsigned changed = 0;
    for (unsigned i = 0; i < sizeof stage.taxi; ++i)
        changed |= src->taxi[i] != stage.taxi[i];
    if (!field(b, changed, 1)) return;
    for (unsigned i = 0; i < LONDON_COUNT; i += 8)
        stage.taxi[i/8] = field(b, src->taxi[i/8], LONDON_COUNT - i < 8 ? LONDON_COUNT - i : 8);
}

static int contactChanged(const Campaign *src, unsigned i)
{
    const MarketContact *p = &src->contacts.people[i], *q = &stage.contacts.people[i];
    return p->flags != q->flags || p->known != q->known || p->capability != q->capability ||
           ((src->residents[i/8] ^ stage.residents[i/8]) & (1u << (i%8)));
}

static void extras(Bits *b, const Campaign *src, unsigned version)
{
    unsigned i = 0;
    for (;; ++i)
    {
        if (b->out) while (i < MARKET_LOOTS && !src->loot[i]) ++i;
        i = next(b, i, MARKET_LOOTS, 6);
        if (i == MARKET_LOOTS) break;
        stage.loot[i] = amount(b, src->loot[i]);
        if (!stage.loot[i]) b->error = 1;
    }
    for (i = 0;; ++i)
    {
        if (b->out) while (i < 28)
        {
            const CampaignBuilding *p = &src->buildings[i], *q = &stage.buildings[i];
            if (p->has != q->has || p->exactlyness != q->exactlyness || p->strike != q->strike) break;
            ++i;
        }
        i = next(b, i, 28, 5);
        if (i == 28) break;
        CampaignBuilding *p = &stage.buildings[i];
        p->has = field(b, src->buildings[i].has, 1);
        if (p->completed && p->has && i != TOWER) { b->error = 1; return; }
        p->exactlyness = field(b, src->buildings[i].exactlyness, 8);
        p->strike = field(b, src->buildings[i].strike, 8);
    }
    // V7: keep the old sparse list for up to eight changes. Otherwise
    // interleave one presence bit per person with the same delta records.
    unsigned dense = 0, changes = 0;
    if (version >= 7)
    {
        if (b->out)
            for (i = 0; i < MARKET_PEOPLE; ++i) changes += contactChanged(src, i);
        dense = field(b, 7 * changes + 1 >= MARKET_PEOPLE, 1);
        changes = 0;
    }
    for (i = 0; !b->error; ++i)
    {
        if (dense)
        {
            if (i == MARKET_PEOPLE) break;
            if (!field(b, contactChanged(src, i), 1)) continue;
        }
        else
        {
            if (b->out) while (i < MARKET_PEOPLE && !contactChanged(src, i)) ++i;
            i = next(b, i, MARKET_PEOPLE, 6);
            if (i == MARKET_PEOPLE) break;
        }
        ++changes;
        const MarketContact *p = &src->contacts.people[i];
        MarketContact *q = &stage.contacts.people[i];
        if (field(b, p->flags != q->flags, 1))
            q->flags = field(b, p->flags, 5);
        if (field(b, p->known != q->known, 1))
            q->known = field(b, p->known, 8);
        if (field(b, p->capability != q->capability, 1))
            q->capability = field(b, p->capability, 11);
        if (!q->capability || q->capability > 1531) b->error = 1;
        unsigned bit = 1u << (i%8);
        if (field(b, ((src->residents[i/8] ^ stage.residents[i/8]) & bit) != 0, 1))
            stage.residents[i/8] ^= bit;
    }
    if (version >= 7 && dense != (7 * changes + 1 >= MARKET_PEOPLE)) b->error = 1;
}

// V3 appends the newest-first relation list, independent of livesIn.
// On decode src aliases stage. Compare each token before replacing it;
// never look up unvalidated placement codes in the ROM table.
static int placements(Bits *b, const Campaign *src)
{
    unsigned n = 0, changed = 0;
    if (b->out)
        for (unsigned i = 0; i < sizeof stage.placements; ++i)
        {
            if (src->placements[i]) n = i + 1; // gaps must fail the nonzero check below
            changed |= src->placements[i] != stage.placements[i];
        }
    if (!field(b, changed, 1)) return !b->error;
    n = field(b, n, 6);
    if (n > sizeof stage.placements) return 0;
    changed = 0;
    for (unsigned i = 0; i < sizeof stage.placements; ++i)
    {
        unsigned code = i < n ? field(b, src->placements[i], 8) : 0;
        if (i < n && !code) return 0;
        changed |= code != stage.placements[i];
        stage.placements[i] = code;
    }
    return changed && !b->error; // reject explicit copies of the defaults
}

static int factoryCar(const Campaign *c, unsigned i)
{
    const CampaignCar *car = &c->cars[i];
    const MarketCar *base = marketCar(MARKET_CAR + i);
    return car->state == base->state && car->motor == base->motor && car->body == base->body &&
           car->tyres == base->tyres && car->color == base->color;
}

// V4 requires at least one changed record. Preserve State independently:
// in TCMAIN it need not equal the average of the three part conditions.
static int cars(Bits *b, const Campaign *src, unsigned i, int optional)
{
    for (unsigned count = 0;; ++count)
    {
        i = next(b, i, MARKET_CARS, 5);
        if (i == MARKET_CARS) return (optional || count) && !b->error;
        const CampaignCar *p = &src->cars[i];
        CampaignCar *q = &stage.cars[i];
        q->state = field(b, p->state, 8);
        q->motor = field(b, p->motor, 8);
        q->body = field(b, p->body, 8);
        q->tyres = field(b, p->tyres, 8);
        q->color = field(b, p->color, 4);
        if (b->error || q->color >= 10 || (!b->out && factoryCar(&stage, i))) return 0;
        ++i;
        if (b->out) while (i < MARKET_CARS && factoryCar(src, i)) ++i;
    }
}

// Zero means the original ROM profile. Each trained person has all their
// original relations, including passive gains. No relation can be created.
static unsigned trained(const Campaign *src, uint8_t present[8])
{
    unsigned n = 0, offset = 0;
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        const MarketPerson *p = marketPerson(MARKET_MATT + i);
        unsigned changed = 0;
        for (unsigned k = 0; k < 7; ++k)
            if (p->ability[k])
            {
                if (offset >= CAMPAIGN_SKILLS) return UINT16_MAX;
                changed |= src->skills[offset++];
            }
        if (changed)
        {
            present[i / 8] |= 1u << (i % 8);
            ++n;
        }
    }
    return offset == CAMPAIGN_SKILLS ? n : UINT16_MAX;
}

// Sorted six-bit person indices until a bitmap is cheaper. Matt participates
// every time; at most three new partners can be introduced per burglary.
static int skills(Bits *b, const Campaign *src, unsigned count, const uint8_t present[8])
{
    if (!count || !stage.burglaries || count > 1u + 3u * stage.burglaries) return 0;
    unsigned dense = count * 6 >= MARKET_PEOPLE;
    unsigned offset = 0, records = 0, index = MARKET_PEOPLE;
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
    {
        unsigned selected = (present[i / 8] >> (i % 8)) & 1;
        if (dense) selected = field(b, selected, 1);
        else
        {
            if (records < count && index == MARKET_PEOPLE && (!b->out || selected))
            {
                index = field(b, i, 6);
                if (index < i || index >= MARKET_PEOPLE) return 0;
            }
            selected = index == i;
            if (selected) index = MARKET_PEOPLE;
        }
        if (!i && !selected) return 0;
        const MarketPerson *p = marketPerson(MARKET_MATT + i);
        unsigned start = offset, capability = 1;
        for (unsigned k = 0; k < 7; ++k)
        {
            unsigned base = p->ability[k];
            if (!base) continue;
            if (offset >= CAMPAIGN_SKILLS) return 0;
            if (selected)
            {
                unsigned value = field(b, src->skills[offset], 8);
                unsigned minimum = marketGrowth(base, 0);
                if (value < minimum) return 0;
                if (k == 0 || k == 5)
                {
                    // Driving and lookout gain passively only.
                    unsigned n = 0;
                    while (n < stage.burglaries && base < value)
                    {
                        base = marketGrowth(base, 0);
                        ++n;
                    }
                    if (base != value) return 0;
                }
                // Before a second passive gain is possible, only an exact
                // first-job practice increment (or saturation) can explain it.
                else if (value != minimum && value != 255 &&
                         (stage.burglaries == 1 || value < marketGrowth(minimum, 0)) &&
                         (value - base - 7) % 4) return 0;
                if (k != 6) capability += value;
                stage.skills[offset] = value;
            }
            ++offset;
        }
        if (selected && (offset == start || ++records > count ||
                         capability != stage.contacts.people[i].capability)) return 0;
    }
    return !b->error && records == count && offset == CAMPAIGN_SKILLS;
}

#include "police_codec.h"

// Old contact indices: (1 + 6) per person plus a terminator. V7 needs
// one selector plus at most one bit per person. The savings cover the
// six-bit count and all 57 six-bit indices, including a partial legacy order.
enum { V7_BITS = V6_BITS - (7 * MARKET_PEOPLE + 1) + (1 + MARKET_PEOPLE)
                         + 6 * (1 + sizeof stage.met) };
_Static_assert(5 * (PASSWORD_MAX - 2) >= V7_BITS, "V7 password buffer");

static int acquaintances(Bits *b, const Campaign *src, unsigned count)
{
    count = field(b, count, 6);
    if (!count || count > sizeof stage.met) return 0;
    uint8_t seen[(MARKET_PEOPLE + 7) / 8] = {0};
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned index = field(b, src->met[i], 6);
        if (!index || index >= MARKET_PEOPLE || !(src->contacts.people[index].flags & MARKET_KNOWS))
            return 0;
        unsigned bit = 1u << (index % 8);
        if (seen[index / 8] & bit) return 0;
        seen[index / 8] |= bit;
        stage.met[i] = index;
    }
    return !b->error;
}

// A confirmed opening answer must agree with the restored history. V1
// imports can have no recorded answer. Keep the pre-credits codec case:
// only the menu decides when the player may request a password.
static int openingValid(void)
{
    const CampaignChoices *q = &stage.choices;
    if (stage.burglaries || !q->briggs) return 1;
    const NarrativeHistory *h = &stage.history;
    if (stage.room != 2 || narrativeCount(h, NARRATIVE_MAMI) != 1 ||
        narrativeCount(h, NARRATIVE_BRIGGS) != 1 || narrativeCount(h, NARRATIVE_SEARCH) ||
        narrativeCount(h, NARRATIVE_FIRST_JOB) || q->sailor || q->kioskDealer) return 0;
    if (q->briggs == 2) return q->monastery == 2; // only the ring branch continues
    // The Fiat can be sold, and the first ride is optional. The kiosk
    // stays available at full knowledge until a burglary actually runs.
    const CampaignBuilding *kiosk = &stage.buildings[0];
    return !q->monastery && !q->pooly && kiosk->has && kiosk->exactlyness == 255 &&
           kiosk->strike >= 5 && campaignTaxi(&stage, LONDON_KIOSK);
}

static int transfer(Bits *b, const Campaign *src)
{
    unsigned first = 0;
    if (b->out) while (first < MARKET_CARS && factoryCar(src, first)) ++first;
    uint8_t present[8] = {0};
    unsigned count = b->out ? trained(src, present) : 0;
    unsigned met = 0;
    if (b->out)
    {
        while (met < sizeof stage.met && src->met[met]) ++met;
        for (unsigned i = met; i < sizeof stage.met; ++i)
            if (src->met[i]) return 0; // never silently discard a gap
    }
    unsigned version = field(b, met ? VERSION : b->out && policeChanged(src) ? 6 :
                             count ? 5 : first == MARKET_CARS ? 3 : 4, 4);
    if (b->out && version == 3) b->limit = (V3_MAX - 2) * 5;
    if (b->out && version == 4) b->limit = (V4_MAX - 2) * 5;
    if (!version || version > VERSION ||
        (version == 1 && b->limit > (V1_MAX - 2) * 5) ||
        (version == 2 && b->limit > (V2_MAX - 2) * 5) ||
        (version == 3 && b->limit > (V3_MAX - 2) * 5) ||
        (version == 4 && b->limit > (V4_MAX - 2) * 5)) return 0;
    uint32_t completed = 0;
    if (b->out)
        for (unsigned i = 0; i < 28; ++i)
        {
            if (src->buildings[i].completed > 1) return 0;
            if (i != TOWER && src->buildings[i].completed) completed |= 1UL << i;
        }
    completed = mask(b, completed, 28);
    unsigned pending = field(b, src->burglaries - src->milestone, 1);
    unsigned phase = field(b, src->phase, 3);
    unsigned love = field(b, src->inLove, 1);
    // V1 selected the tutorial defaults by completed kiosk AND free ride.
    // V2 knows Briggs's answer even before the first burglary. Never infer
    // an answer from a taxi ride, the payout, or a later visit to the kiosk.
    int postBriggs = version == 1 || field(b, narrativeCount(&src->history, NARRATIVE_BRIGGS) != 0, 1);
    CampaignChoices answers = {0};
    uint32_t rng = CAMPAIGN_INITIAL_RNG;
    int accepted;
    if (version == 1)
    {
        accepted = field(b, 0, 1);
        if (accepted && !(completed & 1)) return 0;
    }
    else
    {
        rng = field(b, src->rng, 32);
        choices(b, &answers, &src->choices);
        accepted = answers.briggs == 1;
        if (!rng) return 0;
    }
    if (b->error) return 0;
    if (postBriggs)
    {
        if (!campaignCheckpoint(&stage, completed, pending, phase, love, accepted)) return 0;
        if (accepted && (completed & 1)) tutorialDefaults();
    }
    else
    {
        if (completed || pending || phase || love) return 0;
        campaignInit(&stage);
    }
    if (b->out && (stage.burglaries != src->burglaries ||
                   stage.buildings[TOWER].completed != src->buildings[TOWER].completed)) return 0;
    if (version == 1)
    {
        if (accepted) narrativeRecord(&stage.history, NARRATIVE_FREE_RIDE);
        historyV1(b);
    }
    else
    {
        stage.rng = rng;
        stage.choices = answers;
        stage.room = field(b, src->room, 2);
        if (b->error || stage.room > 2) return 0;
        historyV2(b, src);
        if (b->error || postBriggs != (narrativeCount(&stage.history, NARRATIVE_BRIGGS) != 0) ||
            (pending && !narrativeCount(&stage.history, NARRATIVE_SEARCH))) return 0;
    }
    if (stage.phase == CAMPAIGN_LONDON && narrativeCount(&stage.history, 31981568UL))
        stage.taxi[61 / 8] |= 1u << (61 % 8);
    if (version >= 2) taxis(b, src);
    stage.day = FIRST_DAY + amount(b, src->day - FIRST_DAY);
    stage.minute = field(b, src->minute, 11);
    stage.wallet.money = amount(b, src->wallet.money);
    if (field(b, src->wallet.stolen != stage.wallet.stolen ||
                 src->wallet.myStolen != stage.wallet.myStolen, 1))
    {
        stage.wallet.stolen = amount(b, src->wallet.stolen);
        stage.wallet.myStolen = amount(b, src->wallet.myStolen);
    }
    stage.share = field(b, src->share, 7);
    stage.contacts.jobOffers = field(b, src->contacts.jobOffers, 8);
    unsigned popularity = marketPerson(MARKET_MATT)->popularity + 10 * stage.contacts.jobOffers;
    stage.contacts.popularity = popularity > 255 ? 255 : popularity;
    if (field(b, src->contacts.popularity != stage.contacts.popularity, 1))
        stage.contacts.popularity = field(b, src->contacts.popularity, 8);
    stage.identityCard = field(b, src->identityCard, 1);
    stage.present = field(b, src->present, 1);
    stage.downingDocument = field(b, src->downingDocument, 1);
    if (phase != CAMPAIGN_LONDON) stage.suitcase = field(b, src->suitcase, 1);
    if (phase == CAMPAIGN_LAST_JOB) stage.jewels = field(b, src->jewels, 1);
    if (phase >= CAMPAIGN_SOUTH)
    {
        stage.southStarted = field(b, src->southStarted, 1);
        unsigned t = stage.southMinutes = field(b, src->southMinutes, 12);
        if (t > 2399 || (t && (!stage.southStarted || t < 180)) ||
            (t > 2100) != (phase >= CAMPAIGN_TOWER_JOB)) return 0;
        stage.southEvents = (t > 420) | ((t > 1020) << 1) | ((t > 1500) << 2) | ((t > 2100) << 3);
    }
    // Refuse to silently discard inconsistent derived or phase-specific state.
    if (b->out && (src->residents[MARKET_PEOPLE / 8] >> (MARKET_PEOPLE % 8) ||
                   src->southEvents != stage.southEvents || src->southMinutes != stage.southMinutes ||
                   src->southStarted != stage.southStarted || src->jewels != stage.jewels ||
                   src->suitcase != stage.suitcase)) return 0;
    stage.shop.owned.tools ^= mask(b, src->shop.owned.tools ^ stage.shop.owned.tools, MARKET_TOOLS);
    stage.shop.owned.cars = mask(b, src->shop.owned.cars, MARKET_CARS);
    stage.shop.stock.cars &= ~stage.shop.owned.cars;
    stage.shop.stock.cars ^= mask(b, src->shop.stock.cars ^ stage.shop.stock.cars, MARKET_CARS);
    stage.shop.stock.tools ^= mask(b, src->shop.stock.tools ^ stage.shop.stock.tools, MARKET_TOOLS);
    extras(b, src, version);
    if (b->error || (version >= 3 && !placements(b, src)) || !residentsValid(&stage)) return 0;
    if (version >= 4 && !cars(b, src, first, version >= 5)) return 0;
    if (version >= 5)
    {
        count = field(b, count, 5);
        if (count ? !skills(b, src, count, present) : version == 5) return 0;
    }
    if (version >= 6 && !policeMemory(b, src, version >= 7)) return 0;
    if (version >= 7 && !acquaintances(b, src, met)) return 0;
    const CampaignCrew *forced = campaignForced(&stage);
    return stage.day >= FIRST_DAY && stage.minute < 1440 && openingValid() &&
           (!pending || !narrativeCount(&stage.history, campaignPending(&stage))) &&
           stage.wallet.myStolen <= stage.wallet.stolen &&
           (stage.contacts.people[0].flags & MARKET_CREW) &&
           stage.share && stage.share <= 100 && stage.buildings[TOWER].has == (phase >= CAMPAIGN_TOWER_JOB) &&
           stage.buildings[STARFORD].has == (phase == CAMPAIGN_LAST_JOB) &&
           (!forced || marketHas(&stage.shop.owned, forced->car));
}

unsigned passwordEncode(const Campaign *c, char code[PASSWORD_MAX + 1])
{
    Bits b = {.out = code, .limit = (PASSWORD_MAX - 2) * 5};
    if (!c || !code || c->ending || !transfer(&b, c)) return 0;
    unsigned n = (b.bit + 4) / 5;
    for (unsigned i = 0; i < n; ++i) code[i] = passwordAlphabet[(unsigned)code[i]];
    unsigned crc = checksum(code, n);
    code[n++] = passwordAlphabet[crc >> 5];
    code[n++] = passwordAlphabet[crc & 31];
    code[n] = 0;
    return n;
}

int passwordDecode(const char *code, Campaign *c)
{
    if (!code || !c) return 0;
    unsigned n = 0;
    while (n <= PASSWORD_MAX && code[n]) ++n;
    if (n < 3 || n > PASSWORD_MAX) return 0;
    n -= 2;
    unsigned crc = checksum(code, n);
    if (crc > 1023 || symbol(code[n]) != crc >> 5 || symbol(code[n+1]) != (crc & 31)) return 0;
    Bits b = {.in = code, .limit = n * 5};
    if (!transfer(&b, &stage) || b.limit - b.bit >= 5 || field(&b, 0, b.limit - b.bit)) return 0;
    *c = stage;
    return 1;
}
