// Probe the original Profi LOOK data and drawing calls, bypassing story locks.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "scenes/scenes.h"
#include "planing/guards.h"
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

#define TRACE(...) do { printf("MAP "); printf(__VA_ARGS__); puts(""); } while (0)
static int raster;
static void measure(LSObject o, uword *x, uword *y, uword *right, uword *bottom)
{
    lsCalcExactSize(o, x, y, right, bottom);
    if (raster) TRACE("visible %u", dbGetObjectNr(o));
}
#define lsCalcExactSize measure
#define gfxMoveCursor(rp,x,y) TRACE("link %u %u", dbGetObjectNr(lso1), dbGetObjectNr(lso2))
#define gfxDraw(rp,x,y) ((void)0)
#include "landscap/raster.c"
#undef lsCalcExactSize
#undef gfxMoveCursor
#undef gfxDraw

#define gfxMoveCursor(rp,x,y) TRACE("start %u %u %u", OL_NR(n), x, y)
#define gfxDraw(rp,x,y) TRACE("go %u %u", x, y)
#include "planing/guards.c"
#undef gfxMoveCursor
#undef gfxDraw

#include "present/present_p.h"
static void sheet(uint32_t id, const char *key, void (*init)(uint32_t, LIST *, LIST *))
{
    LIST *labels = txtGoKey(PRESENT_TXT, (char *)key), *data = CreateList(0);
    init(id, data, labels);
    if (init == InitOneLootPresent)
    {
        assert(GetNrOfNodes(data) == 4);
        printf("MAP loot %u", id);
        for (int i = 1; i < 4; ++i)
            printf(" %s", ((struct presentationInfo *)GetNthNode(data, i))->extendedText);
        puts("");
    }
    else TRACE("object %u %u", id, ((LSObject)dbGetObject(id))->uch_Chained);
    RemoveList(data);
    RemoveList(labels);
}
#define Present sheet
#include "scenes/inside.c"
#undef Present

static uint32_t probe(void)
{
    setbuf(stdout, NULL);
    assert(bProfidisk && !GamePlayMode && txtGetLanguage() == TXT_LANG_GERMAN);
    Config.VoiceVolume = 0;
    for (unsigned b = 509000; b <= 509108; ++b)
    {
        if (!dbIsObject(b, Object_Building)) continue;
        consistsOfAll(b, OLF_PRIVATE_LIST, Object_LSArea);
        LIST *areas = ObjectListPrivate;
        for (NODE *n = LIST_HEAD(areas); NODE_SUCC(n); n = NODE_SUCC(n))
        {
            lsInitRelations(OL_NR(n));
            lsInitObjectDB(b, OL_NR(n));
        }
        lsLoadGlobalData(b, OL_NR(LIST_HEAD(areas)));
        for (NODE *n = LIST_HEAD(areas); NODE_SUCC(n); n = NODE_SUCC(n))
        {
            unsigned area = OL_NR(n);
            TRACE("floor %u", area);
            lsSetRelations(area);
            raster = 1;
            lsShowRaster(area, 128);
            raster = 0;
            SetObjectListAttr(OLF_PRIVATE_LIST, Object_LSObject);
            AskAll(dbGetObject(area), ConsistOfRelationID, BuildObjectList);
            LIST *objects = ObjectListPrivate;
            for (NODE *p = LIST_HEAD(objects); NODE_SUCC(p); p = NODE_SUCC(p))
                if (((LSObject)OL_DATA(p))->ul_Status & (1L << Const_tcACCESS_BIT))
                    tcShowObjectData(area, p, 255);
            RemoveList(objects);
            grdDraw(l_wrp, b, area);
        }
        for (NODE *n = LIST_HEAD(areas); NODE_SUCC(n); n = NODE_SUCC(n))
            lsDoneObjectDB(OL_NR(n));
        RemoveList(areas);
    }
    TRACE("done");
    return SCENE_THE_END;
}
