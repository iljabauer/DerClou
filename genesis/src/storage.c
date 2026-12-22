#include "storage.h"

#ifdef __m68k__
#include <genesis.h>
#define ROM_LAST_BYTE rom_header.rom_end
#else
unsigned char storageHostSRAM[32768];
int storageHostWritesLeft = -1;
int storageHostStuckByte = -1;
unsigned long storageHostRomEnd = 0x1FFFFF;
#define ROM_LAST_BYTE storageHostRomEnd

static void SRAM_enable(void) {}
static void SRAM_enableRO(void) {}
static void SRAM_disable(void) {}

static unsigned char SRAM_readByte(unsigned short offset)
{
    return storageHostSRAM[offset];
}

static void SRAM_writeByte(unsigned short offset, unsigned char value)
{
    if (!storageHostWritesLeft || offset == storageHostStuckByte) return;
    if (storageHostWritesLeft > 0) --storageHostWritesLeft;
    storageHostSRAM[offset] = value;
}
#endif

// SGDK offsets count odd bytes, not bus addresses. Three game/plan pairs
// occupy 30 KiB. Their headers follow in slot order in the metadata area.
// Header: 'DC', version, slot, kind, length (BE16), CRC32 (BE32), valid.
enum {
    SLOT_BYTES = STORAGE_GAME_CAPACITY + STORAGE_PLAN_CAPACITY,
    HEADERS = STORAGE_SLOTS * SLOT_BYTES,
    VERSION = 1, CRC_OFFSET = 7, MARKER = 11, HEADER_BYTES = 12, VALID = 0xA5
};
_Static_assert(HEADERS + STORAGE_SLOTS * 2 * HEADER_BYTES <= 32768, "SRAM overflow");

typedef struct
{
    unsigned short payload, header, limit;
} Record;

static int locate(Record *record, unsigned short slot, unsigned short kind)
{
    // Mapping SRAM replaces ROM from $200000. Check the padded image's
    // inclusive end before touching the mapper; zero means an unpatched ROM.
    if (!ROM_LAST_BYTE || ROM_LAST_BYTE >= 0x200000) return 0;
    if (slot >= STORAGE_SLOTS || (kind != STORAGE_GAME && kind != STORAGE_PLAN)) return 0;
    record->payload = slot * SLOT_BYTES + (kind == STORAGE_PLAN ? STORAGE_GAME_CAPACITY : 0);
    record->header = HEADERS + (slot * 2 + kind) * HEADER_BYTES;
    record->limit = kind == STORAGE_PLAN ? STORAGE_PLAN_CAPACITY : STORAGE_GAME_CAPACITY;
    return 1;
}

// CRC-32/ISO-HDLC over the record identity, length and payload. The small
// nibble table lives in ROM and avoids a bit loop on the 68000.
static unsigned long checksum(const unsigned char *header, const unsigned char *data,
                              unsigned short length)
{
    static const unsigned long table[16] = {
        0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC,
        0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
        0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
        0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C
    };
    unsigned long crc = 0xFFFFFFFFUL;
    for (unsigned short i = 0; i < CRC_OFFSET + length; ++i)
    {
        crc ^= i < CRC_OFFSET ? header[i] : data[i - CRC_OFFSET];
        crc = (crc >> 4) ^ table[crc & 15];
        crc = (crc >> 4) ^ table[crc & 15];
    }
    return crc ^ 0xFFFFFFFFUL;
}

static int matches(unsigned short offset, const unsigned char *data, unsigned short length)
{
    for (unsigned short i = 0; i < length; ++i)
        if (SRAM_readByte(offset + i) != data[i]) return 0;
    return 1;
}

int storageEmpty(unsigned short slot, unsigned short kind)
{
    Record record;
    if (!locate(&record, slot, kind)) return 0;
    // Both zero-filled and $FF-filled SRAM are common. Check the first
    // payload byte too: a first write can stop before it reaches the header.
    SRAM_enableRO();
    unsigned char fill = SRAM_readByte(record.payload);
    int empty = fill == 0 || fill == 0xff;
    for (unsigned short i = 0; empty && i < HEADER_BYTES; ++i)
        empty = SRAM_readByte(record.header + i) == fill;
    SRAM_disable();
    return empty;
}

int storageWrite(unsigned short slot, unsigned short kind, const unsigned char *data,
                 unsigned short length)
{
    Record record;
    if (!data || !length || !locate(&record, slot, kind) || length > record.limit) return 0;
    unsigned char header[MARKER] = {'D', 'C', VERSION, slot, kind, length >> 8, length};
    unsigned long crc = checksum(header, data, length);
    for (unsigned short i = 0; i < 4; ++i) header[CRC_OFFSET + i] = crc >> (24 - 8 * i);

    // Invalidate before overwriting even a single byte of the old record.
    unsigned short marker = record.header + MARKER;
    int ok = 0;
    SRAM_enable();
    SRAM_writeByte(marker, 0);
    if (!SRAM_readByte(marker))
    {
        for (unsigned short i = 0; i < length; ++i) SRAM_writeByte(record.payload + i, data[i]);
        for (unsigned short i = 0; i < MARKER; ++i) SRAM_writeByte(record.header + i, header[i]);
        if (matches(record.payload, data, length) && matches(record.header, header, MARKER))
        {
            SRAM_writeByte(marker, VALID);
            ok = SRAM_readByte(marker) == VALID;
        }
    }
    SRAM_disable();
    return ok;
}

unsigned short storageRead(unsigned short slot, unsigned short kind, unsigned char *data,
                           unsigned short capacity)
{
    Record record;
    if (!data || !capacity || !locate(&record, slot, kind)) return 0;
    unsigned char header[HEADER_BYTES];
    SRAM_enableRO();
    for (unsigned short i = 0; i < HEADER_BYTES; ++i) header[i] = SRAM_readByte(record.header + i);
    unsigned short length = (header[5] << 8) | header[6];
    if (header[MARKER] != VALID || header[0] != 'D' || header[1] != 'C' ||
        header[2] != VERSION || header[3] != slot || header[4] != kind ||
        !length || length > record.limit || length > capacity)
    {
        SRAM_disable();
        return 0;
    }
    for (unsigned short i = 0; i < length; ++i) data[i] = SRAM_readByte(record.payload + i);
    SRAM_disable();
    unsigned long crc = checksum(header, data, length);
    for (unsigned short i = 0; i < 4; ++i)
        if (header[CRC_OFFSET + i] != (unsigned char)(crc >> (24 - 8 * i))) return 0;
    return length;
}
