// German Profi PlayStory routes. No synthesized history, clock, rewards or RNG.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "opening_events.h"
#include "observation.h"
#include "panel.h"
#include "password.h"
#include "residents.h"
#include "travel.h"

static Campaign c;
static unsigned here, previous, backdrop, presentations;
static int trace, logging, controller;
static const char *answers;
static char rows[10][41];
static unsigned held, frames, prompts, notices, sheets, cancelled, accepted;
static unsigned count(unsigned code) { return narrativeCount(&c.history, (uint32_t)code << 18); }
static unsigned flags(unsigned person) { return marketContact(&c.contacts, person)->flags; }
static int has(unsigned item) { return marketHas(&c.shop.owned, item); }

void travelScene(unsigned short location) { backdrop = location; }
void streetIllustration(unsigned short picture) { assert(picture == 170); }
void panelClear(void) { memset(rows, 0, sizeof rows); }
void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    assert(y < 10 && x + strlen(s) <= 40 && (color == PAPER || color == GOLD));
    strcpy(rows[y] + x, s);
}
void panelShow(void)
{
    if (strstr(rows[4] + 3, "Noch keine")) ++notices;
    if (!strcmp(rows[0] + 1, "Eigene Autos"))
    {
        assert(!has(15) && !strcmp(rows[2] + 3, marketCar(15)->name));
        ++sheets;
    }
    if (!strncmp(rows[0] + 1, "Geb", 3))
    {
        if (sheets == 2) assert(!strcmp(rows[3] + 36, "255") && !strcmp(rows[4] + 38, "5"));
        ++sheets;
    }
}
unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    assert(++frames < 2000);
    if (held) return held = 0;
    if (controller)
    {
        // Back out of the first greeting; then confirm the reservation,
        // cancel at the name once, select Goldberg, and reconsider Briggs.
        if (!strncmp(rows[1] + 3, "Ich habe ein Zimmer", 19) && !prompts++) return held = PAD_B;
        if (!strcmp(rows[1] + 3, "Matt Stuvysunt"))
        {
            assert(c.choices.hotel == 1 && !c.choices.name);
            if (!cancelled++) return held = PAD_B;
            if (rows[1][1] == '>') return held = PAD_DOWN;
        }
        if (!strncmp(rows[1] + 3, "Na dann", 7))
        {
            assert(!c.choices.briggs && !count(92));
            if (cancelled++ == 3) return held = PAD_B;
        }
        if (!strncmp(rows[1] + 1, "Freut mich!", 11))
        {
            assert(c.choices.briggs == 1 && c.wallet.money == 18 && !has(15));
            if (!accepted++) return held = PAD_B;
        }
    }
    return held = PAD_A;
}

static void state(const char *tag, unsigned loc, unsigned code)
{
    if (!logging) return;
    const CampaignBuilding *k = campaignBuilding(&c, 509000);
    printf("%s %u %u %u %u %u %08x %u %u %d %u %u %u %u %u %u\n", tag, loc, code,
           (unsigned)c.day, c.minute, (unsigned)c.wallet.money, (unsigned)c.rng, c.room,
           c.identityCard, has(15), k->has, k->exactlyness, k->strike,
           (unsigned)c.loot[9634 - MARKET_LOOT], c.burglaries, has(9510));
}

static int show(void *context, const NarrativeEvent *e)
{
    assert(context == &c);
    if (e->kind == NARRATIVE_VISIT)
    {
        backdrop = e->value;
        if (backdrop == 60)
        {
            assert(c.choices.briggs == 2 && !c.choices.monastery && !count(92));
            assert(c.minute == 1420 && c.rng == 0xa184465d);
        }
    }
    else if (e->kind == NARRATIVE_PICTURE)
        assert(e->value == 170 && backdrop == LONDON_PUB && c.choices.briggs == 2);
    else if (e->kind == NARRATIVE_DONE)
    {
        state("done", backdrop, e->value >> 18);
        if (logging)
        {
            printf("taxis");
            for (unsigned i = 0; i < LONDON_COUNT; ++i) if (campaignTaxi(&c, i)) printf(" %u", i);
            puts("");
        }
    }
    else if (e->kind == NARRATIVE_PRESENT)
    {
        assert(e->value == (presentations++ ? 509000 : 15));
        assert(c.choices.briggs == 1 && c.buildings[0].has && !has(15));
        if (logging) printf("sheet %u\n", (unsigned)e->value);
    }
    else
    {
        assert(e->text && e->text->key && e->text->portrait);
        if (logging) printf("say %u %u %u %s\n", backdrop, c.minute, e->text->portrait, e->text->key);
        if (e->kind == NARRATIVE_CHOICE)
        {
            assert(*answers);
            int choice = *answers++;
            if (choice == 'b') return -1;
            assert(choice >= '0' && choice - '0' < e->text->choices);
            return choice - '0';
        }
    }
    return 0;
}

