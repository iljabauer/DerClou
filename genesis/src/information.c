#include "information.h"
#include "panel.h"
#include "random_game.h"
#include "talk_text.h"

// THECLOUD / INFORMATION. B replaces "Genug nachgedacht."
enum { GENERAL, CARS, PEOPLE, TOOLS, BUILDINGS, LOOT, CATEGORIES, PAGE = 7 };
static const char *const categories[CATEGORIES] = {
    "Allgemeines", "Eigene Autos", "Bekannte", "Eigene Werkzeuge", "Geb" AE "ude", "Beute"
};

static unsigned prompt(const char *hint, unsigned mask)
{
    unsigned buffered = panelMenu(MENU_NORMAL, hint) & mask;
    // The button that opened the page may have been released while
    // the car was loading. Use the latest sample for the next edge.
    unsigned held = padRead();
    for (;;)
    {
        unsigned now = nextFrame(), pressed = now & ~held & mask;
        if (buffered) return buffered; // after flushing the queued vehicle map
        if (pressed) return pressed;
        held = now;
    }
}

static int nextPage(unsigned *page, unsigned pages)
{
    unsigned key = prompt(pages > 1 ? "<> Seite  A Weiter  B Zur" UE "ck" : "B Zur" UE "ck",
                          PAD_B | PAD_A | PAD_START | (pages > 1 ? PAD_LEFT | PAD_RIGHT : 0));
    if (key & PAD_B) return 0;
    if (key & PAD_LEFT) *page = *page ? *page - 1 : pages - 1;
    else if (key & PAD_RIGHT) *page = *page + 1 == pages ? 0 : *page + 1;
    else if (++*page == pages) return 0;
    return 1;
}

static void heading(const char *title, unsigned page, unsigned pages)
{
    panelClear();
    label(1, 0, title, GOLD);
    if (pages > 1)
    {
        char text[] = "< 1/1 >";
        text[2] += page;
        text[4] += pages - 1;
        label(1, 1, text, PAPER);
    }
}

// Use the facade name without the street address, as in the target menu.
static void nameAt(unsigned category, unsigned index, unsigned row, unsigned color)
{
    const char *name;
    switch (category)
    {
        case CATEGORIES: name = categories[index]; break;
        case CARS: name = marketCar(MARKET_CAR + index)->name; break;
        case TOOLS: name = marketTool(MARKET_TOOL + index)->name; break;
        case BUILDINGS: name = londonName(buildingAt(index)->location); break;
        case LOOT: name = marketLootNames[index]; break;
        default: name = marketPerson(MARKET_MATT + index)->name; break;
    }
    char text[37];
    unsigned n = 0;
    while (n < sizeof text - 1 && name[n] && name[n] != ',')
    {
        text[n] = name[n];
        ++n;
    }
    text[n] = 0;
    label(3, row, text, color);
}

// The ROM tables are dense. Keep only the offsets of visible entries.
_Static_assert(MARKET_CARS <= MARKET_PEOPLE && MARKET_TOOLS <= MARKET_PEOPLE && MARKET_LOOTS <= MARKET_PEOPLE &&
               sizeof(((Campaign *)0)->buildings) / sizeof(CampaignBuilding) <= MARKET_PEOPLE &&
               MARKET_PEOPLE <= PAGE * 9, "information list or page counter too small");

static unsigned entries(const Campaign *c, unsigned category, uint8_t *items)
{
    unsigned count = 0;
    if (category == PEOPLE)
    {
        for (unsigned i = 1; i < MARKET_PEOPLE; ++i)
            if (c->contacts.people[i].flags & MARKET_KNOWS) items[count++] = i;
    }
    else if (category == LOOT)
    {
        for (unsigned i = 0; i < MARKET_LOOTS; ++i)
            if (c->loot[i] || (i == CAMPAIGN_DOCUMENT - MARKET_LOOT && c->downingDocument))
                items[count++] = i;
    }
    else if (category == BUILDINGS)
    {
        for (unsigned i = 0; i < buildingCount(); ++i)
        {
            const CampaignBuilding *info = campaignBuilding(c, buildingAt(i)->id);
            if (info && info->has) items[count++] = i;
        }
    }
    else
    {
        unsigned first = category == CARS ? MARKET_CAR : MARKET_TOOL;
        unsigned size = category == CARS ? MARKET_CARS : MARKET_TOOLS;
        for (unsigned i = 0; i < size; ++i)
            if (marketHas(&c->shop.owned, first + i)) items[count++] = i;
    }
    return count;
}

