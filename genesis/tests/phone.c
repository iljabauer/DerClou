// Host pad replay of the Profi tcTelefon cases through the real street menu.
#include "walk.h"
#include "investigate.h"
#include "panel.h"
#include "password.h"
#include "random_game.h"
#include "residents.h"
#include "streets.h"
#include "travel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { BEN = 9844, NO_ROLL = -1 };
typedef struct { unsigned short key, row; const char *text; } Press;
static const Press *script;
static char rows[10][41];
static unsigned short held, here;
extern unsigned short shownPortrait;
static const Campaign *current;
static Campaign charged;

void travelScene(unsigned short location) { here = location; }
void streetInterior(unsigned short location, unsigned short knowledge)
{
    (void)location; (void)knowledge; assert(0);
}
void streetStoryMusic(unsigned long scene) { (void)scene; assert(0); }
void streetTimed(unsigned short picture, short ticks) { (void)picture; (void)ticks; assert(0); }
void streetObserve(int active) { (void)active; assert(0); }
static int phone;
void streetIllustration(unsigned short picture)
{
    assert(here == LONDON_ROOM && picture == (phone ? 173 : 175));
    phone = !phone;
}
void investigate(unsigned long id) { (void)id; assert(0); }
void investigateInterior(unsigned long id, unsigned char known) { (void)id; (void)known; assert(0); }

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(rows[i], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short ink)
{
    assert(y < 10 && x + strlen(text) <= 39 && (ink == GOLD || ink == PAPER));
    while (*text)
    {
        assert(rows[y][x] == ' ');
        rows[y][x++] = *text++;
    }
}

void panelShow(void)
{
    assert(script->key);
    if (!strstr(rows[script->row], script->text))
    {
        fprintf(stderr, "Expected '%s' in '%s' (%s)\n", script->text, rows[script->row], rows[0]);
        assert(0);
    }
    if (strstr(rows[9], "<> Info"))
        assert(!!strstr(rows[7], "Z Telefon") == (here == LONDON_ROOM));
    if (strstr(rows[9], "A Weiter"))
    {
        if (held == PAD_Z)
        {
            // Even the very first prompt follows AddVTime(4) and both resident draws.
            assert(shownPortrait == 7 && strstr(rows[0], "Matt Stuvysunt"));
            assert(current->minute == charged.minute && current->day == charged.day);
            assert(current->rng == charged.rng && !memcmp(current->placements, charged.placements,
                                                        sizeof charged.placements));
        }
        else if (strstr(rows[1], "Tut mir leid") || strstr(rows[0], "Ben Riggley"))
        {
            assert(shownPortrait == 70 && strstr(rows[0], "Ben Riggley"));
            if (strstr(rows[1], "schon am Apparat")) assert(current->rng == charged.rng);
        }
        else assert(shownPortrait == 59 && strstr(rows[0], "Marc Smith"));
    }
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    if (held) return held = 0;
    assert(script->key);
    return held = (script++)->key;
}

static void play(Campaign *c, const Press *keys)
{
    script = keys;
    current = c;
    held = 0;
    walkLondon(c, LONDON_ROOM);
    assert(!phone && !script->key && residentsValid(c));
}

static void call(Campaign *c, int roll, const Press *keys)
{
    charged = *c;
    campaignAdvance(&charged, 4);
    play(c, keys);
    if (roll != NO_ROLL) assert(gameDraw(&charged.rng, 9) == roll);
    assert(here == LONDON_ROOM && c->minute == charged.minute && c->day == charged.day);
    assert(c->rng == charged.rng && !memcmp(c->placements, charged.placements, sizeof c->placements));
    assert(!memcmp(&c->wallet, &charged.wallet, sizeof c->wallet));
    assert(!memcmp(&c->history, &charged.history, sizeof c->history));
    if (roll == NO_ROLL || roll == 3)
        assert(!memcmp(&c->contacts, &charged.contacts, sizeof c->contacts));
}

#define OPEN {PAD_Z, 7, "Z Telefon"}, {PAD_A, 1, "Verbinden Sie mich mit"}
#define CLOSE {PAD_B, 7, "Z Telefon"}, {0}
#define RIGGLEY {PAD_A, 2, "> Ben Riggley"}, {PAD_A, 1, "Ich bin schon am Apparat."}

static void access(void)
{
    Campaign c;
    campaignInit(&c);
    c.day = 712890;
    c.minute = 1438;
    c.rng = 50;
    // Neither high numeric sympathy nor the file or roster bits imply knows.
    MarketContact *other = marketContact(&c.contacts, MARKET_MALOYA);
    other->known = 255;
    other->flags |= MARKET_FILE | MARKET_JOIN;
    call(&c, NO_ROLL, (Press[]){{PAD_Z, 7, "Z Telefon"}, {PAD_A, 1, "kenne ich ja noch niemanden"}, CLOSE});
    assert(c.day == 712891 && c.minute == 2);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_KNOW, .value = BEN});
    call(&c, NO_ROLL, (Press[]){OPEN, {PAD_DOWN, 2, "> Ben Riggley"},
                                {PAD_A, 3, "> Lieber, doch nicht."}, CLOSE});
    call(&c, NO_ROLL, (Press[]){OPEN, {PAD_B, 0, "Telefonieren"}, CLOSE});
    call(&c, 3, (Press[]){OPEN, RIGGLEY, {PAD_A, 2, "spricht gerade"}, CLOSE});
    assert(c.minute == 14 && c.contacts.popularity == 50);
    call(&c, 8, (Press[]){OPEN, RIGGLEY, {PAD_A, 1, "Entschuldigen Sie"},
                         {PAD_A, 2, "> Beruf?"}, {PAD_A, 1, "Ich bin Rezeptionist."},
                         {PAD_B, 2, "> Beruf?"}, CLOSE});
    assert(c.minute == 18 && c.contacts.popularity == 55 && c.rng == 0xf3f1cdcdUL);
    call(&c, NO_ROLL, (Press[]){{PAD_Z, 7, "Z Telefon"}, {PAD_B, 1, "Verbinden"}, CLOSE});
}

