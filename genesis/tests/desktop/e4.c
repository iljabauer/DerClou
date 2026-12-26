// Compare the actual German Profi scene handlers with the cartridge cue
// selector. Drive the same bounded cosmetic draws on both sides.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include <stdbool.h>
#undef NDEBUG
#include <assert.h>

static uint32_t probe(void);
#define Menu(...) 0
#define PlayStory() probe()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

#define CUES_TEST
static int IS_PAL_SYSTEM;
static uint32_t vtimer;
#include "cues.c"

static const char *const tracks[] = {
    "title", "street3", "bar2", "hotel", "invest", "bruch1", "bruch2", "final",
    "ok", "failed", "fahndung", "end", "shop", "cars", "dealer", "parker", "maloya",
    "bar1", "gludo", "sabien", "south", "street1", "street2", "snd21", "snd22",
    "snd23", "snd24", "snd25", "snd26", "snd27", "snd28"
};
static const char *const fx[] = {
    "klopfen", "sirene", "marthorn", "flucht", "taxi", "ring", "explosio",
    "brille", "streich", "darth", "birthd1", "birthd2", "wc"
};
static const char *pcTrack;
static unsigned pcFX[32], cartFX[32], pcCount, cartCount, changes, played, responses, lines;
static unsigned delay, taxiCalls, streetMask, ringMask, plResult;
static unsigned invitations, greetings;
static uint32_t pcMusic, pcEffect;
static unsigned jaguar, flashes;

void streetIllustration(unsigned short picture)
{
    if (picture == 153) assert(cartCount && cartFX[cartCount - 1] == SFX_STREICH);
    if (picture == 162 || picture == 172) assert(!cartCount);
    if (picture == 150) assert(current == MUSIC_STREET1);
    if (picture == 176) jaguar = 1;
}

void audioPlay(Music track)
{
    assert(track != current);
    ++changes;
}

void effectsPlay(Effect cue)
{
    assert(cartCount < 32);
    cartFX[cartCount++] = cue;
}

static void check(const char *where)
{
    if (strncasecmp(pcTrack, tracks[current], strlen(pcTrack)-3) ||
        strlen(pcTrack) != strlen(tracks[current])+3 || pcCount != cartCount ||
        memcmp(pcFX, cartFX, pcCount * sizeof(*pcFX)))
    {
        fprintf(stderr, "%s: PC %s (%u FX), cart %s (%u FX)\n",
                where, pcTrack, pcCount, tracks[current], cartCount);
        abort();
    }
    if (pcCount && pcFX[0] == SFX_RING) ringMask |= 1u << pcCount;
    played += cartCount;
    pcCount = cartCount = 0;
}

static void pcSound(char *name)
{
    pcTrack = name;
    sndPlaySound(name, 0);
    assert(!strcasecmp(sndGetCurrSoundName(), name));
}

static void sample(const char *name)
{
    for (unsigned i = 0; i < SFX_COUNT; ++i)
        if (!strncasecmp(name, fx[i], strlen(name)-4) && strlen(name) == strlen(fx[i])+4)
        {
            if (i == SFX_KNOCK) assert(delay == 50);
            if (i == SFX_RING) assert(delay == 180);
            assert(pcCount < 32);
            pcFX[pcCount++] = i;
            sndPlayFX(name);
            return;
        }
    abort();
}

static unsigned draw(const char *func, unsigned low, unsigned high)
{
    if (!strcmp(func, "tcPlayStreetSound"))
    {
        assert((low == 7 && high == 13) || (!low && high == 3));
        return low + gameDraw(&pcMusic, high - low);
    }
    if (!strcmp(func, "tcSomebodyIsCalling") || !strcmp(func, "StdHandle"))
    {
        assert((low == 1 && high == 4) || (!low && high == 10));
        return low + gameDraw(&pcEffect, high - low);
    }
    if (!strcmp(func, "tcDoneBirthday")) return invitations ? 0 : 9;
    return low;
}

static unsigned pcLine(const char *key)
{
    ++lines;
    if (!strcmp(key, "ST_11_ALL_0")) ++greetings;
    cueBefore(key);
    unsigned hz = IS_PAL_SYSTEM ? 50 : 60;
    for (unsigned i = 1; i <= 6 * hz; ++i)
    {
        unsigned before = cartCount;
        ++vtimer;
        cueTick();
        if (cartCount > before)
            assert(i == (before * hz * (repeated == SFX_RING ? 180 : 50) + 59) / 60);
    }
    check(key);
    cueAfter(key);
    return responses;
}

static void waitFor(unsigned ticks)
{
    delay = ticks;
    // Model streetTimed's first flash only. pictures.c drives the renderer
    // directly for both uninterrupted playback and the early advance.
    if (jaguar)
    {
        assert(ticks == 150);
        jaguar = 0;
        ++flashes;
        effectsPlay(SFX_BLAST);
    }
}

#define sndPlaySound(name, mode) pcSound(name)
#define sndPlayFX(name) sample(name)
#define CalcRandomNr(a,b) draw(__func__,a,b)
#define inpDelay(n) waitFor(n)
#define inpWaitFor(...) INP_TIME
#define Go(...) (GetLocScene(8)->EventNr)
#define plPlayer(...) plResult
#define Say(book, active, portrait, key) pcLine(key)
#define gfxShow(pic, ...) cuePicture(pic)
#define gfxPrepareColl(...) ((void)0)
#define gfxChangeColors(...) ((void)0)
#define PlayAnim(...) ((void)0)
#include "gameplay/gp_app.c"
#define tcAsTimeGoesBy(...) ((void)0)
#define tcMattGoesTo(...) ((void)0)
#include "story/story.c"
#undef sndPlaySound
#undef sndPlayFX
#undef CalcRandomNr
#undef inpDelay
#undef Say
#undef Go
#undef plPlayer

