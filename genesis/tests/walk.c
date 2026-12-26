// Host pad driver for the street loop, including the real chapter, shop and
// password code. Only the VDP, controller and floor browser are stubbed.
#include "walk.h"
#include "agency.h"
#include "conversation.h"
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

#ifndef IS_PAL_SYSTEM
#define IS_PAL_SYSTEM 0
#endif
enum { HZ = IS_PAL_SYSTEM ? 50 : 60 };

static const char *keys;
static char rows[10][41];
static unsigned short held, here;
static unsigned closed, frames;
static unsigned holdC, waited, warnings, arrivals, arrivalMinute, arrivalHour;
static uint16_t visitor;
static uint8_t benWhileWaiting;
static int inspected;
static const Campaign *current;
static int music;
static unsigned talkPages;
// '|' snapshots the active stop before playing the real return journey.
static Campaign stop;
static unsigned at;
static char screen[10][41];
#define HOME "AAB"              // Holland -> lobby -> room -> checkpoint
#define CAB "RRRRRRUA" HOME    // last taxi entry is Cancel, penultimate is Holland

typedef struct {
    const char *text, *buttons;
    unsigned minute, luthmilla, justin, popularity, offers;
} PubStep;
static const PubStep *pub;
static void pubStep(void);

void streetObserve(int active)
{
    assert(active != music && londonBuildingId(here));
    music = active;
}

void streetIllustration(unsigned short picture) { assert(picture); }
void streetInterior(unsigned short location, unsigned short knowledge)
{
    assert(knowledge <= 255 && londonBuildingId(location + 1));
    here = location;
}
void streetTimed(unsigned short picture, short ticks) { assert(picture && ticks); }
void streetStoryMusic(unsigned long scene) { assert(narrativeScene(scene)); }
void travelScene(unsigned short location)
{
    assert(location < LONDON_COUNT);
    here = location;
}

void panelClear(void)
{
    for (unsigned y = 0; y < 10; ++y) memset(rows[y], ' ', 40);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(x + strlen(text) <= 40 && y < 10 && (color == GOLD || color == PAPER));
    while (*text)
    {
        assert(rows[y][x] == ' ' && (unsigned char)*text >= 32 && (unsigned char)*text <= 129);
        rows[y][x++] = *text++;
    }
}

void panelShow(void)
{
    for (unsigned y = 0; y < 10; ++y) assert(!strstr(rows[y], "Besichtigen"));
    if (strstr(rows[0], "Thomas Groul"))
    {
        if (strstr(rows[1], "< 1/2 >")) talkPages |= 1;
        if (strstr(rows[1], "< 2/2 >")) talkPages |= 2;
        if (strstr(rows[1], "Ich habe gute Erfahrungen")) talkPages |= 4;
    }
    if (strstr(rows[1], "Wenn ich hier noch weiter herumstehe,"))
    {
        assert(waited == 16 && strstr(rows[0], "Matt Stuvysunt"));
        assert(strstr(rows[2], "wachse ich fr" UE "her oder sp" AE "ter an."));
        ++warnings;
    }
    const char *wait = strstr(rows[9], "Warten abbrechen");
    int arrival = strstr(rows[3], "Es ist wieder jemand gekommen.") != NULL;
    if (!wait && !arrival && !strstr(rows[9], "<> Info") && !strstr(rows[9], "A Fahren")) return;
    if (!wait && !arrival) assert(!!strstr(rows[9], "B Hotel") == (here == LONDON_ROOM));
    if (arrival)
    {
        assert(!warnings && (londonLocation(here)->actions & LONDON_WAIT));
        unsigned limit;
        assert(sscanf(rows[5], " Warten: %u/%u", &arrivalHour, &limit) == 2 && limit == 16);
        assert(arrivalHour == waited + 1 && arrivalHour <= 16);
        assert(strstr(rows[9], arrivalHour == 16 ? "A Weiter" : "C Weiter warten  B Anhalten"));
        assert(residentsHere(current, here, &visitor, 1) > 1);
        waited = arrivalHour;
        arrivalMinute = current->minute;
        ++arrivals;
    }
    else if (wait)
    {
        unsigned hour, limit;
        assert(londonLocation(here)->actions & LONDON_WAIT);
        assert(strstr(rows[9], "C loslassen: Warten abbrechen"));
        assert(sscanf(wait, "Warten abbrechen %u/%u", &hour, &limit) == 2);
        assert(limit == 16 && hour <= limit && (hour == 1 || hour == waited + 1));
        waited = hour;
        if (here == LONDON_HOTEL) benWhileWaiting = residentsLocation(current, 9844);
    }
    else if (here == LONDON_TOOLS)
    {
        assert(!campaignResident(current, MARKET_MARY));
        assert(residentsLocation(current, MARKET_MARY) == LONDON_TOOLS);
    }
    else if (marketDealer(here))
    {
        for (unsigned i = 0; i < MARKET_DEALERS; ++i)
        {
            const MarketDealer *d = &marketDealers[i];
            assert(!campaignResident(current, d->person));
            assert(residentsLocation(current, d->person) == d->location);
        }
    }
    char time[8];
    snprintf(time, sizeof time, "%02u:%02u", current->minute / 60, current->minute % 60);
    assert(!strncmp(rows[0] + 34, time, 5));
    int trade = 0;
    for (unsigned y = 2; y <= 7; ++y)
        if (strstr(rows[y], "Handel")) ++trade;
    assert(trade == agencyCanVisit(here));
    if (strstr(rows[8], "Geschlossen")) ++closed;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    assert(++frames < 20 * HZ);
    if (held == PAD_C && holdC)
    {
        --holdC;
        return held;
    }
    if (held == PAD_C && *keys == '+')
    {
        ++keys;
        return held = PAD_C | PAD_B;
    }
    if (held) return held = 0;
    if (!*keys && pub) pubStep();
    if (*keys == '|')
    {
        ++keys;
        at = here;
        stop = *current;
        memcpy(screen, rows, sizeof rows);
    }
    switch (*keys++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'L': return held = PAD_LEFT;
        case 'R': return held = PAD_RIGHT;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'S': return held = PAD_START;
        case 'X': return held = PAD_X;
        case 'Y': return held = PAD_Y;
        default: fprintf(stderr, "Unexpected prompt: %s / %s / %s\n", rows[0], rows[2], rows[9]); assert(0); return 0;
    }
}

