// Cue selection only. The driver owns the BK arrangements and the DAC.
#include "random_game.h"
#include "london.h"
#include "cues.h"
#include "effects.h"
#include "streets.h"

static Music current = MUSIC_TITLE; // audioInit starts TITLE after the bells
static unsigned short scored = LONDON_NONE;
static unsigned short remaining, repeatDelay, repeatCount, reportDelay;
static uint32_t reportStart, repeatStart;
static Effect repeated;
static uint32_t musicSeed = 0x41c64e6dUL, effectSeed = 0x31415926UL;

void cuePlay(Music track)
{
    scored = LONDON_NONE;
    reportDelay = 0;
    if (track == MUSIC_TITLE || track == MUSIC_BRUCH1 || track == MUSIC_FINAL)
        repeatCount = 0;
    // sndPlaySound leaves the pattern playing on a repeated request.
    if (track != current) audioPlay(track);
    current = track;
}

void cueStreet(unsigned long scene)
{
    // gp_app.c:tcPlayStreetSound. Both bounds are upper-exclusive and
    // repeat draws of the same track are legal. STATION is STREET3.BK.
    static const Music street[] = {MUSIC_STREET1, MUSIC_STREET2, MUSIC_STATION};
    switch (scene)
    {
        case 52428800UL: cuePlay(MUSIC_SND21); return;
        case 51380224UL: cuePlay(MUSIC_SND22); return;
        case 48496640UL: cuePlay(MUSIC_SND23); return;
        case 51904512UL: cuePlay(MUSIC_SND24); return;
        case 47972352UL: cuePlay(MUSIC_SND25); return;
        case 50855936UL: cuePlay(MUSIC_SND26); return;
        case 50069504UL: cuePlay(MUSIC_SND27); return;
        case 50593792UL: cuePlay(MUSIC_SND28); return;
    }
    if (remaining && (current == MUSIC_STREET1 || current == MUSIC_STREET2 || current == MUSIC_STATION))
        --remaining;
    else
    {
        remaining = 7 + gameDraw(&musicSeed, 6);
        cuePlay(street[gameDraw(&musicSeed, 3)]);
    }
}

void cueLocation(unsigned short location)
{
    // A picture reload, page turn or cursor move is not a new scene.
    if (location == scored || location == LONDON_NONE) return;
    repeatCount = 0;
    switch (location)
    {
        case LONDON_ROOM: cuePlay(MUSIC_HOTEL); break;
        case LONDON_PUB: cuePlay(MUSIC_PUB); break;
        case LONDON_WALRUS: cuePlay(MUSIC_BAR1); break;
        case LONDON_TOOLS: cuePlay(MUSIC_SHOP); break;
        case LONDON_OFFICE: case LONDON_PARKING: case LONDON_GARAGE: cuePlay(MUSIC_CARS); break;
        case LONDON_POOLY: cuePlay(MUSIC_DEALER); break;
        case LONDON_PARKER: cuePlay(MUSIC_PARKER); break;
        case LONDON_MALOYA: cuePlay(MUSIC_MALOYA); break;
        case LONDON_POLICE: cuePlay(MUSIC_GLUDO); break;
        case LONDON_POLICE_OFFICE: cuePlay(MUSIC_FAHNDUNG); break;
        case 62: cuePlay(MUSIC_SABIEN); break;
        case 63: cuePlay(MUSIC_SOUTH); break;
        case 57: case 64: cuePlay(MUSIC_END); break;
        default: cueStreet(londonSceneId(location)); break;
    }
    scored = location;
}

void cueTaxi(void)
{
    // StdHandle(CALL_TAXI) only. GO to the taxi has no sample or draw.
    if (gameDraw(&effectSeed, 10) == 1) effectsPlay(SFX_TAXI);
}

void cueWC(void)
{
    if (gameDraw(&effectSeed, 3) == 1) effectsPlay(SFX_WC);
}

// Only story presentation owns these cues. Restoring a picture is silent.
void cuePicture(unsigned short picture)
{
    if (picture == 153) effectsPlay(SFX_STREICH);
    if (picture == 165) cuePlay(MUSIC_SABIEN);
    streetIllustration(picture);
    if (picture == 162) effectsPlay(SFX_BRILLE);
    if (picture == 172) effectsPlay(SFX_BIRTHD2);
}

static void repeat(Effect effect, unsigned count)
{
    repeated = effect;
    repeatCount = count - 1;
    repeatStart = vtimer;
    repeatDelay = 0;
    effectsPlay(effect);
}

void cueTick(void)
{
    // In the compact UI the first attack accompanies its page. Space
    // subsequent attacks by SDL's inpDelay ticks without blocking input.
    unsigned hz = IS_PAL_SYSTEM ? 50 : 60;
    if (repeatCount)
    {
        unsigned interval = hz * (repeated == SFX_RING ? 180 : 50);
        if (vtimer - repeatStart >= (repeatDelay + interval + 59) / 60)
        {
            repeatDelay += interval;
            --repeatCount;
            effectsPlay(repeated);
        }
    }
    // Include VBlanks spent unpacking the backdrop and uploading the menu.
    if (reportDelay && vtimer - reportStart >= reportDelay) cueLocation(LONDON_POLICE_OFFICE);
}

void cueResult(int escaped)
{
    cuePlay(escaped ? MUSIC_OK : MUSIC_FAILED);
    reportStart = vtimer;
    if (escaped) reportDelay = 5 * (IS_PAL_SYSTEM ? 50 : 60);
}

void cueReport(void)
{
    // An early advance shortens tcBurglary's 300-tick pause.
    if (reportDelay) cueLocation(LONDON_POLICE_OFFICE);
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

void cueBefore(const char *key)
{
    if (!key) return;
    if (same(key, "A_CALL_FOR_YOU") || same(key, "ST1_BRIGGS_0") ||
        same(key, "ST_14_AGENT_0") || same(key, "ST_15_ALLEN_0"))
    {
        // tcSomebodyIsCalling re-evaluates the limit at every iteration.
        unsigned n = 0;
        while (n < 1u + gameDraw(&effectSeed, 3)) ++n;
        repeat(SFX_RING, n);
    }
    else if (same(key, "A_LETTER_FOR_YOU") || same(key, "KARL_MARX")) repeat(SFX_KNOCK, 3);
    else if (same(key, "ARREST_OLD_MATT_0"))
    {
        repeat(SFX_KNOCK, 3);
        cuePlay(MUSIC_GLUDO);
    }
    else if (same(key, "SAILOR_GLUDO_0") || same(key, "SAILOR_MATT_1") || same(key, "READ_TIMES_GLUDO") ||
             same(key, "RAID_POLICE_0")) cuePlay(MUSIC_GLUDO);
    else if (same(key, "THE_END_PRISON") || same(key, "THE_END_MONASTERY")) cuePlay(MUSIC_END);
    else if (same(key, "DART_JAEGER_0") || same(key, "DART_JAEGER_1")) effectsPlay(SFX_DARTH);
    else if (same(key, "ST_11_OLD_0")) effectsPlay(SFX_BIRTHD1);
    else if (same(key, "ST_3_SABIEN_0") || same(key, "ST_4_OLD_0") ||
             same(key, "ST_5_OLD_0") ||
             same(key, "ST_19_OLD_0")) cuePlay(MUSIC_SABIEN);
}

void cueAfter(const char *key)
{
    if (!key) return;
    if (same(key, "SAILOR_OLD_MATT_0") || same(key, "READ_TIMES_1") ||
        same(key, "ST_25_OLD_2")) cuePlay(MUSIC_STREET1);
}