static void arrive(unsigned to)
{
    here = controller ? openingArrive(&c, to) : openingEvents(&c, to, show, &c);
    if (c.ending) { assert(here == LONDON_NONE); return; }
    assert(here < LONDON_COUNT);
    state("begin", here, londonSceneId(here) >> 18);
    residentsShop(&c, here, 1);
    residentsMenu(&c, here);
    if (logging && here == LONDON_PUB)
    {
        uint16_t people[MARKET_PEOPLE];
        unsigned n = residentsHere(&c, here, people, MARKET_PEOPLE);
        printf("pub");
        for (unsigned i = 0; i < n; ++i) printf(" %s", marketPerson(people[i])->name);
        puts("");
    }
}

static void start(const char *name, const char *choices)
{
    campaignInit(&c);
    logging = trace && name;
    if (logging) printf("case %s\n", name);
    answers = choices;
    previous = LONDON_NONE;
    presentations = 0;
    arrive(LONDON_STATION);
    assert(here == 58 && c.minute == 550 && c.rng == 0x7b13a768 && count(85) && !count(82));
}

static void go(unsigned to)
{
    if (here == LONDON_TAXI)
    {
        if (to == LONDON_NONE) to = previous;
        else assert(campaignTaxi(&c, to));
    }
    else assert(londonCanGo(here, to, c.minute));
    residentsShop(&c, here, 0);
    narrativeRecord(&c.history, londonSceneId(here));
    campaignAdvance(&c, londonLocation(here)->minutes);
    previous = here;
    arrive(to);
}

static void save(void)
{
    Campaign restored;
    char code[PASSWORD_MAX + 1], again[PASSWORD_MAX + 1];
    assert(passwordEncode(&c, code) && passwordDecode(code, &restored));
    assert(passwordEncode(&restored, again) && !strcmp(code, again));
    assert(!memcmp(&c.choices, &restored.choices, sizeof c.choices));
    assert(!memcmp(&c.history, &restored.history, sizeof c.history));
    assert(!memcmp(c.placements, restored.placements, sizeof c.placements));
    assert(!memcmp(c.taxi, restored.taxi, sizeof c.taxi));
    assert(!memcmp(c.loot, restored.loot, sizeof c.loot));
    assert(c.rng == restored.rng && c.minute == restored.minute && c.day == restored.day);
    c = restored;
}

static void finish(unsigned where, unsigned minute, uint32_t rng)
{
    assert(!*answers && here == where && c.minute == minute && c.rng == rng);
    assert(presentations == (c.choices.briggs == 1 ? 2u : 0u));
    assert(count(92) == 1 && campaignTaxi(&c, 68) && campaignTaxi(&c, 10));
    assert(residentsValid(&c));
    if (logging)
    {
        state("final", c.ending ? 60 : here, c.ending ? 173 : londonSceneId(here) >> 18);
        static const unsigned people[] = {9844, 9821, 9822, 9817, 9805, 9825, 9814};
        printf("contacts");
        for (unsigned i = 0; i < sizeof people / sizeof *people; ++i)
            printf(" %u", !!(flags(people[i]) & MARKET_KNOWS));
        printf(" %u %u\nhistory", !!(flags(9814) & MARKET_JOIN), !!(flags(9814) & MARKET_CREW));
        for (unsigned i = 0; i < NARRATIVE_SCENES; ++i)
            if (c.history.count[i]) printf(" %u:%u", (unsigned)narrativeScenes[i].id >> 18, c.history.count[i]);
        puts("");
    }
    if (!c.ending && here == LONDON_ROOM) save();
}

static void pub(void)
{
    go(48);
    assert(here == 3 && c.room == 2 && count(91) && !count(8) && !count(71));
    assert(!openingPlan(&c));
    go(0); go(4);
}

static void room(void)
{
    go(48); go(3);
    assert(here == 3 && count(71) && count(8) == 1 && count(120) && count(177));
    assert(flags(9825) & MARKET_KNOWS);
    assert(openingPlan(&c) == (c.choices.briggs == 1));
}

