#ifndef CLOU_TEST_PASSWORD_REJECT_H
#define CLOU_TEST_PASSWORD_REJECT_H

#include "password.h"
#include <assert.h>
#include <string.h>

// Edit a payload field and recompute the checksum so malformed inputs
// actually reach the version, bounds, value and trailing-padding checks.
static void reject(Campaign *c, const char *source, unsigned start, unsigned width, uint32_t value)
{
    char code[PASSWORD_MAX+1];
    strcpy(code, source);
    unsigned n = strlen(code) - 2;
    assert(start + width <= n * 5);
    while (width--)
    {
        unsigned i = start / 5, bit = 16 >> (start % 5);
        unsigned x = strchr(passwordAlphabet, code[i]) - passwordAlphabet;
        code[i] = passwordAlphabet[(value >> width) & 1 ? x | bit : x & ~bit];
        ++start;
    }
    unsigned crc = 1023;
    for (unsigned i = 0; i < n; ++i)
    {
        unsigned x = strchr(passwordAlphabet, code[i]) - passwordAlphabet;
        for (unsigned bit = 16; bit; bit >>= 1)
        {
            unsigned feedback = ((crc >> 9) ^ !!(x & bit)) & 1;
            crc = ((crc << 1) & 1023) ^ (feedback ? 0x233 : 0);
        }
    }
    code[n] = passwordAlphabet[crc >> 5];
    code[n+1] = passwordAlphabet[crc & 31];
    Campaign before;
    memcpy(&before, c, sizeof before);
    assert(!passwordDecode(code, c) && !memcmp(c, &before, sizeof before));
}

#endif
