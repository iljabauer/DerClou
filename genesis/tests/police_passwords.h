static void policeCodes(void)
{
    Campaign c, restored;
    char code[PASSWORD_MAX+1];
    campaignInit(&c);
    assert(passwordDecode("GACRDQ8P3AAAAAAAACD6APUAAAAAASG", &restored));
    assert(!memcmp(c.recognition, restored.recognition, MARKET_PEOPLE));
    assert(!memcmp(c.carStrike, restored.carStrike, MARKET_CARS));
    c.recognition[0] = 48;
    c.recognition[39] = 42;
    c.carStrike[14] = 90;
    assert(passwordEncode(&c, code) == 43 && code[0] == 'N');
    assert(!strcmp(code, "NACRDQ8P3AAAAAAAACD6APUAAAAAAABABSVUWC6YSAJ"));
    assert(roundTrip(&c, &restored) == 43);
    reject(&restored, code, 0, 4, 5); // V5 requires participants
    reject(&restored, code, 150, 6, 59);
    reject(&restored, code, 156, 6, 58);
    reject(&restored, code, 162, 8, 0); // redundant Matt
    reject(&restored, code, 170, 6, 0); // duplicate
    reject(&restored, code, 184, 5, 28);
    reject(&restored, code, 189, 5, 27);
    reject(&restored, code, 194, 8, 50); // factory strike
    reject(&restored, code, 202, 1, 1); // padding
    printf("V6 sparse police-only: %s\n", code);
    campaignInit(&c);
    c.carStrike[14] = 0;
    roundTrip(&c, &restored);
    assert(restored.carStrike[14] == 0);
    campaignInit(&c);
    for (unsigned i = 0; i < 10; ++i) c.recognition[i] ^= 255;
    for (unsigned i = 0; i < 6; ++i) c.carStrike[i] ^= 255;
    roundTrip(&c, &restored);
    assert(passwordEncode(&c, code));
    reject(&restored, code, 150, 6, 11); // bitmap population mismatch
    reject(&restored, code, 156 + 80 + 57, 1, 1); // eleventh presence bit at the end
    c.recognition[9] ^= 255;
    c.carStrike[5] ^= 255;
    roundTrip(&c, &restored); // last sparse counts before both switches
}

static void densePolice(Campaign *c, Campaign *restored)
{
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i) c->recognition[i] ^= 255;
    for (unsigned i = 0; i < MARKET_CARS; ++i) c->carStrike[i] ^= 255;
    unsigned n = roundTrip(c, restored);
    printf("V6 dense police + previous fields: %u/%u characters\n", n, PASSWORD_MAX);
}
