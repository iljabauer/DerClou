#ifndef CLOU_PANEL_H
#define CLOU_PANEL_H

// Text plane: 40 columns, up to 10 rows, anchored to the bottom of the screen.
// MENU.FNT uses $ for the pound sign and these extra glyphs after ASCII.
#define AE "\177"
#define OE "\200"
#define UE "\201"
enum { PANEL_FONT_COUNT = 98, GOLD = 1, PAPER = 3 };
enum { PAD_UP = 1, PAD_DOWN = 2, PAD_LEFT = 4, PAD_RIGHT = 8,
       PAD_B = 16, PAD_C = 32, PAD_A = 64, PAD_START = 128,
       PAD_Z = 256, PAD_Y = 512, PAD_X = 1024 };

// One staging buffer for opening pages and dialogue. Reuse after VBlank.
typedef union {
    unsigned short words[96 * 16];
    unsigned long lines[96 * 8];
} PanelBatch;
extern PanelBatch panelBatch;

// Static overlays share the opening's tile dictionary. Load with display off.
enum { INTRO_HINT, ROLL_HINT, END_CARD };
void panelStill(unsigned short index, unsigned short firstTile);

void panelInit(unsigned short firstTile, unsigned short height);
void panelClear(void);
void label(unsigned short x, unsigned short y, const char *text, unsigned short color);
static inline void clockLabel(unsigned x, unsigned y, unsigned minute, unsigned color)
{
    char time[] = "00:00";
    time[0] += minute / 600;
    time[1] += minute / 60 % 10;
    time[3] += minute % 60 / 10;
    time[4] += minute % 10;
    label(x, y, time, color);
}
// After labels, before panelShow: add the Say picture (0 centers text only).
enum { HINT_SPEAK = 1, HINT_REPLY, HINT_TAXI, HINT_STORY, HINT_ANSWER, HINT_FAST };
void panelPortrait(unsigned short picture, unsigned short hints);
void panelShow(void);

// Live game panels use resident patterns only. Buttons: A/B/C, S (Start),
// + or / for chords or alternatives, * for the pad, ^v and <> for arrows.
enum { HUD_TILES = PANEL_FONT_COUNT + 30 };
enum { HUD_ENTRY, HUD_ALARM, HUD_LOOT, HUD_CHECK };
#ifdef __m68k__
void hudInit(unsigned short firstTile, unsigned short height);
void hudTitle(unsigned short x, const char *text);
void hudHint(unsigned short x, unsigned short y, const char *buttons, const char *text);
void hudRule(unsigned short y);
void hudSelect(unsigned short y);
void hudIcon(unsigned short x, unsigned short y, unsigned short mark);
void hudProgress(unsigned short filled);
#else
#define hudInit panelInit
#define hudTitle(x, title) label(x, 0, title, GOLD)
#define hudRule(y) ((void)0)
#define hudSelect(y) ((void)0)
#define hudIcon(x, y, mark) ((void)0)
static inline void hudHint(unsigned short x, unsigned short y, const char *buttons, const char *text)
{
    while (*buttons)
    {
        char key[] = {*buttons++, 0};
        const char *s = *key == '<' ? "Links" : *key == '>' ? "Rechts" : *key == 'S' ? "Start" : key;
        label(x, y, s, GOLD);
        while (*s++) ++x;
    }
    label(x, y, " ", PAPER);
    label(x+1, y, text, PAPER);
}
#endif

// Modal menus: title at (1,0), optional right-aligned fields after a gap,
// body on rows 2..8. A '>' in column 1 marks a choice starting in column 3.
// Separate button commands by two spaces: "A Kaufen  C Verkaufen  B Zurück".
// Row 1 is reserved for pagination. Call once in place of panelShow().
// Returns any new button press during the vehicle upload, otherwise 0.
enum { MENU_NORMAL, MENU_WALK };
// Before the first Information detail menu, request its picture on BG_A.
// The picture stays across pages. Pass 0 when closing the details.
#ifdef __m68k__
void panelInset(unsigned short picture);
// Marc's parking lot or garage. Clear with panelCar(0, 0) before a portrait.
void panelCar(unsigned short id, unsigned short color);
unsigned short panelMenu(unsigned short layout, const char *keys);
#else
static inline void panelInset(unsigned short picture) { (void)picture; }
static inline void panelCar(unsigned short id, unsigned short color) { (void)id; (void)color; }
static inline unsigned short panelMenu(unsigned short layout, const char *keys)
{
    (void)layout;
    label(1, 9, keys, GOLD);
    panelShow();
    return 0;
}
#endif
void requirePad(int music);
unsigned short padRead(void);
unsigned short nextFrame(void);

#endif
