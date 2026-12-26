// SDL2 backend for the cartridge's panel and static London backdrops.
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "preview.h"
#include "london.h"
#include "travel.h"
#include "streets.h"
#include "panel.h"
#include "panel_font.h"
#include "portrait.h"

typedef struct {
    const unsigned short *data;
    const unsigned char *codes;
    unsigned short count;
    unsigned char picture, animation, frames, x, y, width, height, wait;
} Street;
#include "street_data.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_GameController *pad;
static Controller script;
static Uint32 pixels[224][320];
static char rows[10][41];
static Uint8 rowGold[10];
static unsigned short height, held;

static void fail(void)
{
    fprintf(stderr, "SDL: %s\n", SDL_GetError());
    exit(EXIT_FAILURE);
}

static void shutdownPreview(void)
{
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

void previewInit(Controller controller)
{
    script = controller;
    if (script)
    {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) fail();
    atexit(shutdownPreview);
    if (script)
    {
        int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
                                              SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
        if (index < 0 || !(pad = SDL_GameControllerOpen(index))) fail();
    }
    int scale = script ? 1 : 3;
    window = SDL_CreateWindow("Der Clou! - Genesis SDL", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              320 * scale, 224 * scale, script ? SDL_WINDOW_HIDDEN : 0);
    if (!window || !(renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE))) fail();
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, 320, 224);
    if (!texture) fail();
}

// Two words per scanline, high nibble first. Genesis CRAM is 0BGR.
static void tile(int x, int y, const Uint16 *words, const Uint16 *palette)
{
    for (int i = 0; i < 64; ++i)
    {
        int c = palette[(words[i / 4] >> (12 - 4 * (i % 4))) & 15];
        pixels[8*y + i/8][8*x + i%8] = ((c & 14) << 16 | (c & 0xe0) << 4 | c >> 8) * 17;
    }
}

// Expand the pattern bank; the packed map follows the last literal row.
static const Uint16 *patterns(const Street *s, Uint16 tiles[][16])
{
    const Uint8 *codes = s->codes;
    const Uint16 *dictionary = s->data + 32;
    const Uint16 *src = dictionary + 512;
    for (unsigned i = 0; i < s->count; ++i)
    {
        Uint16 *out = tiles[i];
        unsigned mask = *codes++;
        for (int j = 0; j < 8; ++j)
        {
            const Uint16 *row = src;
            if (mask & (128 >> j)) row = dictionary + 2 * *codes++;
            else src += 2;
            out[2*j] = row[0];
            out[2*j + 1] = row[1];
        }
    }
    return src;
}

void travelScene(unsigned short location)
{
    panelInit(0, 10);
    memset(pixels, 0, sizeof pixels);
    const LondonLocation *loc = londonLocation(location);
    if (!loc) return;
    unsigned picture = location == 64 ? 169 : loc->picture; // prison composite
    if (!picture && loc->exitCount == 1)
    {
        const LondonLocation *outside = londonLocation(londonExit(location, 0));
        if (outside) picture = outside->picture;
    }
    streetIllustration(picture);
}

void streetStoryMusic(unsigned long scene) { (void)scene; }
void streetObserve(int active) { (void)active; }
// Panel diagnostic only: retain the exterior and show the initial still.
void streetInterior(unsigned short location, unsigned short knowledge) { (void)knowledge; travelScene(location); }
void streetTimed(unsigned short picture, short ticks) { (void)ticks; streetIllustration(picture); }

void streetIllustration(unsigned short picture)
{
    for (unsigned i = 0; i < SDL_arraysize(streets); ++i)
    {
        const Street *s = &streets[i];
        if (s->picture != picture) continue;
        Uint16 tiles[40 * 18][16];
        const Uint16 *map = patterns(s, tiles);
        // Tags 0/1: next tile on PAL0/2, 2: explicit entry, 3: repeat last.
        Uint16 flags = 0, next = 0, entry = 0;
        for (int j = 0; j < 40 * 18; ++j)
        {
            if (!(j % 8)) flags = *map++;
            if (!(flags & 0x8000)) entry = (flags & 0x4000) | next++;
            else if (!(flags & 0x4000)) entry = *map++;
            tile(j % 40, j / 40, tiles[entry & 0x7ff], s->data + (entry & 0x4000 ? 16 : 0));
            flags <<= 2;
        }
        return;
    }
}

void panelInit(unsigned short firstTile, unsigned short count)
{
    (void)firstTile;
    height = count < 10 ? count : 10;
}

