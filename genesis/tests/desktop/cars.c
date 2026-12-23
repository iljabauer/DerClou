// Compare the cartridge overlays with the original Profi parking-lot blits.
#include "base/base.h"
#include "story/story.h"
#include "intro/intro.h"
#include "scenes/scenes.h"
#undef NDEBUG
#include <assert.h>

typedef struct
{
    const uint16_t *tiles, *palette, *map;
    uint16_t x, y, width, height, count;
} CarArt;
#include "car_art.h"

static uint32_t parking(void);
#define Menu(...) 0
#define PlayStory() parking()
#define tcIntro() ((void)0)
#include "base/base.c"
#undef tcIntro
#undef PlayStory
#undef Menu

// Each 8x8 pattern has two words per scanline, high nibble first.
static unsigned slotAt(const CarArt *art, unsigned x, unsigned y)
{
    unsigned col = x / 8 - art->x, row = y / 8 - art->y;
    if (col >= art->width || row >= art->height) return 0;
    unsigned tile = art->map[row * art->width + col];
    assert(tile < art->count);
    unsigned word = art->tiles[16 * tile + 2 * (y % 8) + (x % 8) / 4];
    return (word >> (12 - 4 * (x % 4))) & 15;
}

static unsigned vdpColor(const ubyte *rgb)
{
    unsigned color = 0;
    for (unsigned i = 0; i < 3; ++i)
        color |= ((rgb[i] * 7 + 127) / 255) << (1 + 4 * i);
    return color;
}

static uint32_t parking(void)
{
    unsigned total = 0, opaque = 0, black = 0, peak = 0;
    assert(bProfidisk && !GamePlayMode);
    assert(sizeof carStock / sizeof *carStock == Car_Fiat_634_N_1943);
    // Load the parking palette once. Clear just the pixel indices before
    // each tcBuyCar overlay so we can check transparency independently.
    gfxShow(27, GFX_NO_REFRESH | GFX_ONE_STEP | GFX_BLEND_UP, 0, -1, -1);
    for (unsigned id = Car_Jeep_1940; id <= Car_Fiat_634_N_1943; ++id)
    for (unsigned paint = 0; paint < 10; ++paint)
    {
        Car car = dbGetObject(id);
        assert(car && carStock[id-1][1] == car->ColorIndex);
        const unsigned char *variant = carVariants[carStock[id-1][0] + paint];
        const CarArt *art = &carArt[variant[0]];
        const uint16_t *colors = art->palette + 16 * variant[1];
        assert(car && art->count && art->count <= 375);
        assert(art->x + art->width <= 40 && art->y + art->height <= 18);
        if (art->count > peak) peak = art->count;
        ubyte *pixels = gfxGetGfxBoardBase(), palette[GFX_COLORTABLE_SIZE];
        memset(pixels, 0, 320 * 144);
        SetCarColors(paint);
        gfxShow(car->PictID, GFX_NO_REFRESH | GFX_OVERLAY, 0, -1, -1);
        gfxGetColorTableFromReg(palette);

        unsigned left = 40, top = 18, right = 0, bottom = 0;
        for (unsigned y = 0; y < 144; ++y)
            for (unsigned x = 0; x < 320; ++x)
            {
                unsigned index = pixels[y * 320 + x], slot = slotAt(art, x, y);
                unsigned color = vdpColor(palette + 3 * index);
                if ((index == 0) != (slot == 0) || (index && color != colors[slot]))
                {
                    fprintf(stderr, "Car %u at (%u,%u): SDL index %u (%03x), cartridge slot %u (%03x)\n",
                            id, x, y, index, color, slot, (unsigned)colors[slot]);
                    abort();
                }
                ++total;
                if (!index) continue;
                ++opaque;
                if (!color) ++black;
                if (x / 8 < left) left = x / 8;
                if (y / 8 < top) top = y / 8;
                if (x / 8 > right) right = x / 8;
                if (y / 8 > bottom) bottom = y / 8;
            }
        assert(art->x == left && art->y == top);
        assert(art->width == right + 1 - left && art->height == bottom + 1 - top);
    }
    assert(black && opaque < total);
    printf("Cars: 27 Profi overlays x 10 paints matched, %u pixels (%u opaque including %u black), %u tiles max\n",
           total, opaque, black, peak);
    return SCENE_THE_END;
}
