#include "travel.h" // stdint.h before the SGDK aliases
#include <genesis.h>
#include "london.h"
#include "streets.h"
#include "audio.h"
#include "effects.h"
#include "panel.h"

typedef struct
{
    const u16 *data;
    const u8 *codes;
    u16 count;
    u8 picture, animation, frames, x, y, width, height, wait;
} Street;

#include "street_data.h"
#include "telephone_data.h"

typedef struct
{
    u16 left, right;
    u8 top, bottom, color, threshold;
} RasterSpan;
#include "interior_data.h"

_Static_assert(sizeof raster_tiles == 720 * 32, "AUTOMAP must fit the street tile bank");

static const Street *active;
static const u16 *insets;
static u16 phase, delay, lastFrame, animSeed;
static u16 currentLocation = LONDON_NONE;
static int currentMusic = -1;
static u16 currentKnowledge;

static Music locationMusic(u16 location)
{
    switch (location)
    {
        case LONDON_HOTEL: case LONDON_ROOM: return MUSIC_HOTEL;
        case LONDON_PUB: return MUSIC_PUB;
        case LONDON_TOOLS: return MUSIC_SHOP;
        case LONDON_CARS: case LONDON_PARKING: case LONDON_GARAGE: return MUSIC_CARS;
        case LONDON_POOLY: return MUSIC_DEALER;
        case LONDON_PARKER: return MUSIC_PARKER;
        case LONDON_MALOYA: return MUSIC_MALOYA;
        case LONDON_POLICE: return MUSIC_GLUDO;
        case LONDON_POLICE_OFFICE: return MUSIC_FAHNDUNG;
        case LONDON_KIOSK: return MUSIC_INVEST;
        case LONDON_STATION: return MUSIC_STATION;
        case LONDON_WALRUS: return MUSIC_BAR1;
        case 62: return MUSIC_SABIEN;
        case 63: return MUSIC_SOUTH;
        case 60: case 64: return MUSIC_END;
    }
    // tcPlayStreetSound: SCENE_PROFI_21..28 are not in building ID order.
    switch (londonSceneId(location))
    {
        case 52428800UL: return MUSIC_SND21;
        case 51380224UL: return MUSIC_SND22;
        case 48496640UL: return MUSIC_SND23;
        case 51904512UL: return MUSIC_SND24;
        case 47972352UL: return MUSIC_SND25;
        case 50855936UL: return MUSIC_SND26;
        case 50069504UL: return MUSIC_SND27;
        case 50593792UL: return MUSIC_SND28;
        default: return MUSIC_STREET1;
    }
}

static void playMusic(Music track)
{
    if (currentMusic != (int)track) audioPlay(track);
    currentMusic = track;
}

void streetObserve(int observing)
{
    playMusic(observing ? MUSIC_INVEST : locationMusic(currentLocation));
}

void streetStoryMusic(unsigned long scene)
{
    // story.c explicitly changes the score during these interruptions.
    switch (scene)
    {
        case 35913728UL: case 36175872UL: case 36438016UL: case 39059456UL:
            playMusic(MUSIC_SABIEN);
            break;
        case 44040192UL: case 41418752UL:
            playMusic(MUSIC_SOUTH);
            break;
    }
}

void streetStop(void)
{
    active = 0;
    currentLocation = LONDON_NONE;
    currentMusic = -1;
}

static int drawLocation(u16 location, u16 knowledge);

void streetInterior(u16 location, u16 knowledge)
{
    // Menus redraw their own panels. Keep the backdrop, animation phase and
    // arrival sounds intact, including on static streets where active is null.
    if (location != LONDON_NONE && location == currentLocation && currentKnowledge == knowledge) return;
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    if (drawLocation(location, knowledge)) currentLocation = location;
    currentKnowledge = knowledge;
    panelInit(TILE_USER_INDEX + 720, 10);
    playMusic(locationMusic(location));
    if (location == LONDON_TAXI) effectsPlay(SFX_TAXI);
    if (location == LONDON_ROOM) effectsPlay(SFX_RING);
    VDP_setEnable(TRUE);
}

void travelScene(u16 location)
{
    streetInterior(location, 0);
}

// Expand directly into a small DMA batch, never a full screen in work RAM.
static const u16 *loadPatterns(const Street *s)
{
    static u16 batch[16 * 16];
    const u8 *codes = s->codes;
    const u16 *dictionary = s->data + 32;
    const u16 *src = dictionary + 512;
    u32 frame = vtimer;
    for (u16 first = 0; first < s->count; first += 16)
    {
        u16 count = min(16, s->count - first);
        u16 *out = batch;
        // Each tile starts with a mask: dictionary index or literal row.
        for (u16 i = 0; i < count; ++i)
        {
            u16 mask = *codes++;
            for (u16 j = 0; j < 8; ++j)
            {
                if (mask & 128)
                {
                    const u16 *line = dictionary + 2 * *codes++;
                    *out++ = line[0];
                    *out++ = line[1];
                }
                else
                {
                    *out++ = *src++;
                    *out++ = *src++;
                }
                mask <<= 1;
            }
        }
        VDP_loadTileData((const u32 *)batch, TILE_USER_INDEX + first, count, DMA);
        // Decompression may cross several VBlanks with the display disabled.
        if (frame != vtimer)
        {
            frame = vtimer;
            audioTick();
        }
    }
    return src;
}