static void walk(void)
{
    start("walk", "010"); go(0); pub();
    assert(c.minute == 660 && c.rng == 0xe3de1667 && !count(9) && count(77) == 2);
    assert(c.wallet.money == 18 && has(15) && !has(9510) && !c.contacts.jobOffers);
    assert(c.buildings[0].has && c.buildings[0].exactlyness == 255 && c.buildings[0].strike == 5);
    assert(c.choices.hotel == 1 && c.choices.name == 2 && c.choices.briggs == 1);
    assert(!count(81) && !count(88) && !count(87) && !c.identityCard);
    go(0); room();
    assert(c.minute == 722 && c.rng == 0xa2b5c4aa && !c.choices.pooly);
    save();
    campaignAdvance(&c, 443); // caller leaves organization, same live menu
    go(0); go(4);
    assert(c.wallet.money == 18 && count(9) == 1 && count(8) == 2);
    finish(4, 1183, 0xb3682218);

    controller = 1;
    start(0, ""); go(0); pub();
    assert(notices == 1 && prompts == 2 && cancelled == 5 && accepted == 2);
    assert(sheets == 4 && c.choices.name == 2 && c.choices.briggs == 1);
    assert(c.wallet.money == 18 && has(15) && c.minute == 660 && c.rng == 0xe3de1667);
    controller = 0;
}

static void refusal(void)
{
    start("holy", "0110"); go(0); pub();
    assert(c.ending == CAMPAIGN_MONASTERY && c.day == 712879 && c.choices.monastery == 1);
    assert(!count(9) && !count(173) && !has(15) && !c.buildings[0].has);
    assert(openingArrive(&c, 58) == LONDON_NONE);
    finish(LONDON_NONE, 13, 0x95d81019);
    for (unsigned i = 0; i < 3; ++i)
    {
        start(i == 2 ? "ring" : 0, i == 2 ? "01112" : i ? "01b1b1b1" : "01110");
        go(0); pub();
        assert(!count(9) && here == 0 && c.day == 712879 && c.minute == 558 && c.rng == 0xb096f6e9);
        assert(c.choices.briggs == 2 && c.choices.monastery == 2 && c.loot[9634 - MARKET_LOOT] == 320);
        assert(c.wallet.money == 3 && !has(15) && !c.buildings[0].has);
        room();
        assert(c.choices.pooly == i + 1 && c.minute == 605 && c.rng == 0x39960d45);
        save(); go(0); go(4);
        assert(!count(9) && !has(15) && c.loot[9634 - MARKET_LOOT] == 320);
        finish(4, 623, 0xc1d50e42);
    }
}

static void locks(void)
{
    static const char *const denied[] = {"00", "02", "03", "04", "1", "4"};
    for (unsigned i = 0; i < sizeof denied / sizeof *denied; ++i)
    {
        start(0, denied[i]); go(0); go(48);
        assert(here == 0 && c.room == 1 && count(86) == 1 && !count(71));
        assert(c.choices.hotel == denied[i][0] - '0' + 1 && !*answers);
        if (i < 4) assert(c.choices.name == denied[i][1] - '0' + 1);
        else assert(!c.choices.name);
        save(); go(48);
        assert(c.room == 1 && count(86) == 2 && !count(91));
    }
    start("locks", "2304320");
    go(75); go(58); go(0); go(4);
    assert(!count(91) && !count(92) && !c.choices.briggs && c.minute == 612);
    go(0); go(8); go(LONDON_NONE); go(48);
    assert(here == 0 && c.room == 1 && c.choices.hotel == 1 && c.choices.name == 5);
    go(48); go(8); go(1);
    assert(!count(87) && !c.choices.danner && c.wallet.money == 3);
    go(8); go(2); go(7);
    assert(here == 2 && c.identityCard && !count(13) && c.choices.gludo == 4);
    go(7); go(2); go(8); go(1);
    assert(c.wallet.money == 23 && c.choices.danner == 3 && count(87) == 1);
    go(8); go(0); pub(); go(0); room();
    assert(count(86) == 3 && count(81) == 1 && count(14) == 5 && count(9) == 2);
    assert(c.wallet.money == 28 && c.choices.name == 5 && count(88) == 1 && count(13) == 1);
    finish(3, 1043, 0x79530831);

    start("cancel", "010"); go(8); go(LONDON_NONE);
    assert(here == 58 && c.minute == 600 && count(81) && count(14));
    assert(londonLocation(here)->actions & LONDON_CALL_TAXI);
    go(8); go(0); pub(); go(0); room();
    assert(count(81) == 1 && count(14) == 2 && count(82) == 2);
    finish(3, 792, 0x9023388b);

    start("ride", "100"); go(8); go(0); go(48); go(8); go(2); go(7); go(8); go(0);
    pub(); go(0); room();
    finish(3, 861, 0xb79a6b7d);
    start("loan", "100"); go(0); go(48); go(8); go(2); go(7); go(8); go(0);
    pub(); go(0); room();
    finish(3, 841, 0xb247cab7);
    for (unsigned i = 0; i < 4; ++i)
    {
        static const char *const replies[] = {"100", "1110", "1220", "1300"};
        start(i == 0 ? "silent" : i == 3 ? "danner" : 0, replies[i]);
        go(0); go(48); go(8); go(2); go(7); go(8); go(1);
        assert(c.identityCard && c.choices.gludo == i + 1 && c.wallet.money == (i ? 23u : 13u));
        assert(c.choices.danner == (i ? 1 + i % 3 : 0) && campaignResident(&c, 9817) == !i);
        if (i) assert(residentsLocation(&c, 9817) == RESIDENT_NIRVANA);
        go(8); go(0); pub(); go(0); room();
        assert(c.wallet.money == (i ? 28u : 18u) && c.choices.hotel == 2 && !c.choices.name);
        finish(3, 902, 0x9a9e2e30);
    }
}