static int selectEntry(unsigned category, const uint8_t *items, unsigned count, unsigned cursor)
{
    unsigned pages = (count + PAGE - 1) / PAGE;
    const char *title = category == CATEGORIES ? "Information" : categories[category];
    for (;;)
    {
        unsigned page = cursor / PAGE, first = page * PAGE;
        heading(title, page, pages);
        if (!count)
        {
            label(3, 4, "Habe ich noch nicht.", PAPER);
            prompt("B Zur" UE "ck", PAD_B);
            return -1;
        }
        for (unsigned i = first; i < count && i < first + PAGE; ++i)
        {
            unsigned row = 2 + i - first;
            if (i == cursor) label(1, row, ">", GOLD);
            nameAt(category, items ? items[i] : i, row, i == cursor ? GOLD : PAPER);
        }
        unsigned key = prompt(pages > 1 ? "A Details  <> Seite  B Zur" UE "ck" :
                                          "A W" AE "hlen  B Zur" UE "ck",
                              PAD_B | PAD_A | PAD_START | PAD_UP | PAD_DOWN |
                              (pages > 1 ? PAD_LEFT | PAD_RIGHT : 0));
        if (key & PAD_B) return -1;
        if (key & (PAD_A | PAD_START)) return cursor;
        if (key & PAD_UP) cursor = cursor ? cursor - 1 : count - 1;
        else if (key & PAD_DOWN) cursor = cursor + 1 == count ? 0 : cursor + 1;
        else if (key & PAD_LEFT) cursor = (page ? page - 1 : pages - 1) * PAGE;
        else if (key & PAD_RIGHT) cursor = page + 1 == pages ? 0 : first + PAGE;
    }
}

// One right-aligned numeric column, including the pound glyph or percent.
static void field(unsigned row, const char *title, uint32_t value, char unit)
{
    char text[12];
    char *end = text + sizeof text - 1, *p = end;
    *p = 0;
    if (unit == '%') *--p = unit;
    do { *--p = '0' + value % 10; value /= 10; } while (value);
    if (unit == '$') *--p = unit;
    label(3, row, title, PAPER);
    label(39 - (end - p), row, p, GOLD);
}

static void player(const Campaign *c)
{
    field(3, "Geld", c->wallet.money, '$');
    field(4, "Bisher verkaufte Werte", c->wallet.stolen, '$');
    field(5, "Davon mein Anteil", c->wallet.myStolen, '$');
    field(6, "Anteil am letzten Coup", c->share, '%');
    field(7, "Einbr" UE "che", c->burglaries, 0);
}

// InitToolPresent: all Profi requirements fit below the three basic fields.
// Repeat the tool name and time heading on each page of break targets.
enum { USES_PER_PAGE = PAGE - 2 };
static void toolDetails(unsigned id, const MarketTool *tool, unsigned page, uint32_t rng)
{
    if (!page)
    {
        field(3, "Wert", marketToolOffer(id, rng), '$');
        field(4, "Verletzungsgefahr", tool->danger, 0);
        field(5, "Lautst" AE "rke", tool->volume, 0);
        unsigned row = 6;
        for (unsigned i = 0; i < 2 && tool->required[i]; ++i)
        {
            label(3, row, i ? "oder" : "Ben" OE "tigt", PAPER);
            label(20, row++, marketTool(tool->required[i])->name, GOLD);
        }
        if (tool->ability)
        {
            field(row, "Erfordert Wissen " UE "ber", tool->minimum, 0);
            label(25, row, tool->ability, PAPER);
        }
        return;
    }
    label(3, 3, "Anzuwenden auf", GOLD);
    label(34, 3, "mm:ss", GOLD);
    unsigned first = (page - 1) * USES_PER_PAGE;
    for (unsigned i = first; i < tool->useCount && i < first + USES_PER_PAGE; ++i)
    {
        unsigned row = 4 + i - first;
        label(3, row, tool->uses[i].name, PAPER);
        clockLabel(34, row, tool->uses[i].seconds, GOLD);
    }
}

