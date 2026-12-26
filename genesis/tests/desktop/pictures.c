// Included in the animations.py probe after its VDP stubs. Run the actual
// Profi story and clock handlers with fast waits, silent cues and no bubbles.
static unsigned pcTicks, pcStart, pcEnd, pcBlast, pcWait, pcSleep, pcFire, pcSuitcase;
static void waitTicks(unsigned ticks)
{
    pcTicks += ticks;
    if (!strcmp((char *)Handler.RunningAnimID, "Sleep")) pcSleep += ticks;
    if (!strcmp((char *)Handler.RunningAnimID, "Explo2")) pcFire += ticks;
}
static int said(const char *key)
{
    if (!strcmp(key, "ST_17_OLD_0")) pcStart = pcTicks;
    if (!strcmp(key, "ST_17_OLD_1")) pcEnd = pcTicks;
    if (!strcmp(key, "ST_15_OLD_1")) pcSuitcase = pcTicks;
    return 0;
}
#define Say(t,a,p,key) said(key)
#define inpDelay(n) waitTicks(n)
#define inpSetWaitTicks(n) (pcWait = (n))
#define inpWaitFor(...) (waitTicks(pcWait), INP_TIME)
#define sndPlayFX(s) do { if (!strcmp(s,"explosio.voc")) pcBlast = pcTicks; } while (0)
#define sndPlaySound(...) ((void)0)
#define gfxChangeColors(...) ((void)0)
#include "story/story.c"
#include "gameplay/gp_app.c"
#undef gfxChangeColors
#undef sndPlaySound
#undef sndPlayFX
#undef inpWaitFor
#undef inpSetWaitTicks
#undef inpDelay
#undef Say

static void checkRaster(void)
{
    unsigned pixelsChecked = 0;
    for (unsigned i = 0; i < sizeof raster_locations; ++i)
    {
        unsigned loc = raster_locations[i];
        unsigned b = GetObjNrOfBuilding(loc+1);
        assert(b == londonBuildingId(loc+1));
        startsWithAll(b, OLF_NORMAL, Object_LSArea);
        unsigned area = OL_NR(LIST_HEAD(ObjectList));
        lsInitRelations(area);
        lsInitObjectDB(b, area);
        lsSetRelations(area);
        const unsigned known[] = {0, 1, 127, 128, 254, 255};
        for (unsigned j = 0; j < sizeof known/sizeof *known; ++j)
        {
            lsShowRaster(area, known[j]);
            streetInterior(loc, known[j]);
            assert(!active && loaded == 720);
            for (int y = 0; y < 140; ++y)
                for (int x = 0; x < 320; ++x)
                {
                    u8 index = ((u8 *)l_wrp->p_BitMap)[y*320+x];
                    if (index > 15 || sample(x,y) != raster_colors[index ? index : 9])
                    {
                        fprintf(stderr,"Map %u, %u at %d,%d: index %u, got %x\n",
                                loc,known[j],x,y,index,sample(x,y));
                        abort();
                    }
                    ++pixelsChecked;
                }
        }
        lsDoneObjectDB(area);
    }
    assert(pixelsChecked == 25*6*320*140);
    printf("E2: matched %u raster pixels, 25 interiors at 0/1/127/128/254/255\n", pixelsChecked);
    streetStop();
}

static void checkJaguar(const Street *s)
{
    // Both desktop animations are offset from the still. Check the entire
    // enclosing tile rectangle, not just the portion that changes.
    timed = 1;
    stages = 0;
    for (unsigned pose = 0; pose < 2; ++pose)
    {
        PlayAnim(pose ? "Explo2" : "Explo1", pose ? 50 : 1, GFX_DONT_SHOW_FIRST_PIC);
        assert(Handler.destX == 150 && Handler.destY == 40);
        for (unsigned n = 0; n <= (pose ? 0 : 4); ++n)
        {
            Handler.WaitCounter = 1;
            animator();
        }
        VDP_setTileMapDataRectEx(BG_B, insets + pose*154, TILE_USER_INDEX, 15,5,14,11,14,DMA_QUEUE);
        for (unsigned y = 40; y < 128; ++y)
            for (unsigned x = 120; x < 232; ++x)
            {
                unsigned bank = cells[y/8][x/8] >> 14;
                unsigned pixel = ((u8 *)l_wrp->p_BitMap)[y*320+x];
                assert(sample(x,y) == s->data[bank*16 + lookup[bank][pixel]]);
            }
    }
    StopAnim();
    timed = stages = 0;
}

