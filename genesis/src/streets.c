#include <genesis.h>
#include "london.h"
#include "streets.h"
#include "audio.h"
#include "effects.h"
#include "panel.h"
#include "travel.h"

typedef struct
{
    const u16 *data;
    u16 count;
    u8 picture, animation, frames, x, y, width, height;
} Street;

#include "street_data.h"

static const Street *active;
static const u16 *insets;
static u16 phase, elapsed;
static int currentMusic = -1;

static Music locationMusic(u16 location)
{
    switch (location)
    {
        case LONDON_HOTEL: case LONDON_ROOM: return MUSIC_HOTEL;
        case LONDON_PUB: return MUSIC_PUB;
        case LONDON_TOOLS: return MUSIC_SHOP;
        case LONDON_CARS: case LONDON_GARAGE: return MUSIC_CARS;
        case LONDON_POOLY: return MUSIC_DEALER;
        case LONDON_PARKER: return MUSIC_PARKER;
        case LONDON_MALOYA: return MUSIC_MALOYA;
        case LONDON_POLICE: return MUSIC_GLUDO;
        case LONDON_POLICE_OFFICE: return MUSIC_FAHNDUNG;
        case LONDON_KIOSK: return MUSIC_INVEST;
        case LONDON_STATION: return MUSIC_STATION;
        case LONDON_WALRUS: return MUSIC_BAR1;
        default: return MUSIC_STREET1;
    }
}

void streetStop(void)
{
    active = 0;
    currentMusic = -1;
}

void travelScene(u16 location)
{
    VDP_setEnable(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    if (!streetDraw(location)) streetDraw(LONDON_HOLLAND);
    panelInit(TILE_USER_INDEX + 720, 10);
    Music track = locationMusic(location);
    if (currentMusic != (int)track) audioPlay(track);
    currentMusic = track;
    if (location == LONDON_TAXI) effectsPlay(SFX_TAXI);
    if (location == LONDON_ROOM) effectsPlay(SFX_RING);
    VDP_setEnable(TRUE);
}

// Eight 2-bit tags per word: new tile on PAL0/2 or a full reused map entry.
// Patterns are already in display order. Only one map row needs scratch RAM.
static const u16 *drawMap(const u16 *data)
{
    u16 row[40];
    u16 next = TILE_USER_INDEX;
    for (u16 y = 0; y < 18; ++y)
    {
        for (u16 x = 0; x < 40; x += 8)
        {
            u16 flags = *data++;
            for (u16 i = 0; i < 8; ++i)
            {
                if (flags & 0x8000) row[x + i] = TILE_USER_INDEX + *data++;
                else row[x + i] = (flags & 0x4000) | next++;
                flags <<= 2;
            }
        }
        VDP_setTileMapDataRect(BG_B, row, 0, y, 40, 1, 40, CPU);
    }
    return data;
}

int streetDraw(unsigned short location)
{
    const LondonLocation *loc = londonLocation(location);
    active = 0;
    if (!loc || !loc->picture) return 0;
    for (u16 i = 0; i < sizeof(streets) / sizeof(streets[0]); ++i)
    {
        const Street *s = &streets[i];
        if (s->picture != loc->picture) continue;
        PAL_setPalette(PAL0, s->data, CPU);
        PAL_setPalette(PAL2, s->data + 16, CPU);
        const u16 *tiles = s->data + 32;
        VDP_loadTileData((const u32 *)tiles, TILE_USER_INDEX, s->count, DMA);
        insets = drawMap(tiles + s->count * 16);
        if (s->frames && loc->animation == s->animation)
        {
            active = s;
            phase = elapsed = 0;
        }
        return 1;
    }
    return 0;
}

void streetAnimate(void)
{
    const Street *s = active;
    if (!s) return;
    // Same three frames per second as the station sequence, on PAL and NTSC.
    const u16 hz = IS_PAL_SYSTEM ? 50 : 60;
    elapsed += 3;
    if (elapsed < hz) return;
    elapsed -= hz;
    const u16 cycle = 2 * (s->frames - 1);
    if (++phase == cycle) phase = 0;
    const u16 frame = phase < s->frames ? phase : cycle - phase;
    const u16 *map = insets + frame * s->width * s->height;
    VDP_setTileMapDataRectEx(BG_B, map, TILE_USER_INDEX, s->x, s->y,
                             s->width, s->height, s->width, DMA_QUEUE);
}
