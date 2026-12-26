// German Profi SDL C6. Input: organization snapshots, actual editor tracks,
// police draws, delays, actor evidence and final history. No GameState import.
#include "chapters.h"
#include "mission.h"
#include "panel.h"
#include "password.h"
#include "random_game.h"
#include "walk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static FILE *vectors;
static char name[32], screen[10][41];
static const char *keys;
static unsigned held, rolls, pos, bound[96], value[96];
static Job world;
static Campaign c;
static Mission m;
static PoliceReport report;
static unsigned policeDraws, bids;

void streetObserve(int active) { (void)active; }
void streetStoryMusic(unsigned long id) { assert(narrativeScene(id)); }
void streetIllustration(unsigned short picture) { assert(picture); }
void streetTimed(unsigned short picture, short ticks) { (void)picture; (void)ticks; assert(0); }
void streetInterior(unsigned short location, unsigned short knowledge) { (void)location; (void)knowledge; assert(0); }
void investigate(unsigned long id) { (void)id; assert(0); }
void investigateInterior(unsigned long id, unsigned char n) { (void)id; (void)n; assert(0); }
void travelScene(unsigned short location) { assert(location < LONDON_COUNT); }
void panelClear(void) { for (int i=0; i<10; ++i) memset(screen[i], ' ', 40); }
void panelShow(void) {}
void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    (void)color;
    assert(y < 10 && x + strlen(s) <= 40);
    memcpy(screen[y]+x, s, strlen(s));
}
unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    if (held) return held = 0;
    switch (*keys++) {
        case 'S': return held = PAD_START;
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'R': return held = PAD_RIGHT;
        default:
            for (int i=0; i<10; ++i) fprintf(stderr, "%s\n", screen[i]);
            assert(0); return 0;
    }
}

static int is(const char *s) { return !strcmp(s,name); }
static unsigned number(void)
{
    unsigned n;
    assert(fscanf(vectors,"%u",&n)==1);
    return n;
}

static NarrativeHistory history(void)
{
    NarrativeHistory result = {0};
    for (unsigned i=number(); i; --i) {
        unsigned id, count;
        assert(fscanf(vectors,"%u:%u",&id,&count)==2);
        assert(narrativeScene(id << 18));
        while (count--) narrativeRecord(&result,id << 18);
    }
    return result;
}

static uint16_t draw(void *ctx, uint16_t limit)
{
    Job *j = ctx;
    // Test only: override SDL's incidental rolls; move people on the
    // cartridge stream. The GX test runs the unmodified single stream.
    uint16_t result = gameDraw(&j->plan.rng,limit);
    if (limit == MARKET_PEOPLE-1) return result;
    assert(pos < rolls && limit == bound[pos] && value[pos] < limit);
    return value[pos++];
}

static void restore(void)
{
    Campaign saved = c;
    char code[PASSWORD_MAX+1], again[PASSWORD_MAX+1];
    assert(passwordEncode(&c,code));
    memset(&c,0,sizeof c);
    assert(passwordDecode(code,&c) && passwordEncode(&c,again));
    assert(!strcmp(code,again) && c.day == saved.day && c.minute == saved.minute);
    assert(c.rng == saved.rng && c.share == saved.share && c.identityCard == saved.identityCard);
#define SAME(field) assert(!memcmp(&c.field,&saved.field,sizeof c.field))
    SAME(history); SAME(choices); SAME(contacts); SAME(shop); SAME(wallet); SAME(skills);
    SAME(loot); SAME(placements); SAME(residents); SAME(taxi); SAME(cars); SAME(buildings);
    SAME(recognition); SAME(carStrike); SAME(met);
#undef SAME
}

static void shopping(void)
{
    // Holland Street -> dealer -> Holland Street -> lobby -> room.
    // S at the choice must not confirm. B repeats the exchange at no cost.
#define DENY "ASBSSDAA"
#define HOME "AAB"
#define MALOYA "DDDADA"
#define POOLY "DDADA"
#define LEAVE "BUA"
    const char *route = HOME;
    if (is("decline")) route = MALOYA "DAADAADA" LEAVE HOME;
    if (is("sell-cash")) route = MALOYA "DAAAADA" LEAVE HOME;
    if (is("sell-cigars")) route = MALOYA "DAADAAA" LEAVE HOME;
    if (is("sell-both") || is("frank-sale")) route = MALOYA "DAAAAA" LEAVE HOME;
    if (is("requote")) route = MALOYA "DAADAADA" "DAAAAA" LEAVE HOME;
    if (is("pooly")) route = POOLY "DAAAAA" LEAVE HOME;
    if (is("split")) route = MALOYA "DAAAADA" LEAVE POOLY "DAAA" LEAVE HOME;
    if (is("parker")) route = "DARDDAADADAAA" LEAVE "DARUA" HOME;
    char script[96];
    snprintf(script,sizeof script,"%s%s",is("show") ? "ASSAAAA" : DENY,is("show") ? "" : route);
    keys = script;
    walkLondon(&c,LONDON_ROOM);
    if (c.ending) chaptersEnding(&c);
    assert(!*keys && c.choices.sailor == (is("show") ? 1 : 2));
    assert(c.ending == (is("show") ? CAMPAIGN_PRISON : CAMPAIGN_PLAYING));
    assert(c.choices.kioskDealer == (!c.wallet.stolen ? 0 : is("split") || is("pooly") ? 2 : 1));
}