static void marc(void)
{
    Campaign c, restored;
    campaignInit(&c);
    c.minute = 1027;
    c.rng = 1;
    // After meeting Marc and declining his office offer, he is still in the
    // office. Only the first burglary's livesIn effect makes him reachable.
    marketMeet(&c.contacts, MARKET_MARC);
    assert(marketRecruit(&c.contacts, MARKET_MARC, 0));
    assert(residentsMenu(&c, LONDON_OFFICE) && !campaignResident(&c, MARKET_MARC));
    call(&c, NO_ROLL, (Press[]){OPEN, {PAD_A, 2, "> Marc Smith"}, {PAD_A, 1, "geht niemand"}, CLOSE});
    assert(c.minute == 1031 && marketContact(&c.contacts, MARKET_MARC)->known == 48);
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_RESIDENT, .value = MARKET_MARC, .amount = 1});
    char code[PASSWORD_MAX + 1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &restored));
    call(&restored, 5, (Press[]){OPEN, {PAD_A, 2, "> Marc Smith"}, {PAD_A, 1, "Ah, mein Lieblingskunde."},
        {PAD_A, 2, "Wagen"}, {PAD_A, 1, "tolles Sortiment"}, {PAD_A, 2, "Polizeiwagen"},
        {PAD_A, 1, "Rover 75"}, {PAD_A, 2, "einen Job"}, {PAD_UP, 2, "zu zweit"},
        {PAD_A, 4, "> Wir sind zu viert."}, {PAD_A, 1, "45 Prozent"}, {PAD_A, 2, "> Ok,"},
        {PAD_B, 2, "> Beruf?"}, CLOSE});
    assert(restored.minute == 1035 && restored.rng == 0x8ef917d1UL);
    assert(passwordEncode(&restored, code) && passwordDecode(code, &c));
    MarketContact *p = marketContact(&c.contacts, MARKET_MARC);
    assert(p->known == 70 && p->flags == (MARKET_KNOWS | MARKET_FILE | MARKET_JOIN));
    assert(c.contacts.popularity == 80 && c.contacts.jobOffers == 2 && c.rng == restored.rng);
    assert(c.minute == 1035 && campaignResident(&c, MARKET_MARC));
    call(&c, NO_ROLL, (Press[]){OPEN, {PAD_B, 2, "> Marc Smith"}, CLOSE});
}

static void lines(void)
{
    // Each seed produces the indexed line draw after the two resident draws.
    static const uint32_t seeds[] = {11, 2, 4, 13, 6, 1, 3, 5, 7};
    for (int roll = 0; roll < 9; ++roll)
    {
        Campaign c;
        campaignInit(&c);
        c.rng = seeds[roll];
        campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_KNOW, .value = BEN});
        marketContact(&c.contacts, BEN)->known = 0;
        if (roll == 3)
            call(&c, roll, (Press[]){OPEN, RIGGLEY, {PAD_A, 2, "spricht gerade"}, CLOSE});
        else
            call(&c, roll, (Press[]){OPEN, RIGGLEY, {PAD_B, 1, "Entschuldigen Sie"}, CLOSE});
        assert(c.contacts.popularity == (roll == 3 ? 50 : 55));
    }
}

static void pages(void)
{
    Campaign c;
    campaignInit(&c);
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i) c.contacts.people[i].flags |= MARKET_KNOWS;
    // All 57 NPCs and hang-up fill nine pages. Even a stray knows bit
    // on Matt himself must not displace a contact or overflow the list.
    call(&c, NO_ROLL, (Press[]){OPEN, {PAD_RIGHT, 2, "> Paul O Conner"}, {PAD_LEFT, 1, "< 2/9 >"},
        {PAD_UP, 1, "< 1/9 >"}, {PAD_UP, 3, "> Lieber, doch nicht."}, {PAD_DOWN, 1, "< 9/9 >"},
        {PAD_UP, 3, "> Lieber, doch nicht."}, {PAD_A, 2, "> Pere Ubu"}, {PAD_A, 1, "geht niemand"}, CLOSE});
}

static void location(void)
{
    Campaign c;
    assert(passwordDecode("CJAE8BG56EBH2ASFEZAAKT", &c));
    for (unsigned i = 0; i < LONDON_COUNT; ++i)
        assert(!!(londonLocation(i)->actions & LONDON_PHONE) == (i == LONDON_ROOM));
    play(&c, (Press[]){{PAD_DOWN, 7, "Z Telefon"}, {PAD_A, 3, "> Ugley Dog Hotel"},
                       {PAD_Z, 7, "Y Reden"}, {PAD_B, 7, "Y Reden"},
                       {PAD_A, 2, "> Hotelzimmer"}, CLOSE});
    assert(here == LONDON_ROOM && c.minute == 905);
    c.phase = CAMPAIGN_FLIGHT;
    assert(!(campaignActions(&c, londonLocation(LONDON_ROOM)->actions) & LONDON_PHONE));
    play(&c, (Press[]){{PAD_Z, 9, "Reise sichern"}, {PAD_B, 9, "Reise sichern"}, {0}});
    assert(c.minute == 905);
}

int main(void)
{
    access();
    marc();
    lines();
    pages();
    location();
    puts("Hotel telephone: access, cancellation, Ben, busy, absent, Marc, paging and restore passed");
    return 0;
}