void investigateInterior(unsigned long id, unsigned char knowledge)
{
    assert(id && id == londonBuildingId(here + 1));
    inspected = knowledge;
    assert(*keys++ == 'B');
    here = LONDON_NONE;
}

static void from(Campaign *c, unsigned start, const char *script)
{
    keys = script;
    inspected = -1;
    held = frames = closed = waited = warnings = 0;
    arrivals = arrivalMinute = arrivalHour = visitor = 0;
    benWhileWaiting = LONDON_NONE;
    here = at = LONDON_NONE;
    current = c;
    walkLondon(c, start);
    if (*keys) fprintf(stderr, "Unexpected return at %u: %s left in %s\n", here, keys, script);
    assert(!*keys && !music && !holdC);
    assert(here == LONDON_ROOM || here == LONDON_NONE || c->ending ||
           (here == 63 && c->phase == CAMPAIGN_SOUTH));
    assert(residentsValid(c));
}

static void play(Campaign *c, const char *script) { from(c, LONDON_ROOM, script); }

static Campaign justin(void)
{
    Campaign c;
    assert(passwordDecode("CJAE8BG56EBH2ASFEZAAKT", &c));
    assert(c.minute == 892 && c.day == 712897 && c.wallet.money == 129);
    return c;
}

// campaignCheckpoint builds compression defaults. Mark the opening letters
// and the post-kiosk phone call as read before returning to the room.
static void checkpoint(Campaign *c, uint32_t mask, int accepted)
{
    assert(campaignCheckpoint(c, mask, 0, CAMPAIGN_LONDON, 0, accepted));
    narrativeRecord(&c->history, 31457280UL);
    narrativeRecord(&c->history, 46399488UL);
    if (mask) narrativeRecord(&c->history, 25427968UL);
}

static void tanteEmma(void)
{
    Campaign c = justin();
    play(&c, "ADA" "DDDDA" "UABA" "DAA" "CCAB|DA" CAB);
    // Stop at Bobby, enter and leave before closing. A at 18:03 is free.
    assert(at == 12 && closed && strstr(screen[8], "18:00"));
    assert(stop.minute == 951 + 5 + 7 + 120);
    assert(c.minute == stop.minute + 5 + 20 + 8 + 3);
    assert(c.wallet.money == 129);
    assert(narrativeCount(&c.history, londonSceneId(11)) == 1);
    assert(narrativeCount(&c.history, londonSceneId(12)) == 2);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code));
    assert(passwordDecode(code, &c));
    assert(narrativeCount(&c.history, londonSceneId(11)) == 1);
    assert(narrativeCount(&c.history, londonSceneId(12)) == 2);
    assert(c.buildings[1].has && c.buildings[1].exactlyness == 10);
    assert(c.minute == 1119 && c.wallet.money == 129);
    printf("Back from Tante Emma at 18:39: %s\n", code);
}

static void inside(void)
{
    Campaign c = justin();
    play(&c, "ADADDDDA" "ADABUAB|DA" CAB);
    // Inside LOOK costs 19 minutes in addition to the five-minute entry
    // and seven-minute exit. It reveals only what was already known.
    assert(at == 12 && inspected == 0 && !c.buildings[1].has && stop.minute == 961);
    c = justin();
    c.minute = 330 - 38; // arrive at 05:30 and acknowledge thirteen reports
    assert(campaignCheck(&c, 509001, 15, 9840) == CAMPAIGN_NO_BUILDING);
    Campaign early = c;
    play(&early, "ADADDDDA" "UA" "AAAAAAAAAAA" "BA|UA" CAB);
    assert(stop.minute == 721 && early.buildings[1].exactlyness == 120);
    assert(campaignCheck(&early, 509001, 15, 9840) == CAMPAIGN_NO_KNOWLEDGE);
    play(&c, "ADADDDDA" "UA" "AAAAAAAAAAAA" "BA" "DADABUAB|DA" CAB);
    assert(at == 12 && inspected == 130 && stop.minute == 733 + 31);
    assert(c.buildings[1].exactlyness == 130);
    assert(campaignCheck(&c, 509001, 15, 9840) == CAMPAIGN_READY);
}

