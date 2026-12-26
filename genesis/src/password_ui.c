#include "password.h"
#include "panel.h"

enum { LINE = 28, PAGE = 5 * LINE };
_Static_assert(PASSWORD_MAX <= 99 * PAGE && PASSWORD_MAX <= 9999, "password display width");
static char passwordText[PASSWORD_MAX + 1];

static void number(unsigned x, unsigned y, unsigned value)
{
    char text[6];
    char *p = text + sizeof text - 1;
    *p = 0;
    do { *--p = '0' + value % 10; value /= 10; } while (value);
    label(x, y, p, PAPER);
}

static void line(unsigned offset, unsigned length, unsigned row)
{
    for (unsigned i = 0; i < LINE && offset + i < length; ++i)
    {
        char ch[] = {passwordText[offset+i], 0};
        label(3 + i + i/4, row, ch, (i/4) & 1 ? PAPER : GOLD);
    }
}

static unsigned press(unsigned *held)
{
    for (;;)
    {
        unsigned now = nextFrame(), pressed = now & ~*held;
        *held = now;
        if (pressed) return pressed;
    }
}

void passwordShow(const Campaign *campaign)
{
    unsigned n = passwordEncode(campaign, passwordText);
    unsigned held = padRead(), first = 0;
    for (;;)
    {
        panelClear();
        label(1, 0, "DEIN PASSWORT", GOLD);
        number(25, 0, n);
        label(30, 0, "Zeichen", PAPER);
        if (!n) label(2, 3, "Kein Passwort verf" UE "gbar.", GOLD);
        for (unsigned i = 0; i < PAGE && first+i < n; i += LINE)
            line(first+i, n, 2+i/LINE);
        if (n > PAGE)
        {
            label(2, 8, "Seite", PAPER);
            unsigned page = first/PAGE+1, slash = page >= 10 ? 11 : 10;
            number(8, 8, page);
            label(slash, 8, "/", PAPER);
            number(slash+2, 8, (n+PAGE-1)/PAGE);
        }
        panelMenu(MENU_NORMAL, n > PAGE ? "<> Seite  A Zur" UE "ck" : "A Zur" UE "ck");
        unsigned key = press(&held);
        if (key & (PAD_A | PAD_B | PAD_C | PAD_START)) return;
        if ((key & PAD_RIGHT) && first+PAGE < n) first += PAGE;
        if ((key & PAD_LEFT) && first) first -= PAGE;
    }
}

int passwordEnter(Campaign *campaign, TitleUnlock *unlock)
{
    unsigned held = padRead(), x = 0, y = 0, n = 0;
    int invalid = 0;
    for (;;)
    {
        panelClear();
        hudTitle(2, invalid ? "Passwort ung" UE "ltig!" : "Passwort eingeben");
        number(26, 0, n);
        label(31, 0, "Zeichen", PAPER);
        // Keep the last complete line visible as entry scrolls.
        unsigned first = n > LINE ? ((n-1)/LINE - 1) * LINE : 0;
        line(first, n, 1);
        line(first + LINE, n, 2);
        hudRule(3);
        for (unsigned i = 0; i < 32; ++i)
        {
            int selected = i == y*8 + x;
            char cell[] = {selected ? '>' : ' ', passwordAlphabet[i], selected ? '<' : ' ', 0};
            label(4 + 4*(i%8), 4+i/8, cell, selected ? GOLD : PAPER);
        }
        hudHint(2, 8, "A", " Zeichen");
        hudHint(17, 8, "B", " L" OE "schen");
        hudHint(2, 9, "C", " Titel");
        hudHint(17, 9, "S", " Weiter");
        panelShow();
        unsigned key = press(&held);
        UnlockResult result = unlockPress(unlock, key, held);
        if (result == UNLOCK_DONE) return 0;
        if (result == UNLOCK_CONSUME) continue;
        if (key & PAD_C) return 0;
        if (key & PAD_START)
        {
            passwordText[n] = 0;
            if (passwordDecode(passwordText, campaign)) return 1;
            invalid = 1;
        }
        else if (key & PAD_B)
        {
            if (!n) return 0;
            --n;
            invalid = 0;
        }
        else if (key & PAD_A)
        {
            if (n < PASSWORD_MAX) passwordText[n++] = passwordAlphabet[y*8+x];
            invalid = 0;
        }
        else if (key & PAD_LEFT) x = (x+7)%8;
        else if (key & PAD_RIGHT) x = (x+1)%8;
        else if (key & PAD_UP) y = (y+3)%4;
        else if (key & PAD_DOWN) y = (y+1)%4;
    }
}