// LOOKD already wraps at 38 columns. Keep the name above every six lines.
enum { BIO_LINES = PAGE - 1, PERSON_PAGES = 4 };
static void description(const char *text, unsigned page)
{
    char line[39];
    for (unsigned i = 0; i < page * BIO_LINES; ++i)
    {
        while (*text && *text != '\n') ++text;
        if (*text) ++text;
    }
    for (unsigned row = 3; *text && row <= 8; ++row)
    {
        unsigned n = 0;
        while (*text && *text != '\n' && n < sizeof line - 1) line[n++] = *text++;
        if (*text == '\n') ++text;
        line[n] = 0;
        label(1, row, line, PAPER);
    }
}

static void person(const Campaign *c, unsigned index, const MarketPerson *p, unsigned page)
{
    if (!page)
    {
        field(3, "Alter", p->age, 0);
        field(4, "Gesundheit", p->health, 0);
        field(5, "St" AE "rke", p->strength, 0);
        field(6, "Ausdauer", p->stamina, 0);
        field(7, "Sympathie", c->contacts.people[index].known, 0);
        field(8, "Bekanntheit", index ? p->popularity : c->contacts.popularity, 0);
        return;
    }
    if (page == 2)
    {
        label(3, 3, "Beruf", PAPER);
        label(18, 3, marketJobs[p->job], GOLD);
        label(3, 4, "Geschlecht", PAPER);
        label(18, 4, marketSexes[p->sex], GOLD);
        field(5, "Intelligenz", p->intelligence, 0);
        field(6, "Geschick", p->skill, 0);
        field(7, "Loyalit" AE "t", p->loyalty, 0);
        return;
    }
    if (page == 3)
    {
        field(3, "Stimmung", p->mood, 0);
        field(4, "Habgier", p->avarice, 0);
        field(5, "Nerven", 255 - p->panic, 0);
        field(6, "Vorhandene Akten", p->knownToPolice, 0);
        return;
    }
    static const char *const skills[] = {
        "Autos", "Schl" OE "sser", "Sprengstoff", "Safes", "Elektronik", "Aufpassen", "Kampf"
    };
    unsigned row = 3;
    for (unsigned i = 0; i < sizeof p->ability && row <= 8; ++i)
        if (p->ability[i]) field(row++, skills[i], p->ability[i], 0);
    if (row == 3) label(3, row, "Keine besonderen F" AE "higkeiten.", PAPER);
}

static void car(unsigned index, const MarketCar *v, unsigned page)
{
    if (!page)
    {
        field(3, "Wert", marketCarPrice(MARKET_CAR + index, v->state), '$');
        field(4, "Leistung (PS)", v->power, 0);
        field(5, "Geschwindigkeit (km/h)", v->speed, 0);
        field(6, "Sitzpl" AE "tze", v->seats, 0);
        field(7, "Ladekapazit" AE "t (cm3)", v->capacity, 0);
        return;
    }
    // tcGetCarStrike: colour and bodywork modify the base value.
    int32_t strike = v->strike + v->strike * (v->color - 5L) * 9 / 255;
    int wear = v->body < 127 ? 127 - v->body : v->body - 127;
    strike += strike * (30 * (wear - 1) / 127) / 100;
    field(3, "Gesamtzustand", v->state, 0);
    field(4, "Karosserie", v->body, 0);
    field(5, "Reifen", v->tyres, 0);
    field(6, "Motor", v->motor, 0);
    field(7, "Auff" AE "lligkeit", strike > 255 ? 255 : strike, 0);
}

// Match missionPrepare's adjustments to the fixed crew and Cadillac. Keep
// the temporary copies off the stack during panelMenu and VBlank handling.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static void crewDetails(const Campaign *c, unsigned category, unsigned index, unsigned page)
{
    const CampaignCrew *crew = campaignForced(c);
    const MarketPerson *who = 0;
    MarketPerson people[CREW_BURGLARS];
    MarketCar cadillac;
    if (category == CARS) campaignCar(c, MARKET_CAR + index, &cadillac);
    if (crew && (category != CARS || crew->car == MARKET_CAR + index))
    {
        for (unsigned i = 0; i < CREW_BURGLARS; ++i)
            if (!campaignPerson(c, crew->people[i], &people[i])) return;
        if (category != CARS) campaignCar(c, crew->car, &cadillac);
        campaignPrepare(crew, people, &cadillac);
        if (category != CARS)
            for (unsigned i = 0; i < CREW_BURGLARS; ++i)
                if (crew->people[i] == MARKET_MATT + index) who = &people[i];
    }
    if (category == CARS) car(index, &cadillac, page);
    else
    {
        if (!who && !campaignPerson(c, MARKET_MATT + index, people)) return;
        person(c, index, who ? who : people, page);
    }
}