static void checkService(void)
{
    u8 rgb[768];
    gfxShow(26, GFX_NO_REFRESH | GFX_ONE_STEP, 0, -1, -1);
    gfxGetColorTable(gfxGetPicture(26)->us_CollId, rgb);
    travelScene(LONDON_GARAGE);
    for (unsigned pose = 1; pose <= 2; ++pose)
    {
        PlayAnim(pose == 1 ? "Reperatur" : "Umlackieren", pose == 1 ? 30000 : 3000,
                 GFX_DONT_SHOW_FIRST_PIC);
        assert(Handler.destX == 60 && Handler.destY == 50);
        animator();
        transfers = 0;
        streetService(pose);
        assert(transfers == 2720);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 80; ++x)
            {
                u8 index = ((u8 *)l_wrp->p_BitMap)[(50+y)*320+60+x];
                unsigned bank = overlay[6+y/8][8+x/8] >> 13;
                int best = 1000;
                u16 expected = 0;
                for (int j = 1; j < 16; ++j)
                {
                    u16 c = cram[bank*16+j];
                    int error = 0;
                    const int weight[] = {3,4,2};
                    for (int i = 0; i < 3; ++i)
                    {
                        int value = index ? (rgb[3*index+i]*7+127)/255 : 0;
                        int d = value - ((c >> (1+4*i)) & 7);
                        error += weight[i]*d*d;
                    }
                    if (error < best) { expected = c; best = error; }
                }
                assert(sample(64+x,48+y) == expected);
            }
        StopAnim();
        transfers = 0;
        streetService(0);
        assert(transfers == 160);
        for (int y = 6; y < 14; ++y)
            for (int x = 8; x < 18; ++x) assert(!overlay[y][x]);
    }
    transfers = 0;
    streetStop();
    puts("E2: repair and paint first poses matched with tile offset (+4,-2); service cleanup OK");
}

static void checkPictures(void)
{
    StopAnim();
    // Same palette conversion as the street probe; compare the exact
    // rectangles composited by SDL, including transparent source pixels.
    const unsigned cases[][3] = {
        {140,170,0}, {161,162,0}, {161,162,153}, {161,169,0}, {161,169,221},
        {141,172,0}, {141,157,0}, {173,174,0}, {158,165,0}, {163,152,0},
        {163,152,164}, {27,176,0}, {173,212,0}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i)
    {
        unsigned bg = cases[i][0], id = cases[i][1];
        gfxShow(bg, GFX_NO_REFRESH|GFX_ONE_STEP, 0, -1, -1);
        for (int j = 1; j < 3 && cases[i][j]; ++j)
        {
            id = cases[i][j];
            if (id == 212)
            {
                PlayAnim("Sleep", 30000, GFX_DONT_SHOW_FIRST_PIC);
                animator();
                assert(Handler.destX == 100 && Handler.destY == 30);
                StopAnim();
                continue;
            }
            int overlay = id == 170 || id == 162 || id == 172 || id == 174 || id == 152 || id == 164;
            gfxShow(id, GFX_NO_REFRESH | (overlay ? GFX_OVERLAY : GFX_ONE_STEP) |
                    (id == 221 ? GFX_BLEND_UP : 0), 0, -1, -1);
        }
        streetIllustration(id);
        assert(!active && loaded);
        const Street *s = streets;
        const Street *end = streets + sizeof streets/sizeof *streets;
        while (s < end && s->picture != id) ++s;
        assert(s < end);
        // colors() reads the last prepared collection. Reload the live
        // palette's sheet without disturbing the SDL framebuffer.
        gfxPrepareColl(gfxGetPicture(id == 221 ? id : bg)->us_CollId);
        active = s;
        colors();
        active = 0;
        struct Picture *p = gfxGetPicture(id);
        unsigned x0 = id == 212 ? 100 : p->us_DestX, y0 = id == 212 ? 30 : p->us_DestY;
        for (unsigned y = y0; y < min(140,y0+p->us_Height); ++y)
            for (unsigned x = x0; x < x0+p->us_Width; ++x)
            {
                unsigned bank = cells[y/8][x/8] >> 14;
                unsigned pixel = ((u8 *)l_wrp->p_BitMap)[y*320+x];
                if (sample(x,y) != s->data[bank*16 + lookup[bank][pixel]])
                {
                    fprintf(stderr,"Picture %u at %u,%u: index %u, %x vs %x\n",id,x,y,pixel,
                            sample(x,y),s->data[bank*16+lookup[bank][pixel]]);
                    abort();
                }
            }
        if (id == 176) checkJaguar(s);
    }
    assert(!gfxGetPicture(166)->us_CollId && !gfxGetPicture(166)->us_Width);
    u8 before[140*320];
    gfxShow(150,GFX_ONE_STEP|GFX_NO_REFRESH,0,-1,-1);
    memcpy(before,l_wrp->p_BitMap,sizeof before);
    gfxShow(166,GFX_ONE_STEP|GFX_NO_REFRESH,0,-1,-1);
    assert(!memcmp(before,l_wrp->p_BitMap,sizeof before));
    streetIllustration(166);
    assert(loaded && !active);
    puts("E2: 13 SDL inset rectangles + 2 Jaguar poses matched after palette conversion; 166 no-op verified");
}

