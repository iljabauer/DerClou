// Host regression: cc -std=c11 -Igenesis/src genesis/src/storage.c genesis/tests/storage.c
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "storage.h"

static unsigned char in[6145], out[6145];

static void fullSlots(void)
{
    memset(storageHostSRAM, 0xFF, sizeof(storageHostSRAM));
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int slot = 0; slot < 3; ++slot)
        {
            for (int kind = STORAGE_GAME; kind <= STORAGE_PLAN; ++kind)
            {
                int size = kind == STORAGE_GAME ? 6144 : 4096;
                for (int i = 0; i < size; ++i) in[i] = i + slot * 2 + kind;
                if (!pass)
                {
                    assert(storageEmpty(slot, kind));
                    assert(!storageRead(slot, kind, out, sizeof(out)));
                    assert(storageWrite(slot, kind, in, size));
                    assert(!storageEmpty(slot, kind));
                    assert(!storageWrite(slot, kind, in, size + 1));
                }
                else
                {
                    assert(!storageRead(slot, kind, out, size - 1));
                    out[size] = 0xA6;
                    assert(storageRead(slot, kind, out, size) == size);
                    assert(!memcmp(in, out, size) && out[size] == 0xA6);
                }
            }
        }
    }
}

static void bounds(void)
{
    assert(!storageRead(3, STORAGE_GAME, out, 1));
    assert(!storageWrite(3, STORAGE_GAME, in, 1));
    assert(!storageRead(0, 2, out, 1));
    assert(!storageWrite(0, 2, in, 1));
    assert(!storageWrite(0, STORAGE_GAME, NULL, 1));
    assert(!storageWrite(0, STORAGE_GAME, in, 0));
    assert(storageWrite(0, STORAGE_GAME, in, 1));
    assert(!storageRead(0, STORAGE_GAME, NULL, 1));
    assert(!storageRead(0, STORAGE_GAME, out, 0));
    storageHostRomEnd = 0x200000;
    assert(!storageEmpty(0, STORAGE_GAME));
    assert(!storageRead(0, STORAGE_GAME, out, 1));
    assert(!storageWrite(0, STORAGE_GAME, in + 1, 1));
    storageHostRomEnd = 0;
    assert(!storageWrite(0, STORAGE_GAME, in + 1, 1));
    storageHostRomEnd = 0x1FFFFF;
    assert(storageRead(0, STORAGE_GAME, out, 1) == 1 && out[0] == in[0]);
}

static void integrity(void)
{
    // Independent fixture: CRC32 of DC 01 00 00 00 03 followed by abc.
    static const unsigned char header[] = {
        'D', 'C', 1, 0, 0, 0, 3, 0x87, 0xBE, 0xC7, 0xCE, 0xA5
    };
    unsigned char *metadata = storageHostSRAM + 30720;
    assert(storageWrite(0, STORAGE_GAME, (const unsigned char *)"abc", 3));
    assert(!memcmp(metadata, header, sizeof(header)));
    for (unsigned i = 0; i < sizeof(header); ++i)
    {
        metadata[i] ^= 1;
        assert(!storageRead(0, STORAGE_GAME, out, sizeof(out)));
        metadata[i] ^= 1;
    }
    storageHostSRAM[2] = 0xFF; // Truncated payload with an intact header.
    assert(!storageRead(0, STORAGE_GAME, out, sizeof(out)));
    storageHostSRAM[2] = 'c';
    metadata[5] = 0xFF;
    metadata[6] = 0xFF;
    assert(!storageRead(0, STORAGE_GAME, out, 65535));
}

static void interruptedWrite(void)
{
    // Cut power after each byte of a replacement: invalidate, 7 payload
    // bytes, 11 header bytes, commit. Only a complete record may load.
    for (int cut = 0; cut <= 20; ++cut)
    {
        assert(storageWrite(0, STORAGE_GAME, in, 3));
        storageHostWritesLeft = cut;
        assert(storageWrite(0, STORAGE_GAME, in + 3, 7) == (cut == 20));
        storageHostWritesLeft = -1;
        int size = storageRead(0, STORAGE_GAME, out, sizeof(out));
        assert(!storageEmpty(0, STORAGE_GAME));
        if (!cut) assert(size == 3 && !memcmp(out, in, 3));
        else if (cut < 20) assert(!size);
        else assert(size == 7 && !memcmp(out, in + 3, 7));
    }
    // A single dropped payload write must prevent commit, even if later
    // writes to the checksum and validity byte would succeed.
    storageHostStuckByte = 1;
    assert(!storageWrite(0, STORAGE_GAME, in, 3));
    storageHostStuckByte = -1;
    assert(!storageRead(0, STORAGE_GAME, out, sizeof(out)));
    assert(storageHostSRAM[30720 + 11] == 0);
}

int main(void)
{
    fullSlots();
    bounds();
    integrity();
    interruptedWrite();
    puts("SRAM: all six records, limits, ROM guard, CRC, truncation and interrupted writes passed");
}