uint32_t informationEstimate(int32_t base, uint8_t knowledge, uint8_t draw)
{
    // Both divisions truncate towards zero, including below the base value.
    int32_t spread = (255 - knowledge) / 3;
    int32_t percent = spread * (draw - 128) / 127;
    int32_t value = base + base * percent / 100;
    if (value < 0) value = 0;
    if (value > base + 500000) value = base + 500000;
    return value >= 1000 ? value / 1000 * 1000 : value;
}

static void building(const Campaign *c, unsigned index, uint32_t *preview)
{
    const BuildingDef *b = buildingAt(index);
    const CampaignBuilding *info = campaignBuilding(c, b->id);
    // One draw per opening, even at full knowledge. Redraws keep the quote.
    uint32_t estimate = informationEstimate(b->value, info->exactlyness, gameDraw(preview, 255));
    unsigned guards = 0, page = 0;
    for (unsigned i = 0; i < b->floorCount; ++i)
        for (unsigned mask = buildingFloor(b, i)->guardMask; mask; mask >>= 1) guards += mask & 1;
    do
    {
        heading(categories[BUILDINGS], page, 2);
        nameAt(BUILDINGS, index, 2, GOLD);
        if (!page)
        {
            static const char *const routes[] = {"Innenstadt", "Stadt", "Landstrasse", "Autobahn"};
            field(3, "Kenntnis / 255", info->exactlyness, 0);
            field(4, "Auff" AE "lligkeit", info->strike, 0);
            field(5, "Polizei (Sek.)", b->policeSeconds, 0);
            field(6, "Gesch" AE "tzter Wert", estimate, '$');
            label(3, 7, "Fluchtweg", PAPER);
            label(27, 7, routes[b->escapeRoute], GOLD);
        }
        else
        {
            field(3, "Wachen", guards, 0);
            field(4, "Bewachungsgrad", b->guardRate, 0);
            field(5, "Funkverkehr durch Wachen", b->radioGuarding, 0);
            field(6, "Ausbildung der Wachen", b->guardStrength, 0);
            field(7, "Maximaler Ger" AE "uschpegel", b->maxVolume, 0);
        }
    } while (nextPage(&page, 2));
}

static const char *const types[MARKET_TYPES] = {
    "Bilder", "Gold", "Geld", "Juwelen", "Delikatessen", "Skulpturen",
    "Kuriosit" AE "ten", "Historische Kunstobjekte", "Gebrauchsartikel", "Vasen"
};

static void loot(const Campaign *c, uint8_t *items)
{
    unsigned count = entries(c, LOOT, items);
    uint32_t values[MARKET_TYPES] = {0}, total = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned index = items[i];
        values[marketLoot(MARKET_LOOT + index)->type] += c->loot[index];
        total += c->loot[index];
    }
    unsigned page = 0, cursor = 0;
    for (;;)
    {
        heading(categories[LOOT], page, 2);
        for (unsigned i = 0; i < 5; ++i)
        {
            unsigned type = 5 * page + i;
            field(2 + i, types[type], values[type], '$');
        }
        field(8, "Gesamtwert", total, '$');
        unsigned key = prompt("<> Seite  A Einzelposten  B Zur" UE "ck",
                              PAD_B | PAD_A | PAD_START | PAD_LEFT | PAD_RIGHT);
        if (key & PAD_B) return;
        if (key & (PAD_LEFT | PAD_RIGHT)) { page ^= 1; continue; }
        for (;;)
        {
            int choice = selectEntry(LOOT, items, count, cursor);
            if (choice < 0) break;
            cursor = choice;
            unsigned index = items[cursor];
            const MarketLoot *item = marketLoot(MARKET_LOOT + index);
            panelInset(item->picture);
            heading(categories[LOOT], 0, 1);
            nameAt(LOOT, index, 2, GOLD);
            field(3, "Wert", c->loot[index], '$');
            field(4, "Gewicht (Gramm)", item->weight, 0);
            field(5, "Volumen (cm3)", item->volume, 0);
            label(3, 6, types[item->type], PAPER);
            prompt("B Zur" UE "ck", PAD_A | PAD_START | PAD_B);
            panelInset(0);
        }
    }
}