// Eight 2-bit tags per word: new tile on PAL0/2, explicit entry or repeat.
// Patterns are already in display order. Only one map row needs scratch RAM.
static const u16 *drawMap(const u16 *data)
{
    u16 row[40];
    u16 next = TILE_USER_INDEX;
    u16 last = 0;
    for (u16 y = 0; y < 18; ++y)
    {
        for (u16 x = 0; x < 40; x += 8)
        {
            u16 flags = *data++;
            for (u16 i = 0; i < 8; ++i)
            {
                if (!(flags & 0x8000)) last = (flags & 0x4000) | next++;
                else if (!(flags & 0x4000)) last = TILE_USER_INDEX + *data++;
                row[x + i] = last;
                flags <<= 2;
            }
        }
        VDP_setTileMapDataRect(BG_B, row, 0, y, 40, 1, 40, CPU);
    }
    return data;
}

static int drawPicture(u16 picture, u16 animation)
{
    // Only travelScene installs a reusable location backdrop.
    currentLocation = LONDON_NONE;
    active = 0;
    if (!picture) return 0;
    for (u16 i = 0; i < sizeof(streets) / sizeof(streets[0]); ++i)
    {
        const Street *s = &streets[i];
        if (s->picture != picture) continue;
        PAL_setPalette(PAL0, s->data, CPU);
        PAL_setPalette(PAL2, s->data + 16, CPU);
        insets = drawMap(loadPatterns(s));
        if (s->frames && animation == s->animation)
        {
            active = s;
            phase = 0;
            animSeed = s->animation;
            lastFrame = vtimer - 1;
            delay = IS_PAL_SYSTEM ? 50 : 60; // PlayAnim: first pose after one tick
        }
        return 1;
    }
    return 0;
}

// Fill a single 8-row strip directly in tile order. The source rectangles
// have inclusive bounds. Never allocate a full 320x140 image in work RAM.
static void raster(u16 index, u16 knowledge)
{
    const u16 *offset = raster_offsets + index * 18;
    u16 *strip = panelBatch.words;
    u32 frame = vtimer;
    PAL_setPalette(PAL0, raster_colors, CPU);
    for (u16 y = 0; y < 18; ++y)
    {
        const u16 *source = raster_tiles + 640*y;
        for (u16 i = 0; i < 640; ++i) strip[i] = source[i];
        for (const RasterSpan *s = raster_spans + offset[y]; s < raster_spans + offset[y+1]; ++s)
        {
            if (s->threshold > knowledge) continue;
            const u16 color = s->color * 0x1111u;
            for (u16 x = s->left & ~3u; x <= s->right; x += 4)
            {
                u16 mask = 0xffff;
                if (x < s->left) mask >>= 4*(s->left-x);
                if (x+3 > s->right) mask &= 0xffffu << (4*(x+3-s->right));
                u16 *word = strip + (x/8)*16 + ((x/4)&1);
                for (u16 row = s->top; row <= s->bottom; ++row)
                    word[2*row] = (word[2*row] & ~mask) | (color & mask);
            }
            if (frame != vtimer) { frame = vtimer; audioTick(); }
        }
        u16 first = TILE_USER_INDEX + 40*y;
        VDP_loadTileData((const u32 *)strip, first, 40, DMA);
        for (u16 x = 0; x < 40; ++x) strip[x] = first + x;
        VDP_setTileMapDataRect(BG_B, strip, 0, y, 40, 1, 40, CPU);
        if (frame != vtimer) { frame = vtimer; audioTick(); }
    }
}

static int drawLocation(u16 location, u16 knowledge)
{
    const LondonLocation *loc = londonLocation(location);
    if (!loc) return drawPicture(0, 0);
    // DoneInsideHouse replaces the empty ANIMD entry with picture 154
    // and lsShowRaster. The kiosk has no such handler.
    for (u16 i = 0; i < sizeof raster_locations; ++i)
        if (raster_locations[i] == location)
        {
            drawPicture(0, 0);
            raster(i, knowledge);
            return 1;
        }
    u16 picture = location == 64 ? 169 : loc->picture;
    if (!picture && loc->exitCount == 1)
    {
        const LondonLocation *outside = londonLocation(londonExit(location, 0));
        if (outside) picture = outside->picture;
    }
    return drawPicture(picture, loc->animation);
}

int streetDraw(unsigned short location)
{
    return drawLocation(location, 0);
}