void panelClear(void)
{
    memset(rowGold, 0, sizeof rowGold);
    for (int y = 0; y < height; ++y) memset(rows[y], ' ', 40);
    memset(pixels + 224 - height * 8, 0x22, height * 8 * sizeof pixels[0]);
}

void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    static const Uint16 gold[] = {0, 0x222, 0x4ae}, paper[] = {0, 0x222, 0xcee};
    if (y >= height) return;
    if (color == GOLD) rowGold[y] = 1;
    while (*text && x < 40)
    {
        unsigned glyph = (unsigned char)*text++ - 32u;
        if (glyph >= PANEL_FONT_COUNT) glyph = '?' - 32;
        rows[y][x] = glyph + 32;
        tile(x++, 28 - height + y, hud_tiles + 16 * glyph, color == GOLD ? gold : paper);
    }
}

void panelPortrait(unsigned short picture, unsigned short hints)
{
    (void)hints;
    static const Uint16 paper[] = {0, 0x222, 0xcee};
    const Portrait *face = portraitFor(picture);
    if (!face || height != 10) return;
    Uint16 tiles[FACE_TILES * 16];
    portraitDecode(face, tiles);
    for (int y = 0; y < 9; ++y)
    {
        Uint8 glyphs[40] = {0};
        unsigned int line[30 * 8];
        for (int x = 0; x < 38; ++x) glyphs[x] = rows[y][x+1] - 32;
        portraitLine(glyphs, line);
        for (int x = 0; x < 8; ++x)
            tile(1+x, 18+y, tiles + 16 * (y*8+x), face->palette);
        tile(9, 18+y, hud_tiles, paper);
        for (int x = 0; x < SPEECH_WIDTH; ++x)
        {
            Uint16 words[16];
            for (int i = 0; i < 8; ++i)
            {
                words[2*i] = line[8*x+i] >> 16;
                words[2*i+1] = line[8*x+i];
            }
            tile(10+x, 18+y, words, rowGold[y] ? face->palette : paper);
        }
    }
}

void panelShow(void)
{
    static int captured;
    if (SDL_UpdateTexture(texture, NULL, pixels, sizeof pixels[0]) < 0 ||
        SDL_RenderCopy(renderer, texture, NULL, NULL) < 0) fail();
    if (script && !captured)
    {
        SDL_Surface *frame = SDL_CreateRGBSurfaceWithFormat(0, 320, 224, 32, SDL_PIXELFORMAT_RGB888);
        if (!frame || SDL_RenderReadPixels(renderer, NULL, frame->format->format, frame->pixels, frame->pitch) < 0 ||
            SDL_SaveBMP(frame, "build/genesis/sdl/station.bmp") < 0) fail();
        SDL_FreeSurface(frame);
        captured = 1;
    }
    SDL_RenderPresent(renderer);
}

unsigned short padRead(void) { return held; }

unsigned short nextFrame(void)
{
    // Both tables follow the low-to-high bits in panel.h.
    static const SDL_Scancode keys[] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
        SDL_SCANCODE_RIGHT, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_SPACE, SDL_SCANCODE_RETURN,
        SDL_SCANCODE_Z, SDL_SCANCODE_Y, SDL_SCANCODE_X};
    static const SDL_GameControllerButton buttons[] = {SDL_CONTROLLER_BUTTON_DPAD_UP,
        SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_START,
        SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER};
    static Uint64 deadline;
    if (script)
    {
        unsigned mask = script(rows);
        for (unsigned i = 0; i < SDL_arraysize(buttons); ++i)
            if (SDL_JoystickSetVirtualButton(SDL_GameControllerGetJoystick(pad), buttons[i], (mask >> i) & 1) < 0)
                fail();
    }
    else
    {
        Uint64 now = SDL_GetTicks64() * 60;
        if (deadline > now) SDL_Delay((deadline - now) / 60);
        deadline = SDL_max(deadline, now) + 1000;
    }
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_QUIT) exit(script ? EXIT_FAILURE : EXIT_SUCCESS);
        if (!script && !pad && event.type == SDL_CONTROLLERDEVICEADDED)
            pad = SDL_GameControllerOpen(event.cdevice.which);
        if (pad && !SDL_GameControllerGetAttached(pad)) { SDL_GameControllerClose(pad); pad = NULL; }
    }
    const Uint8 *keyboard = SDL_GetKeyboardState(NULL);
    if (keyboard[SDL_SCANCODE_ESCAPE]) exit(EXIT_SUCCESS);
    held = 0;
    for (unsigned i = 0; i < SDL_arraysize(keys); ++i)
        if (keyboard[keys[i]] || (pad && SDL_GameControllerGetButton(pad, buttons[i]))) held |= 1u << i;
    return held;
}