static void details(const Campaign *c, unsigned category, unsigned index, uint32_t rng,
                    const MarketCar *preview)
{
    // knows makes a contact visible; only has (MARKET_FILE) reveals stats.
    const char *look = 0;
    const MarketTool *tool = category == TOOLS ? marketTool(MARKET_TOOL + index) : 0;
    const char *title = c ? categories[category] : tool ? "Mary / Werkzeuge" : "Marc / Autos";
    unsigned pages = 2;
    if (category == PEOPLE && !(c->contacts.people[index].flags & MARKET_FILE))
    {
        look = lookPerson(MARKET_MATT + index);
        if (!look) return;
        unsigned lines = 1;
        for (const char *p = look; *p; ++p) lines += *p == '\n';
        pages = (lines + BIO_LINES - 1) / BIO_LINES;
    }
    else if (category == GENERAL || category == PEOPLE) pages = PERSON_PAGES + (category == GENERAL);
    if (tool) pages = 1 + (tool->useCount + USES_PER_PAGE - 1) / USES_PER_PAGE;
    if (tool) panelInset(tool->picture);
    else if (category == GENERAL || category == PEOPLE)
        panelInset(marketPerson(MARKET_MATT + index)->picture);
    unsigned page = 0;
    do
    {
        heading(title, page, pages);
        nameAt(category, index, 2, GOLD);
        if (look) description(look, page);
        else if (category == GENERAL && !page) player(c);
        else if (tool) toolDetails(MARKET_TOOL + index, tool, page, rng);
        else if (preview) car(index, preview, page);
        else crewDetails(c, category, index, category == GENERAL ? page - 1 : page);
    } while (nextPage(&page, pages));
    panelInset(0);
}

void informationPerson(const Campaign *c, uint16_t person)
{
    if (marketPerson(person)) details(c, PEOPLE, person - MARKET_MATT, c->rng, 0);
}

void informationPresent(const Campaign *c, uint32_t id)
{
    if (id >= MARKET_CAR && id < MARKET_CAR + MARKET_CARS)
        details(c, CARS, id - MARKET_CAR, c->rng, 0);
    else for (unsigned i = 0; i < buildingCount(); ++i)
        if (buildingAt(i)->id == id)
        {
            uint32_t preview = c->rng;
            building(c, i, &preview);
            return;
        }
}

static void preview(const Campaign *c, uint16_t id, uint32_t rng)
{
    MarketCar vehicle;
    if (campaignCar(c, id, &vehicle))
    {
        panelCar(id, vehicle.color);
        details(0, CARS, id - MARKET_CAR, rng, &vehicle);
        panelCar(0, 0);
    }
    else if (explainTool(id) == 0) details(0, TOOLS, id - MARKET_TOOL, rng, 0);
}

void informationShop(uint16_t id, uint32_t rng) { preview(0, id, rng); }
void informationPreviewFor(const Campaign *c, uint16_t id) { preview(c, id, c->rng); }

void information(const Campaign *c)
{
    if (!c) return;
    uint32_t preview = c->rng;
    uint8_t items[MARKET_PEOPLE];
    int category = 0;
    for (;;)
    {
        category = selectEntry(CATEGORIES, 0, CATEGORIES, category);
        if (category < 0) return;
        if (category == LOOT) loot(c, items);
        else if (category == GENERAL) details(c, category, 0, c->rng, 0);
        else
        {
            unsigned count = entries(c, category, items);
            int cursor = 0;
            while ((cursor = selectEntry(category, items, count, cursor)) >= 0)
            {
                if (category == BUILDINGS) building(c, items[cursor], &preview);
                else details(c, category, items[cursor], c->rng, 0);
            }
        }
    }
}