static int stop(void *arg, uint16_t minute, const char *text)
{
    (void)arg;
    assert(*text);
    return minute == 615; // allow the patrol, stop at the scheduled train
}

static void waitHours(unsigned hours)
{
    ResidentWait wait = {0};
    assert(londonLocation(here)->actions & LONDON_WAIT);
    for (unsigned i = 0; i < hours; ++i) residentsWait(&c, here, &wait);
}

static void closed(void)
{
    unsigned char before[sizeof c];
    memcpy(before, &c, sizeof c);
    assert(!londonCanGo(here, LONDON_TOOLS, c.minute));
    state("closed", here, londonSceneId(here) >> 18);
    assert(!memcmp(&c, before, sizeof c));
}

static void hours(void)
{
    start("open", "010"); go(0); pub(); go(0); go(8); go(2);
    waitHours(12); waitHours(8);
    for (unsigned i = 0; i < 6; ++i) campaignAdvance(&c, 1);
    assert(c.day == 712879 && c.minute == 479 && c.rng == 0x45c5f98f);
    closed(); campaignAdvance(&c, 1); go(6);
    finish(6, 488, 0x612ea456);

    start("hours", "010"); go(0); pub(); go(0); go(8); go(2);
    waitHours(7);
    for (unsigned i = 0; i < 7; ++i) campaignAdvance(&c, 1);
    assert(c.minute == 1140);
    go(6); go(2);
    assert(c.minute == 1155 && c.rng == 0xcf95c0e1 && count(12) == 1);
    closed(); waitHours(13); go(6); go(2); go(8); go(0); room();
    assert(c.day == 712879 && count(12) == 2);
    finish(3, 585, 0x916977e2);
}

static void detours(void)
{
    start("early", "010"); campaignAdvance(&c, 1); campaignAdvance(&c, 1);
    go(0); go(48);
    assert(!openingPlan(&c) && strstr(rows[1] + 1, "Erster Schritt"));
    campaignAdvance(&c, 4); go(0); go(4);
    finish(4, 666, 0x5c2db7b3);

    start("train", "010"); go(75);
    assert(!campaignTaxi(&c, 75) && observeBuilding(&c, 509105, stop, 0, 0) == 1);
    const CampaignBuilding *train = campaignBuilding(&c, 509105);
    assert(train->has && train->exactlyness == 16 && train->strike == 9 && !campaignTaxi(&c, 75));
    assert(c.minute == 616 && c.rng == 0xaee2cc19);
    go(58); go(0); pub();
    assert(strstr(rows[1] + 1, "Ohne Fluchtauto"));
    go(0); room();
    finish(3, 802, 0xd1a06405);

    for (unsigned recruit = 0; recruit < 2; ++recruit)
    {
        start(recruit ? "shopping" : "baseline", "010"); go(0);
        if (recruit)
        {
            assert(residentsLocation(&c, 9814) == 0);
            campaignAdvance(&c, 7);
            marketMeet(&c.contacts, 9814);
            assert(marketRecruit(&c.contacts, 9814, 1));
        }
        pub(); go(0); go(8); go(2); go(6);
        campaignAdvance(&c, MARKET_TOOLS_MINUTES);
        assert(marketBuy(&c.shop, &c.wallet.money, 9510, 0) == MARKET_OK);
        go(2); go(8); go(0); room();
        assert(has(9510) && c.wallet.money == 12 && !!(flags(9814) & MARKET_JOIN) == recruit);
        assert(campaignCheck(&c, 509000, 15, recruit ? 9814 : 0) ==
               (recruit ? CAMPAIGN_READY : CAMPAIGN_NO_DRIVER));
        finish(3, recruit ? 819 : 812, recruit ? 0x25154169 : 0x9758040b);
    }
}

int main(int argc, char **argv)
{
    trace = argc > 1 && !strcmp(argv[1], "--trace");
    assert(narrativeText("LOVELY_TAXI") && narrativeText("NO_PLAN") && narrativeText("NO_CAR_FOR_PLAN"));
    assert(openingArrive(0, 58) == LONDON_NONE);
    walk();
    refusal();
    locks();
    hours();
    detours();
    if (!trace) puts("Opening: Victoria, reception, taxi, Gludo, Danner, Briggs, monastery, Pooly, PLAN and restores passed");
    return 0;
}
