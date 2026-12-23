// Host regression: compile with -DVOICE_TEST and the game, london, market,
// narrative and travel modules. The spy below replaces the PCM decoder.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "narrative.h"
#include "panel.h"
#include "travel.h"
#include "voice.h"

static const char *buttons, *active;
static const char *const *expected;
static unsigned short held, hint, picture;
static unsigned pages;

void voicePlay(const char *key)
{
    assert(pages && *expected && !strcmp(key, *expected++));
    active = key;
}

void voiceStop(void) { active = 0; }
void travelScene(unsigned short location) { (void)location; assert(!active); }
void panelClear(void) { hint = 0; }
void panelShow(void) { assert(++pages < 100); }
void panelPortrait(unsigned short id, unsigned short hints) { picture = id; hint = hints; }
void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    (void)x; (void)y; (void)s; (void)color;
}

unsigned short padRead(void) { return held; }
unsigned short nextFrame(void)
{
    if (held) return held = 0;
    if (hint == HINT_STORY || (hint == HINT_SPEAK && picture == 125)) assert(active);
    if (hint == HINT_SPEAK) return held = PAD_A; // auto-advance trip speech
    if (hint != HINT_STORY) assert(!active);
    switch (*buttons++)
    {
        case 'U': return held = PAD_UP;
        case 'D': return held = PAD_DOWN;
        case 'A': return held = PAD_A;
        case 'B': return held = PAD_B;
        case 'C': return held = PAD_C;
        case 'S': return held = PAD_START;
        default: assert(0); return 0;
    }
}

static void start(const char *pad, const char *const *cues)
{
    buttons = pad;
    expected = cues;
    pages = held = 0;
}

static void done(void)
{
    assert(!*buttons && !*expected && !active);
}

static void trip(const char *pad, const char *const *cues)
{
    GameState game;
    gameNew(&game);
    start(pad, cues);
    assert(travel(&game));
    done();
}

static int hidden(void *context, const NarrativeEvent *event)
{
    (void)context; (void)event;
    return 0;
}

int main(void)
{
    // The phone narration spans several panels, with a single attack per Say.
#define HOME "THANKS_FOR_KEY", "ST_31_OLD_0", "ST_31_MATT_0", "ST_31_OLD_1", 0
    trip("AAADA" "AUUA", (const char *[]){"MILLIONAIRE", HOME});
    trip("AADA" "DA" "DA" "DDDA" "A" "DA" "DDA" "A" "AUUA",
         (const char *[]){"HOTEL_MATT_3", "AEHHH", "POLI_MATT_2", "POLI_MATT_5",
                          "POLI_MATT_6", "THE_KEY_PLEASE", HOME});
    trip("AADA" "DA" "DA" "DDDA" "UA" "DA" "UA" "A" "DA" "UUA" "A" "AUUA",
         (const char *[]){"HOTEL_MATT_3", "AEHHH", "BYE", "POLI_MATT_6",
                          "DANNER_3", "THE_KEY_PLEASE", HOME});
#undef HOME
    start("UADABBCSAA", (const char *[]){"ST_30_OLD", "ST_30_OLD", 0});
    assert(!narrativeRead("ST_30_OLD"));
    done();
    start("B", (const char *[]){"ST_31_OLD_1", 0});
    assert(narrativeRead("ST_31_OLD_1") == -1);
    done();
    start("USAA", (const char *[]){"BYE", "BYE", 0});
    assert(narrativePlay(NARRATIVE_GLUDO, 0, hidden, 0) && !pages);
    assert(narrativeRead("POLI_MATT_1") == 3);
    assert(!narrativeRead("BUSINESS_BYE") && !narrativeRead("Bye"));
    done();
    puts("Dialogue voice: trip branches, aliases, pages, back, skip and hidden events passed");
    return 0;
}