static void residentDraws(uint32_t *rng)
{
    gameDraw(rng, 57);
    gameDraw(rng, 57);
}

static void informationMenu(void)
{
    Campaign c = justin();
    uint32_t rng = c.rng;
    residentDraws(&rng);
    play(&c, "RABBB"); // general information and back to the hotel room
    assert(here == LONDON_ROOM && c.minute == 893 && c.rng == rng);
    play(&c, "ADADDDDA" "UABA" "LUUAARBBBB|UA" CAB); // two pages, one minute
    assert(at == 12 && stop.minute == 952 && strstr(screen[4], "> Beobachten"));
}

static void waiting(void)
{
    Campaign c = justin();
    holdC = HZ - 1;
    play(&c, "CB"); // release on the last frame before the repeat
    assert(here == LONDON_ROOM && waited == 1 && c.minute == 952 && !warnings);
    holdC = HZ;
    play(&c, "DC+RBB"); // B while holding C stops; Information retains the exit
    assert(here == LONDON_ROOM && waited == 2 && c.minute == 1073 && !warnings);
    assert(strstr(rows[3], "> Ugley Dog Hotel"));

    c = justin();
    Campaign expected = c;
    for (unsigned i = 0; i < 16; ++i) campaignAdvance(&expected, 60);
    holdC = 17 * HZ; // holding through Matt's thought cannot start a second wait
    play(&c, "CAB");
    assert(here == LONDON_ROOM && waited == 16 && warnings == 1);
    assert(c.day == 712898 && c.minute == 412 && c.wallet.money == 129);
    assert(c.rng == expected.rng && !memcmp(c.placements, expected.placements, sizeof c.placements));
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    assert(c.day == 712898 && c.minute == 412);
    assert(c.rng == expected.rng && !memcmp(c.placements, expected.placements, sizeof c.placements));

    c = justin();
    c.minute = 1141 - 38; // Watling at 19:01. Wait at Mary's door until 08:01.
    holdC = 12 * HZ;
    play(&c, "ADARDDADD" "CAB|ADA" CAB);
    assert(at == LONDON_TOOLS && closed && waited == 13 && !warnings);
    assert(c.day == 712898 && stop.minute == 489 && c.minute == 535);
    c = justin();
    play(&c, "ADACRL|BA" HOME); // C in the taxi leaves paging and the clock alone
    assert(at == LONDON_TAXI && !waited && stop.minute == 910 && c.minute == 941);
}

static void visitors(void)
{
    // Two journeys, then wait at Fat Man's from 10:00. This seed draws
    // (9812,9853), (9840,9834), (9840,9858) on the first three hours.
    // Justin comes at noon and leaves for the Walrus at 13:00.
    Campaign start = justin();
    start.minute = 600 - 18;
    start.rng = 66670;
    Campaign c = start;
    holdC = 2 * HZ; // holding C through the arrival can't skip it
    play(&c, "AUUA" "CBB|A" HOME); // stop with B; another B stays in the pub
    assert(at == LONDON_PUB && waited == 2 && arrivals == 1 && !warnings);
    assert(arrivalMinute == 720 && arrivalHour == 2 && stop.minute == 720 && visitor == 9840);
    assert(c.minute == 720 + 15 + 8 + 3);
    uint16_t ids[2];
    assert(residentsHere(&stop, at, ids, 2) == 2 && ids[0] == 9845 && ids[1] == 9840);
    uint32_t rng = stop.rng;
    c = start;
    holdC = HZ;
    play(&c, "AUUA" "CA|A" HOME); // A also stops, without taking the selected exit
    assert(at == LONDON_PUB && waited == 2 && arrivals == 1 && stop.minute == 720 && stop.rng == rng);
    c = start;
    play(&c, "AUUA" "CC|A" HOME); // two taps: each wait starts with no previous count
    assert(at == LONDON_PUB && waited == 1 && !arrivals && stop.minute == 720 && stop.rng == rng);
    assert(residentsLocation(&stop, 9840) == LONDON_PUB);
    c = start;
    holdC = HZ;
    play(&c, "AUUA" "CC|A" HOME); // a fresh C resumes the same wait
    assert(at == LONDON_PUB && waited == 3 && arrivals == 1 && arrivalMinute == 720);
    assert(stop.minute == 780 && residentsLocation(&stop, 9840) == LONDON_WALRUS);
    assert(residentsHere(&stop, at, ids, 2) == 1 && ids[0] == 9845);
    assert(gameDraw(&rng, 57) + 9802 == 9840 && gameDraw(&rng, 57) + 9802 == 9858);
    assert(stop.rng == rng);

    // At 23:00 start a 16-hour wait. Dan arrives on the last hour:
    // NEW_PEOPLE must precede WURZEL_SEPP, with no option for hour 17.
    c = start;
    c.minute = 1380 - 18;
    c.rng = 63410;
    holdC = 15 * HZ;
    play(&c, "AUUA" "CAA|A" HOME);
    assert(at == LONDON_PUB && waited == 16 && arrivals == 1 && warnings == 1);
    assert(arrivalHour == 16 && visitor == 9821 && arrivalMinute == 900);
    assert(stop.minute == 900 && c.day == 712898);

    // Ben is allowed to leave the hotel during the hour. The next
    // standard action menu puts him back, with no first-hour notice.
    c = start;
    c.minute = 1320 - 10;
    c.rng = 7;
    play(&c, "DA" "CB|AB");
    assert(at == LONDON_HOTEL && waited == 1 && !arrivals && stop.minute == 1380);
    assert(benWhileWaiting == LONDON_HOLLAND && residentsLocation(&stop, 9844) == LONDON_HOTEL);
    printf("Residents %u Hz: stop, continue, departure, host return and overnight limit passed\n", HZ);
}