// In parallel with the actual dialogue route (which rolls fresh cartridge
// prices), check each recorded SDL quote against the same settled inventory.
static void recordedBids(Campaign *copy)
{
    for (unsigned n=number(); n; --n) {
        unsigned seller=number(), id=number();
        assert(seller==MARKET_MALOYA || seller==MARKET_POOLY);
        assert(id==GAME_CASH || id==GAME_CIGARS);
        uint32_t *value = &copy->loot[id-MARKET_LOOT];
        assert(*value==number());
        MarketQuote quote = {seller==MARKET_MALOYA ? 53 : 54,marketLoot(id)->type,number()};
        assert(marketLootOffer(*value,quote.rate)==number());
        assert(marketContact(&copy->contacts,seller)->known==number());
        if (!number())
            assert(marketSellLoot(&copy->contacts,&copy->wallet,quote,id,value,copy->share));
        ++bids;
    }
    assert(copy->wallet.money==number() && copy->wallet.stolen==number());
    assert(copy->wallet.myStolen==number() && copy->share==number());
    assert(copy->loot[2]==number() && copy->loot[10]==number());
    for (unsigned i=0; i<MARKET_DEALERS; ++i) {
        uint16_t person=marketDealers[i].person;
        unsigned expected=number();
        assert(marketContact(&copy->contacts,person)->known==expected);
        assert(marketContact(&c.contacts,person)->known==expected);
    }
}