static void arrive(unsigned loc)
{
    SetCurrentScene(GetLocScene(loc));
    SetLocation(loc);
    tcPlaySound();
    cueLocation(loc);
    check("arrival");
    unsigned before = changes;
    cueLocation(loc); // panel redraw
    assert(before == changes && pcMusic == musicSeed);
    if (current == MUSIC_STREET1) streetMask |= 1;
    if (current == MUSIC_STREET2) streetMask |= 2;
    if (current == MUSIC_STATION) streetMask |= 4;
}

static uint32_t probe(void)
{
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    IS_PAL_SYSTEM = !!getenv("PAL_CUES");
    pcMusic = musicSeed;
    pcEffect = effectSeed;
    pcSound("title.bk");
    unsigned visits = 0, pickups = 0;
    for (unsigned loc = 0; loc < LONDON_COUNT; ++loc)
        if (londonSceneId(loc))
        {
            assert(GetLocScene(loc)->EventNr == londonSceneId(loc));
            arrive(loc);
            ++visits;
            const LondonLocation *here = londonLocation(loc);
            assert((GetCurrentScene()->Moeglichkeiten & CALL_TAXI) == (here->actions & LONDON_CALL_TAXI));
            if (here->actions & LONDON_CALL_TAXI)
            {
                unsigned i = 0;
                while (i < here->exitCount && londonExit(loc, i) != LONDON_TAXI) ++i;
                assert(i < here->exitCount && (here->actions & LONDON_GO));
                ++pickups;
            }
        }
    assert(pickups == 30);
    for (unsigned i = 0; i < 512; ++i) arrive(i % 2 ? 0 : 58);
    assert(streetMask == 7);
    for (unsigned i = 0; i < 100; ++i)
    {
        assert(StdHandle(GO) == GetLocScene(8)->EventNr);
        assert(!pcCount && pcEffect == effectSeed);
        assert(StdHandle(CALL_TAXI) == GetLocScene(8)->EventNr);
        cueTaxi();
        taxiCalls += pcCount;
        check("taxi");
    }
    assert(taxiCalls && taxiCalls < 100 && pcEffect == effectSeed);
    // Controlled draws for the Item_WC condition in player.c. The completed
    // action itself is exercised against Pink Villa in replay_effects.c.
    for (unsigned i = 0; i < 60; ++i)
    {
        if (gameDraw(&pcEffect, 3) == 1) sample("wc.voc");
        cueWC();
        check("WC");
    }
    arrive(3);
    tcDoneMamiCalls();
    tcDoneCredits();
    hasSet(Person_Matt_Stuvysunt, Loot_Gebeine);
    knowsSet(Person_Matt_Stuvysunt, Person_Luthmilla_Nervesaw);
    tcCheckForBones();
    tcDoneCallFromPooly(); // no ring in inventory, no phone
    hasSet(Person_Matt_Stuvysunt, Loot_Ring_des_Abtes);
    tcDoneCallFromPooly();
    tcDoneCallFromBriggs();
    for (int i = 0; i < 25; ++i) tcDoneSabienCall();
    tcDoneADream();
    tcDoneAgent();
    assert(ringMask == 14 && pcEffect == effectSeed);
    arrive(0);
    responses = 1;
    tcDoneGludoAsSailor();
    responses = 0;
    check("sailor");
    arrive(58);
    tcDone3rdBurglary();
    check("newspaper");
    arrive(3);
    tcDone4thBurglary();
    arrive(7);
    tcDoneGludoBurnsOffice();
    arrive(49);
    tcDoneRaidInWalrus();
    arrive(7);
    tcDoneDartJager();
    arrive(49);
    tcSabienInWalrus();
    arrive(49);
    tcWalrusTombola();
    arrive(49);
    knowsSet(Person_Matt_Stuvysunt, Person_Justin_White);
    tcDoneBirthday();
    assert(!greetings);
    invitations = 1;
    tcDoneBirthday();
    assert(greetings);
    tcSabienDinner();
    arrive(61);
    tcWalkWithSabien();
    arrive(3);
    tcDone9thBurglary();
    arrive(51);
    tcDoneTerror();
    assert(flashes == 1 && !jaguar);
    responses = 1;
    tcDoneConfessingSabien();
    responses = 0;
    tcDoneMafia();
    check("mafia");
    assert(pcEffect == effectSeed);
    for (unsigned pass = 0; pass <= 1; ++pass)
    {
        arrive(3);
        plResult = pass ? FAHN_ESCAPED : FAHN_NOT_ESCAPED;
        unsigned next = tcBurglary(Building_Kiosk);
        assert(delay == 300 && next == (pass ? SCENE_FAHNDUNG : SCENE_PRISON));
        vtimer = UINT32_MAX - 100;
        cueResult(pass);
        // Cross timer wrap and model 15 VBlanks spent on the police backdrop.
        vtimer += 15;
        for (unsigned i = 15; i < 5u * (IS_PAL_SYSTEM ? 50 : 60); ++i, ++vtimer) cueTick();
        check("result");
        SetCurrentScene(GetScene(next));
        tcPlaySound();
        cueTick();
        if (!pass) cueLocation(64);
        check("successor");
    }
    printf("E4: %d Hz, %u locations, 512 street visits, %u/100 taxi calls, "
           "%u story lines, %u FX, %u changes, both results OK\n",
           IS_PAL_SYSTEM ? 50 : 60, visits, taxiCalls, lines, played, changes);
    return SCENE_THE_END;
}