static void pubPassword(void)
{
    Campaign restored;
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(current, code) && passwordDecode(code, &restored));
    assert(current->day == restored.day && current->minute == restored.minute);
    assert(current->rng == restored.rng);
    assert(!memcmp(&current->contacts, &restored.contacts, sizeof restored.contacts));
    assert(!memcmp(current->placements, restored.placements, sizeof restored.placements));
}

// Check the visible panel and campaign before the next button edge. Keeping
// one walk open avoids a hotel return and two extra journeys between talks.
static void pubStep(void)
{
    const PubStep *s = pub++;
    unsigned row = 0;
    while (row < 10 && !strstr(rows[row], s->text)) ++row;
    if (row == 10)
    {
        fprintf(stderr, "Expected '%s' at minute %u, saw:\n", s->text, current->minute);
        for (unsigned y = 0; y < 10; ++y) fprintf(stderr, "%s\n", rows[y]);
        assert(0);
    }
    assert(here == LONDON_PUB && current->minute == s->minute);
    const MarketContacts *m = &current->contacts;
    const MarketContact *l = &m->people[9842 - MARKET_MATT];
    const MarketContact *j = &m->people[9840 - MARKET_MATT];
    assert(m->popularity == s->popularity && m->jobOffers == s->offers);
    assert(l->known == s->luthmilla && j->known == s->justin);
    // On this route the first greetings are the steps at 55 and 65.
    // Only the second offer gives Matt a file and removes the Job option.
    assert(l->flags == (s->popularity >= 55 ? MARKET_KNOWS : 0));
    unsigned flags = s->offers == 2 ? MARKET_FILE | MARKET_JOIN : MARKET_JOB;
    if (s->popularity >= 65) flags |= MARKET_KNOWS;
    assert(j->flags == flags);
    if (!strncmp(s->text, "17:", 3)) // street clock
    {
        uint16_t ids[3];
        assert(row == 0 && strstr(rows[9], "<> Info") && !strstr(rows[9], "B Hotel"));
        assert(residentsHere(current, here, ids, 3) == 3);
        assert(ids[0] == 9845 && ids[1] == 9840 && ids[2] == 9842);
        assert(strstr(rows[7], "X Umsehen") && strstr(rows[7], "Y Reden"));
        pubPassword();
    }
    else if (!strcmp(s->text, "> Richard Doil"))
    {
        assert(row == 2);
        assert(strstr(rows[row+1], "Justin White") && strstr(rows[row+2], "Luthmilla Nervesaw"));
        assert(strstr(rows[row+3], s->minute == 1020 ? "Genug gesehen." : "...doch nicht!"));
    }
    else if (!strcmp(s->text, "Sympathie") || !strcmp(s->text, "Autos"))
    {
        assert(strstr(rows[2], "Justin White"));
        assert(strstr(rows[row], !strcmp(s->text, "Sympathie") ? " 24 " : " 110 "));
    }
    keys = s->buttons;
    if (!pub->text) pub = NULL;
}