static void pictures(unsigned hz)
{
    StopAnim();
    if (hz == 50)
    {
        checkRaster();
        checkPictures();
        checkService();
    }
    pcTicks = pcFire = 0;
    tcSabienInWalrus();
    assert(pcTicks == 180);
    tcDoneTerror();
    assert(pcBlast-pcStart == 150 && pcEnd-pcStart == 610 && pcFire == 260);
    pcTicks = 0;
    tcDone9thBurglary();
    assert(pcSuitcase == 150);
    unsigned sleep[] = {0,0,0};
    SetMinute(1400);
    pcSleep = 0;
    tcDoneBeautifullMorning();
    sleep[0] = pcSleep;
    SetMinute(1400);
    pcSleep = 0;
    tcDoneADream();
    sleep[1] = pcSleep;
    pcSleep = 0;
    tcRainyEvening();
    sleep[2] = pcSleep;
    assert(sleep[0] == 3990 && sleep[1] == 5570 && sleep[2] == 6440);
    timed = 1;
    const unsigned ids[] = {157,174,176,212,212,212};
    const unsigned ticks[] = {180,150,610,sleep[0],sleep[1],sleep[2]};
    for (unsigned i = 0; i < 6; ++i)
        for (int quick = 0; quick <= 1; ++quick)
        {
            stages = blasts = vtimer = 0;
            skip = quick ? 7 : 0;
            streetTimed(ids[i], ticks[i]);
            assert(vtimer == (quick ? 7 + (ids[i] == 176) : (ticks[i]*hz+30)/60));
            if (ids[i] == 176)
            {
                assert(blasts == 1 && stages == (quick ? 1 : 2));
                assert(maps[0] == blastFrame);
                if (!quick) assert(maps[0] == (150*hz+30)/60 && maps[1] == (350*hz+30)/60);
            }
            else assert(!blasts && !stages);
        }
    // Test every fresh advance, including both map swaps. Only a skip
    // before the first flash can start the blast.
    unsigned flash = (150*hz+30)/60, fire = (350*hz+30)/60;
    unsigned duration = (610*hz+30)/60;
    for (skip = 4; skip <= duration; ++skip)
    {
        stages = blasts = vtimer = 0;
        streetTimed(176, 610);
        assert(blasts == 1 && blastFrame == (skip < flash ? skip+1 : flash));
        assert(maps[0] == blastFrame);
        assert(stages == (skip < flash ? 1 : 2));
        assert(maps[stages-1] == (skip < fire ? skip+1 : fire));
        assert(vtimer == skip + (skip < fire));
    }
    printf("Jaguar: %u Hz, %u fresh advance frames, one blast each\n", hz, duration-3);
    stages = blasts = vtimer = 0;
    skip = 7;
    streetTimed(164, -1);
    assert(vtimer == skip && !blasts);
    timed = 0;
    printf("Animations: %u Hz, E2 SDL timings: kiss 180, suitcase 150, Jaguar 150+200+260, sleep %u/%u/%u; skips OK\n",
           hz, sleep[0],sleep[1],sleep[2]);
}
