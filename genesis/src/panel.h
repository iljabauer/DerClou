#ifndef CLOU_PANEL_H
#define CLOU_PANEL_H

// Text plane: 40 columns, up to 10 rows, anchored to the bottom of the screen.
// MENU.FNT uses $ for the pound sign and these extra glyphs after ASCII.
#define AE "\177"
#define OE "\200"
#define UE "\201"
enum { PANEL_FONT_COUNT = 98, GOLD = 1, PAPER = 3 };
enum { PAD_UP = 1, PAD_DOWN = 2, PAD_LEFT = 4, PAD_RIGHT = 8,
       PAD_B = 16, PAD_C = 32, PAD_A = 64, PAD_START = 128 };

// One staging buffer for opening pages and dialogue. Reuse after VBlank.
typedef union {
    unsigned short words[96 * 16];
    unsigned long lines[96 * 8];
} PanelBatch;
extern PanelBatch panelBatch;

void panelInit(unsigned short firstTile, unsigned short height);
void panelClear(void);
void label(unsigned short x, unsigned short y, const char *text, unsigned short color);
// After labels, before panelShow: place the original Say picture beside them.
enum { HINT_SPEAK = 1, HINT_REPLY, HINT_TAXI, HINT_STORY, HINT_ANSWER };
void panelPortrait(unsigned short picture, unsigned short hints);
void panelShow(void);
unsigned short padRead(void);
unsigned short nextFrame(void);

#endif