static void pubConversations(void)
{
    // German Profi desktop "before": the sympathy scores are independent
    // of acquaintance and file ownership.
    static const PubStep steps[] = {
        // Text, next buttons, minute, Luthmilla, Justin, Matt's popularity, offers.
        {"17:00",                     "XA",      1020,  50, 20, 50, 0},
        {"Scheint mir ein sehr",      "ADA",     1020,  50, 20, 50, 0},
        {"> Richard Doil",            "DDA",     1020,  50, 20, 50, 0},
        {"Die Tatsache, dass",        "AUA",     1020,  50, 20, 50, 0},
        {"Justin scheint",            "ADDA",    1020,  50, 20, 50, 0},
        {"> Umgebung",                "DDA",     1020,  50, 20, 50, 0},
        {"17:01",                     "Y",       1021,  50, 20, 50, 0},
        {"> Richard Doil",            "DDD",     1021,  50, 20, 50, 0},
        {"> ...doch nicht!",          "A",       1021,  50, 20, 50, 0},

        // Police, England, Polen, Bierut, Bye. The second Polen cannot
        // lower sympathy, and acquaintance alone still shows the prose.
        {"17:08",                     "YDDA",    1028,  50, 20, 50, 0},
        {"Meine Name ist Nervesaw",   "ADDA",    1028,  50, 20, 55, 0},
        {"Nein. Ich bin unbescholten.", "AA",    1028,  50, 20, 55, 0},
        {"Ein furchtbares Land",      "AA",      1028,  50, 20, 55, 0},
        {"Zugegeben: In Polen",       "AA",      1028, 100, 20, 55, 0},
        {"Bierut ist einer",          "A",       1028, 200, 20, 55, 0},
        {"biete Ihnen 2000 Pfund",    "ADA",     1028, 200, 20, 55, 0},
        {"17:15",                     "YDDA",    1035, 200, 20, 55, 0},
        {"Guten Tag Mr. Stuvyvsandd", "ADA",     1035, 200, 20, 60, 0},
        {"Zugegeben: In Polen",       "AB",      1035, 200, 20, 60, 0},
        {"17:22",                     "XDADDA",  1042, 200, 20, 60, 0},
        {"Die Tatsache, dass",        "ABB",     1042, 200, 20, 60, 0},

        // Blues, Jack Motart, occupation, police, experience, then decline
        // for three. On the next visit accept for two and inspect the file.
        {"17:23",                     "YDA",     1043, 200, 20, 60, 0},
        {"Free your mind",            "AA",      1043, 200, 20, 65, 0},
        {"aber Jack Motart",          "AA",      1043, 200, 30, 65, 0},
        {"Ein sehr netter Kerl",      "ADA",     1043, 200, 30, 65, 0},
        {"Ich bin Hausfrau.",         "ADDA",    1043, 200, 30, 65, 0},
        {"Nein. Ich bin unbescholten.", "ADDDA", 1043, 200, 30, 65, 0},
        {"Ich kenne mich mit Autos",  "AA",      1043, 200, 30, 65, 0},
        {"Wir sind zu viert.",        "DA",      1043, 200, 30, 65, 0},
        {"29 Prozent",                "AD",      1043, 200, 30, 65, 0},
        {"> Das ist eindeutig zuviel.", "A",     1043, 200, 30, 65, 0},
        {"Das war mein Angebot.",     "A",       1043, 200, 24, 75, 1},
        {"> Ich h" AE "tte da einen Job", "DDDDA", 1043, 200, 24, 75, 1},
        {"17:30",                     "YDA",     1050, 200, 24, 75, 1},
        {"Mr. Stuvysunt! Freut mich", "AA",      1050, 200, 24, 80, 1},
        {"> Wir sind zu zweit.",      "A",       1050, 200, 24, 80, 1},
        {"47 Prozent",                "A",       1050, 200, 24, 80, 1},
        {"> Ok, ich melde mich",      "A",       1050, 200, 24, 80, 1},
        {"> Beruf?",                  "DDDA",    1050, 200, 24, 90, 2},
        {"17:37",                     "XDADA",   1057, 200, 24, 90, 2},
        {"Sympathie",                 "R",       1057, 200, 24, 90, 2},
        {"Autos",                     "BBB",     1057, 200, 24, 90, 2},
        {"17:38",                     "A" HOME,  1058, 200, 24, 90, 2},
        {0}
    };
    Campaign c;
    checkpoint(&c, 1, 1);
    narrativeRecord(&c.history, 25165824UL); // sailor interruption already seen
    assert(campaignResident(&c, 9842) && campaignResident(&c, 9840));
    c.day = 712890;
    c.minute = 882;
    c.rng = 731; // second hour at the pub draws Luthmilla, then Justin
    holdC = HZ;
    pub = steps;
    play(&c, "AUUA" "CB");
    assert(!pub && arrivalHour == 2 && arrivalMinute == 1020 && visitor == 9840);
    assert(c.day == 712890 && c.minute == 1058 + 26);
    printf("Pub %u Hz: Look, Luthmilla, Justin, offers, profile and passwords passed\n", HZ);
}

static void pagedQuestions(void)
{
    Campaign c;
    campaignInit(&c);
    current = &c;
    here = LONDON_WALRUS;
    assert(residentsPlace(&c, 9819, here));
    // Five topics, four standard questions (one wraps) and Bye. Change
    // pages both ways, wrap to Bye, back up to experience, then leave.
    held = frames = talkPages = 0;
    keys = "AARLUUAAB";
    conversationTalk(&c, here);
    assert(!*keys && talkPages == 7 && c.minute == 550);
    assert(c.contacts.popularity == 55 && !c.contacts.jobOffers);
    assert(marketContact(&c.contacts, 9819)->flags == (MARKET_JOB | MARKET_KNOWS));
}