static void compare(void)
{
    printf("%s ",name);
    assert(campaignCheckpoint(&c,0,0,CAMPAIGN_LONDON,0,1));
    c.day = number();
    c.minute = number();
    unsigned money = number();
    c.wallet.money = money;
    c.identityCard = number();
    unsigned offers = number(), popularity = number();
    assert(fscanf(vectors,"%x",&c.rng)==1);
    unsigned car = number();
    c.history = history();
    NarrativeHistory expected = history();
    c.choices = (CampaignChoices){.hotel=1,.name=2,.briggs=1};
    if (is("paid")) c.choices = (CampaignChoices){.hotel=2,.gludo=4,.danner=1,.briggs=1};
    c.shop.owned.tools = number();
    marketSet(&c.shop.owned,car,1);
    marketSet(&c.shop.stock,car,0);
    uint8_t bytes[2][256];
    CrewTrack tracks[2] = {0};
    for (int i=0; i<2; ++i) {
        tracks[i].id = number();
        tracks[i].data = bytes[i];
        for (unsigned remaining=number(); remaining; --remaining) {
            CrewAction a;
            a.type = number(); a.ticks = number(); a.target = number(); a.param = number();
            unsigned used = tracks[i].size;
            unsigned n = crewWrite(bytes[i]+used,sizeof bytes[i]-used,a);
            assert(n);
            tracks[i].size += n;
        }
    }
    unsigned driver = tracks[1].id;
    assert(marketRecruit(&c.contacts,driver,1));
    if (is("other-hire")) assert(marketRecruit(&c.contacts,9845,1));
    c.contacts.jobOffers = offers;
    c.contacts.popularity = popularity;
    marketContact(&c.contacts,driver)->flags |= MARKET_CREW;
    CampaignCrew crew = {GAME_KIOSK,{MARKET_MATT,driver},driver,car,0};
    assert(missionPrepare(&m,&c,&crew));
    JobPlan plan = m.plan;
    plan.tracks = tracks;
    assert(jobInit(&world,&plan));
    assert(missionCommit(&m,&c,&world) && !missionCommit(&m,&c,&world));
    pos = 0;
    rolls = number();
    assert(rolls <= 96);
    for (unsigned i=0; i<rolls; ++i) assert(fscanf(vectors,"%u:%u",&bound[i],&value[i])==2);
    unsigned delays = number(), wait[64];
    assert(delays <= 64);
    for (unsigned i=0; i<delays; ++i) wait[i]=number();
    unsigned speed=number(), police=number(), preview=number(), share=number();
    unsigned ticks=number(), flags=number(), mood=number(), locks=number();
    unsigned minutes=number(), owned=number(), strike=number(), cash=number(), cigars=number();
    assert(marketMattShare(&c.contacts)==preview);
    while (world.crew.ticks+1 < ticks) assert(jobTick(&world)==CREW_RUNNING);
    if (flags == POLICE_EMERGENCY) jobFlee(&world);
    assert(jobTick(&world)==CREW_FINISHED);
    assert(world.crew.ticks==ticks && world.lookout.mood==mood);
    world.scheduler.randomBelow = draw;
    unsigned location = missionFinish(&m,&c,&world,&report);
    assert(!m.ready && report.escape == POLICE_ESCAPED && pos == rolls);
    policeDraws += rolls;
    assert(report.flags==flags && report.minutes==minutes && report.carStrike==strike);
    assert(report.speed==speed && report.policeSpeed==police && report.clocks==delays);
    for (unsigned i=0; i<delays; ++i) assert(report.clock[i].minutes == wait[i]);
    assert(!!marketHas(&c.shop.owned,car)==owned);
    assert(c.carStrike[car-MARKET_CAR] == strike && report.oldStrike == m.car.strike);
    assert(c.share==share && c.contacts.people[0].capability==131+locks);
    MarketPerson trained;
    assert(campaignPerson(&c, MARKET_MATT, &trained));
    assert(trained.ability[1]==locks && trained.ability[3]==30 &&
           trained.ability[4]==40 && trained.ability[5]==60);
    assert(c.burglaries==1 && !campaignTaxi(&c,LONDON_KIOSK) && !c.buildings[0].has);
    assert(c.wallet.money==money && !c.wallet.stolen && !c.wallet.myStolen);
    assert(c.loot[2]==cash && c.loot[10]==cigars && m.retained==cash+cigars);
    assert(!(marketContact(&c.contacts,driver)->flags & (MARKET_JOIN|MARKET_CREW)));
    if (is("other-hire")) assert(marketContact(&c.contacts,9845)->flags & MARKET_JOIN);
    for (unsigned i=0; i<2; ++i) {
        CrewActor *a=&world.crew.actors[i];
        PoliceEvidence *e=&report.people[i];
        assert(a->walkTicks==number() && a->waitTicks==number() && a->workTicks==number());
        for (unsigned k=0; k<POLICE_TRAILS; ++k) assert(e->trail[k]==number());
        assert(e->knownToPolice==number() && e->known==number() && e->panic==number());
        assert(c.recognition[tracks[i].id-MARKET_MATT] == e->knownToPolice);
    }
    Campaign finished = c;
    assert(missionFinish(&m,&c,&world,&report)==LONDON_NONE && !memcmp(&c,&finished,sizeof c));
    unsigned room=number();
    if (room) {
        assert(location==LONDON_ROOM && campaignPending(&c)==NARRATIVE_FIRST_JOB);
        restore();
        keys="SS";
        assert(chaptersNext(&c,location)==LONDON_ROOM && !*keys);
        assert(c.minute==room && c.milestone==1 && !campaignPending(&c));
        assert(!narrativeCount(&c.history,NARRATIVE_SEARCH) && !narrativeCount(&c.history,NARRATIVE_SAILOR));
        assert(narrativeCount(&c.history,NARRATIVE_CALL) && !c.choices.sailor && !c.choices.kioskDealer);
        assert(campaignTaxi(&c,22) && campaignTaxi(&c,16) && campaignTaxi(&c,75));
        restore();
        if (!is("pending")) shopping();
    } else {
        assert(location==LONDON_NONE && !c.milestone && !campaignTaxi(&c,22));
        assert(c.ending == (is("marc") ? CAMPAIGN_PRISON : CAMPAIGN_DEADLOCK));
    }
    assert(c.day==number() && c.minute==number());
    assert(c.loot[2]==number() && c.loot[10]==number());
    assert(c.wallet.money==money+c.wallet.myStolen);
    assert(!memcmp(&c.history,&expected,sizeof expected));
    recordedBids(&finished);
    if (!c.ending) restore();
}

int main(void)
{
    setbuf(stdout,0);
    vectors=fopen("genesis/tests/settlement.tsv","r");
    assert(vectors);
    unsigned n=0;
    while (fscanf(vectors,"%31s",name)==1) { compare(); ++n; }
    assert(feof(vectors) && n==31 && policeDraws==1314 && bids==19);
    fclose(vectors);
    printf("\n%u SDL plans, %u police draws, %u bids, history and password checks passed\n",n,policeDraws,bids);
}