void streetIllustration(unsigned short picture)
{
    // tcTelefon borrows one room color and six sparse BG_A cells. Swap
    // both maps and the color together, keeping the live panel and music.
    if (currentLocation == LONDON_ROOM && (picture == 175 || picture == 173))
    {
        static const u16 blank = 0;
        const u16 call = picture == 175;
        const u16 count = sizeof phone_tiles / 32, first = TILE_USER_INDEX + 720 - count;
        if (call) VDP_loadTileData((const u32 *)phone_tiles, first, count, DMA_QUEUE);
        PAL_setColors(15, phone_colors + call, 1, DMA_QUEUE);
        VDP_setTileMapDataRectEx(BG_B, call ? phone_map : room_map, call ? first : TILE_USER_INDEX,
                                 15, 5, 10, 8, 10, DMA_QUEUE);
        for (u16 i = 0; i < sizeof phone_masks / sizeof *phone_masks; i += 3)
            VDP_setTileMapDataRectEx(BG_A, call ? phone_masks + i + 2 : &blank, call ? first : 0,
                                     phone_masks[i], phone_masks[i+1], 1, 1, 1, DMA_QUEUE);
        nextFrame();
        return;
    }
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    drawPicture(picture, 0);
    VDP_setEnable(TRUE);
}

void streetService(u16 pose)
{
    if (pose > 2 || currentLocation != LONDON_GARAGE) return;
    // Center on the nearest tile to ANIMD (60,50). Borrow the last 80
    // patterns of GARAGE. The car stays in the hidden menu bank.
    static const u16 blank[80] = {0};
    u16 first = TILE_USER_INDEX + 720 - 80;
    if (pose)
    {
        u16 offset = (pose - 1) * 80;
        VDP_loadTileData((const u32 *)(service_tiles + offset * 16), first, 80, DMA_QUEUE);
        VDP_setTileMapDataRectEx(BG_A, service_maps + offset, first, 8, 6, 10, 8, 10, DMA_QUEUE);
    }
    else VDP_setTileMapDataRect(BG_A, blank, 8, 6, 10, 8, 10, DMA_QUEUE);
}

void streetTimed(u16 picture, short ticks)
{
    if (!ticks) return;
    u16 held = padRead();
    u16 location = currentLocation;
    streetIllustration(picture);
    // Time only the visible still. nextFrame services audio and the pad;
    // a held button from the previous page must not skip the sequence.
    u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    u16 frames = ticks < 0 ? 0 : ((u32)ticks * hz + 30) / 60;
    u16 blast = (150 * hz + 30) / 60, fire = (350 * hz + 30) / 60;
    for (u16 elapsed = 0; !frames || elapsed < frames; ++elapsed)
    {
        // tcDoneTerror: one sample at the first flash. Both 14x11 maps
        // are resident, so there is no decompression gap between stages.
        if (picture == 176 && (elapsed+1 == blast || elapsed+1 == fire))
        {
            if (elapsed+1 == blast) effectsPlay(SFX_BLAST);
            VDP_setTileMapDataRectEx(BG_B, insets + (elapsed+1 == fire ? 154 : 0),
                                     TILE_USER_INDEX, 15, 5, 14, 11, 14, DMA_QUEUE);
        }
        u16 now = nextFrame();
        if (now & ~held & (PAD_A | PAD_START | PAD_B))
        {
            if (picture == 176 && elapsed+1 < fire)
            {
                if (elapsed+1 < blast) effectsPlay(SFX_BLAST);
                VDP_setTileMapDataRectEx(BG_B, insets + 154, TILE_USER_INDEX,
                                         15, 5, 14, 11, 14, DMA_QUEUE);
                nextFrame();
            }
            break;
        }
        held = now;
    }
    if (picture == 157) streetIllustration(141);
    if (picture == 174 || picture == 212)
    {
        streetIllustration(173);
        // A restored hotel is already the static location backdrop. Avoid
        // reloading it (and replaying the arrival ring) on the next menu.
        if (location == LONDON_ROOM) currentLocation = location;
    }
}

void streetAnimate(void)
{
    const Street *s = active;
    if (!s) return;
    // inpDoPseudoMultiTasking: nominally 60 ticks/s. Include VBlanks spent
    // uploading panels and carry fractional PAL ticks into the next wait.
    const u16 now = vtimer;
    u32 elapsed = (u32)(u16)(now - lastFrame) * 60;
    lastFrame = now;
    if (elapsed < delay)
    {
        delay -= elapsed;
        return;
    }
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    const u16 cycle = 2 * (s->frames - 1);
    u16 frame;
    do
    {
        elapsed -= delay;
        frame = phase < s->frames ? phase : cycle - phase;
        if (++phase == cycle) phase = 0;
        // animator: PictureRate + CalcRandomNr(0, 3). Keep the cosmetic
        // draws independent of game state and identical in both regions.
        animSeed = (u16)(animSeed * 25173u + 13849u);
        delay = (s->wait + (((u32)animSeed * 3) >> 16)) * hz;
    } while (elapsed >= delay);
    delay -= elapsed;
    const u16 *map = insets + frame * s->width * s->height;
    VDP_setTileMapDataRectEx(BG_B, map, TILE_USER_INDEX, s->x, s->y,
                             s->width, s->height, s->width, DMA_QUEUE);
}