static void taxi(void)
{
    Campaign c = justin();
    play(&c, "ADA" "UA" "B|" HOME); // ...doch nicht! returns to the departure point
    assert(at == LONDON_HOLLAND && stop.minute == 930 && c.minute == 941);
    Campaign cancelled = justin();
    play(&cancelled, "ADABA" HOME);
    assert(!memcmp(&c, &cancelled, sizeof c));
    play(&c, "ADA" "RLDDAS" "UABA|DADA" CAB); // taxi to Highgate, walk to grave
    assert(at == 23 && stop.buildings[6].exactlyness == 27 && stop.minute == 1140);
    unsigned before = c.minute;
    play(&c, "ADA" "DDDDADA" "A|DA" CAB); // driver remembers last choice
    assert(at == 12 && stop.minute == before + 38 + 5 + 20);
    play(&c, "ADA" "A|AA" HOME); // first stop is Postzug
    assert(at == LONDON_TRAIN && strstr(screen[3], "Beobachten"));
}

static void observe(void)
{
    Campaign c = justin();
    uint32_t rng = c.rng;
    // Each journey charges two resident draws before the interrupt scan.
    for (unsigned i = 0; i < 3; ++i)
    {
        residentDraws(&rng);
        for (unsigned j = 0; j < 52; ++j) gameDraw(&rng, 255);
    }
    // Search advances before the first twenty rolls. The matching line
    // needs no advance; the last Bobby roll precedes the final minute.
    unsigned strike = 0;
    for (unsigned i = 0; i < 20; ++i)
    {
        residentDraws(&rng);
        strike += gameDraw(&rng, 6) == 1;
    }
    strike += gameDraw(&rng, 6) == 1;
    strike += gameDraw(&rng, 6) == 1;
    residentDraws(&rng);
    play(&c, "ADADDDDA" "UA" "BA|UA" CAB);
    // At 15:30 the next scheduled event is the 15:50 Bobby. Acknowledging
    // it with B ends the watch one minute later. No flat hour or map charge.
    const CampaignBuilding *info = campaignBuilding(&c, 509001);
    assert(stop.minute == 951 && info->has && info->exactlyness == 10);
    assert(info->strike == strike && stop.rng == rng);
    char code[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    assert(c.minute == 987 && info->exactlyness == 10 && info->has);
    printf("Back from Tante Emma at 16:27: %s\n", code);
    c = justin();
    play(&c, "ADADDDDA" "UA" "CAA|UA" CAB);
    assert(c.day == 712898 && stop.minute == 950 && info->exactlyness == 255 && info->strike);
    assert(passwordEncode(&c, code) && passwordDecode(code, &c));
    printf("Tante Emma after 24 hours: %s\n", code);
}

static void restoreTrade(void)
{
    Campaign c = justin(), restored;
    play(&c, "ADADDDDA" "UA" "BAUA" CAB);
    campaignRetain(&c, 9602, 190);
    char code[PASSWORD_MAX+1], after[PASSWORD_MAX+1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &restored));
    for (int i = 0; i < 2; ++i)
    {
        Campaign *run = i ? &restored : &c;
        // Interrupt selection at Maloya and one cash offer. Extra browsing
        // after the restore must leave Matt with the same sale and next roll.
        unsigned before = run->minute;
        play(run, i ? "ADDDADA" "AA" "DAAA" "BUA" HOME : "ADDDADA" "DAAA" "BUA" HOME);
        assert(!run->loot[2] && run->wallet.money > 129);
        assert(run->minute == before + 10 + 8 + 11 + 14 + 8 + 3);
        assert(narrativeCount(&run->history, londonSceneId(LONDON_MALOYA)) == 1);
    }
    assert(passwordEncode(&c, code) && passwordEncode(&restored, after) && !strcmp(code, after));
    assert(gameDraw(&c.rng, 255) == gameDraw(&restored.rng, 255) && c.rng == restored.rng);
}

static void shops(void)
{
    Campaign c = justin();
    play(&c, "ADA" "RDDA" "DDA" "CDAB" "UAB|DA" CAB);
    // C is ignored inside the shop. B from Handel resumes in the shop,
    // leaving then costs seven minutes in addition to the session's nine.
    assert(at == LONDON_WATLING && stop.minute == 954 && c.wallet.money == 129);
    assert(campaignResident(&c, MARKET_MARY));
    assert(marketContact(&c.contacts, MARKET_MARY)->flags & MARKET_KNOWS);
    assert(narrativeCount(&c.history, londonSceneId(LONDON_TOOLS)) == 1);
    c.minute = 1140 - 38; // open at departure, closed when Matt arrives
    play(&c, "ADA" "RDDA" "DDAB|ADA" CAB);
    assert(at == LONDON_TOOLS && stop.minute == 1148);
    c.minute = 1141 - 38;
    play(&c, "ADA" "RDDA" "DDA" "CCCCCCCCCCCCC" "AB|ADA" CAB);
    assert(closed && at == LONDON_TOOLS && stop.minute == 489 && c.day == 712898);
    assert(campaignResident(&c, MARKET_MARY));

    // Entering the shop places the shopkeeper before Handel. Info's
    // minute draws Mary, who must remain at work. Only leaving restores roaming.
    c = justin();
    c.rng = 37;
    assert(residentsPlace(&c, MARKET_MARY, LONDON_WALRUS));
    play(&c, "ADARDDADDA" "RBB|ADA" CAB);
    assert(at == LONDON_TOOLS && stop.minute == 939 && campaignResident(&c, MARKET_MARY));
    assert(!campaignResident(&stop, MARKET_MARY) && residentsLocation(&stop, MARKET_MARY) == LONDON_TOOLS);
    c = justin();
    play(&c, "ADDDA" "B|A" HOME);
    assert(at == LONDON_MALOYA);
    for (unsigned i = 0; i < MARKET_DEALERS; ++i)
        assert(campaignResident(&c, marketDealers[i].person));
}

