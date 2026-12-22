// Compare the cartridge tables with the desktop game's live Profi scenes.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "../../src/london.h"
#undef NDEBUG
#include <assert.h>

static uint32_t streets(void);
#define Menu(...) 0
#define PlayStory() streets()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// Choose an exit by index and acknowledge No_Entry without waiting for input.
static unsigned selection;
#define Menu(...) selection
#include "scenes/scenes.c"
#undef Menu
#define inpWaitFor(...) INP_LBUTTONP
#include "gameplay/gp_app.c"
#undef inpWaitFor

static uint32_t streets(void)
{
    unsigned scenes = 0, exits = 0, attempts = 0, denied = 0;
    assert(bProfidisk && !GamePlayMode);
    for (unsigned i = 0; i < film->AmountOfScenes; ++i)
    {
        struct Scene *scene = &film->gameplay[i];
        if (scene->LocationNr < 0 || scene->EventNr == SCENE_NEW_GAME) continue;
        unsigned nr = scene->LocationNr;
        const LondonLocation *loc = londonLocation(nr);
        assert(loc && londonSceneId(nr) == scene->EventNr);
        assert(loc->actions == scene->Moeglichkeiten && (uint32_t)loc->minutes == scene->Dauer);
        assert(loc->exitCount == (scene->std_succ ? GetNrOfNodes(scene->std_succ) : 0));
        SetCurrentScene(scene);
        SetLocation(nr);
        ++scenes;
        for (selection = 0; selection < loc->exitCount; ++selection)
        {
            unsigned to = londonExit(nr, selection);
            struct TCEventNode *edge = (struct TCEventNode *)GetNthNode(scene->std_succ, selection);
            assert(londonSceneId(to) == edge->EventNr);
            ++exits;
            if (!(scene->Moeglichkeiten & GO)) continue;
            uint32_t obj = GetObjNrOfLocation(to);
            Location dest = obj ? dbGetObject(obj) : NULL;
            int first = dest ? dest->OpenFromMinute : 0;
            int last = dest ? dest->OpenToMinute : 1439;
            int times[] = {0, first - 1, first, last, last + 1, 1439};
            for (unsigned t = 0; t < sizeof(times) / sizeof(*times); ++t)
            {
                if (times[t] < 0 || times[t] >= 1440) continue;
                SetMinute(times[t]);
                uint32_t result = StdHandle(GO);
                assert(result == (londonCanGo(nr, to, GetMinute) ? edge->EventNr : 0));
                denied += !result;
                ++attempts;
            }
        }
    }
    assert(scenes == 78 && exits == 123 && denied);
    printf("London: %u scenes, %u exits, %u GO attempts (%u denied) matched\n",
           scenes, exits, attempts, denied);
    return SCENE_THE_END;
}
