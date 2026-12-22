// Drive tcDescTool and the original Profi bubbles after new-game setup.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "../../src/market.h"
#include "tool_text.h"
#undef NDEBUG
#include <assert.h>

static uint32_t shop(void);
#define Menu(...) 0
#define PlayStory() shop()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// Move down through the stock or scroll a long explanation, then click.
static unsigned down;
static int32_t input(int32_t mask)
{
    assert((mask & INP_DOWN) && (mask & INP_LBUTTONP));
    if (!down) return INP_LBUTTONP;
    --down;
    return INP_DOWN;
}

#define inpWaitFor(mask) input(mask)
#include "present/interac.c"
#undef inpWaitFor

enum { STOCK = 26 };
static unsigned count, selected;

static ubyte record(LIST *lines, ubyte active)
{
    unsigned size = GetNrOfNodes(lines);
    if (!selected)
    {
        assert(ActivPersonPictID == MATT_PICTID && size == STOCK + 1);
        assert(active == (count ? count - 1 : 0));
        down = count - active;
        ubyte choice = Bubble(lines, active, NULL, 0);
        assert(choice == count);
        if (choice < STOCK)
        {
            selected = OL_NR(GetNthNode(lines, choice));
            assert(selected >= MARKET_TOOL && selected < MARKET_TOOL + MARKET_TOOLS);
            assert(explanations[selected - MARKET_TOOL]);
        }
        return choice; // final entry is THANKS
    }

    Person mary = dbGetObject(Person_Mary_Bolton);
    assert(ActivPersonPictID == mary->PictID && !active && size);
    char name[TXT_KEY_LENGTH];
    assert(dbGetObjectName(selected, name));
    printf("SDL %u %s", selected, name);
    for (NODE *n = LIST_HEAD(lines); NODE_SUCC(n); n = NODE_SUCC(n))
        printf("\t%s", NODE_NAME(n));
    printf("\nHOST %u %s\t", selected, marketTool(selected)->name);
    for (const char *p = explanations[selected - MARKET_TOOL]; *p; ++p)
        putchar(*p == '\n' ? '\t' : *p);
    puts("");
    down = size > NRBLINES ? size - NRBLINES : 0;
    ++count;
    selected = 0;
    return Bubble(lines, active, NULL, 0);
}

#define Bubble(lines, active, func, ticks) record(lines, active)
#include "scenes/tools.c"
#undef Bubble

static uint32_t shop(void)
{
    assert(bProfidisk && !GamePlayMode && MARKET_MARY == Person_Mary_Bolton);
    Person mary = dbGetObject(Person_Mary_Bolton);
    const MarketPerson *speaker = marketPerson(MARKET_MARY);
    char name[TXT_KEY_LENGTH];
    assert(dbGetObjectName(Person_Mary_Bolton, name) && !strcmp(name, speaker->name));
    assert(mary->PictID == speaker->picture);
    printf("speaker %u %s\n", mary->PictID, name);
    for (unsigned id = Tool_Hand; id <= Tool_Stechkarte; ++id)
    {
        if (id == Tool_Hand || id == Tool_Fusz)
            assert(!explanations[id - MARKET_TOOL]);
        else
            hasSet(Person_Mary_Bolton, id);
    }
    ubyte last = tcDescTool(0);
    assert(last == STOCK - 1 && count == STOCK && !selected);
    printf("done %u\n", count);
    return SCENE_THE_END;
}