static void restrictions(void)
{
    Campaign c;
    checkpoint(&c, 63, 1);
    narrativeRecord(&c.history, 36700160UL); // hotel present already received
    narrativeRecord(&c.history, NARRATIVE_FREE_RIDE); // skip the first cab greeting
    for (unsigned plans = 0; plans <= 1; ++plans)
    {
        if (plans)
        {
            campaignRetain(&c, CAMPAIGN_DOCUMENT, 0);
            assert(campaignHotel(&c) & CAMPAIGN_PALACE_PLANS);
        }
        Campaign walk = c, visit = c;
        play(&walk, "ADAA" "U|UA" CAB);
        play(&visit, "ADAA" "UAAB|UA" CAB); // Palace guard refuses
        assert(at == 79 && strstr(screen[4], "Beobachten") && !music);
        assert(campaignBuilding(&visit, 509107)->has == plans);
        assert(!memcmp(&visit, &walk, sizeof visit));
    }
    checkpoint(&c, 1 | (1UL << 24), 1);
    play(&c, "AUAUAB|AA" HOME); // completed Postzug still reachable on foot
    assert(at == LONDON_TRAIN && !strstr(screen[3], "Beobachten"));
    checkpoint(&c, 0, 0);
    play(&c, "AUAUAB|AA" HOME); // Postzug on foot before it unlocks
    assert(at == LONDON_TRAIN && strstr(screen[3], "Beobachten"));
    unsigned before = c.minute;
    play(&c, "ADA" "BAAA|BA" HOME); // B cannot skip the first ticket
    assert(stop.minute == before + 28 && at == LONDON_TAXI);
    assert(narrativeCount(&c.history, NARRATIVE_FREE_RIDE) == 1);
    assert(marketContact(&c.contacts, 9821)->flags & MARKET_KNOWS);

    c = justin();
    play(&c, "B");
    assert(c.minute == 892 && here == LONDON_ROOM);
    c.phase = CAMPAIGN_FLIGHT;
    play(&c, "XYRL|B");
    assert(!strstr(screen[9], "Info") && !strstr(screen[7], "Reden") &&
           !strstr(screen[7], "Umsehen") && !strstr(screen[7], "Telefon"));
    assert(c.minute == 892 && here == LONDON_ROOM);
    c.phase = CAMPAIGN_LONDON;
    ++c.burglaries;
    play(&c, "");
    --c.burglaries;
    c.ending = CAMPAIGN_PRISON;
    play(&c, "");
    assert(c.minute == 892);
}

static void interrupts(void)
{
    Campaign c;
    checkpoint(&c, 31, 1);
    narrativeRecord(&c.history, NARRATIVE_FREE_RIDE);
    assert(campaignScene(&c, 31981568, LONDON_ROOM, 0) == LONDON_ROOM);
    c.minute = 600;
    play(&c, "ADDDA" "AB|" HOME); // Maloya turns Matt away; no Handel or normal exit time
    assert(at == LONDON_HOLLAND && stop.minute == 600 + 10 + 8 + 21);
    assert(narrativeCount(&c.history, 28049408) == 1);
    assert(!narrativeCount(&c.history, londonSceneId(LONDON_MALOYA)));
    unsigned before = c.minute;
    play(&c, "ADDDA" "B|" HOME); // cancelling the speech also bars entry
    assert(at == LONDON_HOLLAND && stop.minute == before + 18 && narrativeCount(&c.history, 28049408) == 1);
    before = c.minute;
    narrativeRecord(&c.history, 35127296UL); // isolate the flat visit from the later dream
    play(&c, "ADAA" "A" "AAAAAAAAA" "AB|DA" CAB); // Lisson Grove -> Sabien -> Lisson, then locked
    assert(at == 61 && closed && stop.minute == before + 38 + 33 + 187);
    assert(narrativeCount(&c.history, 32243712) == 1);
    assert(narrativeCount(&c.history, londonSceneId(61)) == 2);
    assert(!narrativeCount(&c.history, londonSceneId(62)));
}

