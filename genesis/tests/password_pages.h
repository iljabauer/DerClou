// Drive password_ui.c with real edge/release pairs. Compare the host panel
// cells, including the two-digit page transition and the short final page.
static char cells[10][41];
static unsigned keys[11 * PASSWORD_MAX + 3], used, cursor, release;
static const char *expected;
static unsigned page, length, typed, invalid;

void panelClear(void)
{
    for (unsigned i = 0; i < 10; ++i) memset(cells[i], ' ', 40);
}
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    assert(y < 10 && x + strlen(text) <= 40 && (color == PAPER || color == GOLD));
    memcpy(cells[y]+x, text, strlen(text));
}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void)
{
    if (release) { release = 0; return 0; }
    assert(cursor < used);
    release = 1;
    return keys[cursor++];
}

static void checkLine(unsigned row, unsigned offset, unsigned n)
{
    for (unsigned i = 0; i < 28; ++i)
    {
        unsigned pos = offset + i;
        char ch = pos >= n ? ' ' : pos < length ? expected[pos] : expected[length-1];
        assert(cells[row][3+i+i/4] == ch);
    }
}

void panelShow(void)
{
    assert(expected && cursor < used);
    unsigned next = keys[cursor];
    if (page)
    {
        unsigned total = (length+139)/140;
        char text[32];
        snprintf(text, sizeof text, "Seite %u / %u", page, total);
        assert(!strncmp(cells[8]+2, text, strlen(text)));
        assert(strtoul(cells[0]+25, NULL, 10) == length);
        for (unsigned i = 0; i < 5; ++i) checkLine(2+i, (page-1)*140+i*28, length);
        if (next == PAD_RIGHT && page < total) ++page;
        if (next == PAD_LEFT && page > 1) --page;
    }
    else
    {
        assert(strtoul(cells[0]+26, NULL, 10) == typed);
        unsigned first = typed > 28 ? ((typed-1)/28-1)*28 : 0;
        checkLine(1, first, typed);
        checkLine(2, first+28, typed);
        if (invalid) assert(strstr(cells[0], "ung" UE "ltig!"));
        invalid = next == PAD_START;
        if (next == PAD_A && typed < PASSWORD_MAX) ++typed;
        if (next == PAD_B) --typed;
    }
}

static void pages(const Campaign *c, const char *code)
{
    Campaign saved = *c, restored;
    expected = code;
    length = strlen(code);
    unsigned total = (length+139)/140;
    assert(total == 16 && length < PASSWORD_MAX);
    page = 1;
    keys[used++] = PAD_LEFT;
    for (unsigned i = 0; i < total; ++i) keys[used++] = PAD_RIGHT;
    for (unsigned i = 0; i < total; ++i) keys[used++] = PAD_LEFT;
    keys[used++] = PAD_A;
    passwordShow(c);
    assert(cursor == used && page == 1 && !memcmp(c, &saved, sizeof saved));

    page = used = cursor = release = 0;
    unsigned x = 0, y = 0;
    for (unsigned i = 0; i < length; ++i)
    {
        unsigned s = strchr(passwordAlphabet, code[i]) - passwordAlphabet;
        while (x != s%8) { keys[used++] = PAD_RIGHT; x = (x+1)%8; }
        while (y != s/8) { keys[used++] = PAD_DOWN; y = (y+1)%4; }
        keys[used++] = PAD_A;
    }
    // Fill the buffer, try one extra, submit, then repair in place.
    for (unsigned i = length; i <= PASSWORD_MAX; ++i) keys[used++] = PAD_A;
    keys[used++] = PAD_START;
    for (unsigned i = length; i < PASSWORD_MAX; ++i) keys[used++] = PAD_B;
    keys[used++] = PAD_START;
    TitleUnlock unlock = {0};
    campaignInit(&restored);
    assert(passwordEnter(&restored, &unlock) && cursor == used && typed == length);
    char again[PASSWORD_MAX+1];
    assert(passwordEncode(&restored, again) == length && !strcmp(again, code));
    if (getenv("CLOU_PRINT_DENSE")) puts(code);
    printf("Password UI: %u pages both directions, 2240 cap, invalid, erase and restore OK\n", total);
}