// Start at the ninth result's room menu. Use the actual street, taxi and
// scene handlers with the SDL route's one-hour wait and both taxi lists.
static void flight(void)
{
    for (unsigned love = 0; love <= 1; ++love)
    {
        Campaign c;
        assert(campaignCheckpoint(&c, 0x1ff, 0, CAMPAIGN_FLIGHT, love, 1));
        c.choices.briggs = 1;
        c.minute = 559;
        c.day = 713518;
        marketSet(&c.shop.owned, 10, 1);
        narrativeRecord(&c.history, NARRATIVE_FREE_RIDE);
        narrativeRecord(&c.history, NARRATIVE_DANNER);
        narrativeRecord(&c.history, NARRATIVE_SAILOR);
        if (love) narrativeRecord(&c.history, 39059456UL);
        char code[PASSWORD_MAX+1];
        assert(passwordEncode(&c, code) && passwordDecode(code, &c));
        // Walk to Holland, take the taxi to Cars & Vans and open the
        // parking gate. With Sabien, take a second taxi and enter her flat.
        if (love) play(&c, "CA" "CC" "DADA" "|UAC" "DAUAA" "CCDAC");
        else play(&c, "CA" "C" "DAA" "|UACCB");
        assert(at == LONDON_CARS && stop.minute == 663 + 2 * love);
        assert(marketHas(&stop.shop.owned, 10) && !marketHas(&c.shop.owned, 10));
        assert(narrativeCount(&c.history, 40108032UL) == 1);
        if (love)
            assert(c.ending == CAMPAIGN_FAMILY && c.choices.confession == 2 && c.minute == 766);
        else
            assert(c.phase == CAMPAIGN_SOUTH && c.southStarted && !c.southMinutes);
    }
    printf("E1 %u Hz: wait, taxi, explosion, Southampton and retirement passed\n", HZ);
}

static void continuing(void)
{
    // B6 Justin/Maloya kiosk, including the first taxi greeting. A closed
    // door and B leave Matt at the facade. The cab remembers Tante Emma.
    static const char code[] =
        "GJAHCH5HBRFAKAANSDNBECE2E2W43HBJFJKLPQEAKZBJ5WV6NK8AEBKF2ALUAFRC"
        "BPY5VUSX3GKSE4EKBPNQL6TV4XGHRPVLTM2GSDKQGUK2RAYJ";
    Campaign c, restored;
    assert(passwordDecode(code, &c) && c.minute == 901);
    play(&c, "ADAAAA" "DDDDA" "UABADAACCA" "B|DA" "RRUA" HOME);
    assert(at == 12 && stop.minute == 1083 && closed && c.minute == 1119);
    assert(narrativeCount(&c.history, NARRATIVE_FREE_RIDE) == 1);
    assert(c.buildings[1].exactlyness == 10 && c.buildings[1].has);
    char password[PASSWORD_MAX+1];
    assert(passwordEncode(&c, password) && passwordDecode(password, &restored));
    assert(restored.minute == c.minute && restored.rng == c.rng);
    assert(!memcmp(&c.history, &restored.history, sizeof c.history));
    printf("B8 %u Hz: Tante Emma 18:39, RNG %08lx, %zu characters\n",
           HZ, (unsigned long)c.rng, strlen(password));

    // A job can end at Victoria. The first menu is already there.
    from(&restored, LONDON_STATION, "B|A" HOME);
    assert(at == LONDON_STATION && stop.minute == 1119 && restored.minute == 1150);

    // Cancel before confirming at the police station, retry the question,
    // then press B after committing. The fourth answer and badge survive.
    checkpoint(&c, 0, 0);
    narrativeRecord(&c.history, NARRATIVE_FREE_RIDE);
    c.minute = 600;
    from(&c, LONDON_WATLING, "DDDAB|A" "DDDABAA" "DA" CAB);
    assert(at == LONDON_POLICE && stop.minute == 608 && !stop.choices.gludo && !stop.identityCard);
    assert(c.minute == 600 + 8 + 27 + 8 + 20 + 8 + 3);
    assert(c.identityCard && c.choices.gludo == 4 && narrativeCount(&c.history, NARRATIVE_GLUDO) == 1);
    assert(passwordEncode(&c, password) && passwordDecode(password, &restored));
    assert(restored.identityCard && restored.choices.gludo == 4);

    // The V1 Baker Street checkpoint has no badge. Gludo's scene returns
    // to Watling. After the raid the police stop must run Dart immediately.
    assert(passwordDecode("DJAKBPAE7WCXDLJCRSFALKQAJKAG53ACUMALEA98N7F2ABH", &c));
    play(&c, "ADAUUUUA" "DDDA" "AAAAAAAAAAAAAAAA" "UA" "AAADABBB" "ADABB|A" "DARRUA" HOME);
    assert(at == LONDON_POLICE && stop.minute == 666 && c.minute == 710);
    assert(c.choices.raid == 2 && c.choices.dart == 2 && !c.ending);
    assert(narrativeCount(&c.history, 27000832UL) == 1 && narrativeCount(&c.history, 31195136UL) == 1);
    assert(passwordEncode(&c, password) && passwordDecode(password, &restored));
    assert(restored.choices.raid == 2 && restored.choices.dart == 2);
}

int main(void)
{
    continuing();
    tanteEmma();
    inside();
    informationMenu();
    waiting();
    visitors();
    pubConversations();
    pagedQuestions();
    observe();
    restoreTrade();
    taxi();
    shops();
    restrictions();
    interrupts();
    flight();
    puts("London streets: walking, waiting, taxi, observation, trade and campaign gates passed");
    return 0;
}
