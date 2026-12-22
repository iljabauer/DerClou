#include <genesis.h>

// The cartridge spec requires space-padded fields with no terminating NUL.
#if __GNUC__ >= 15
#pragma GCC diagnostic ignored "-Wunterminated-string-initialization"
#endif

__attribute__((externally_visible))
const ROMHeader rom_header = {
    "SEGA MEGA DRIVE ",
    "(C)NEO          ",
    "DER CLOU! - MEGA DRIVE EDITION                  ",
    "DER CLOU! - GENESIS EDITION                     ",
    "GM 00000000-00", 0,
    "J               ",
    0, 0, // Set ROM end after padding in build-genesis.sh.
    0x00FF0000, 0x00FFFFFF,
    "RA", 0xF820, 0x00200001, 0x0020FFFF, // 32 KiB battery-backed SRAM, odd bytes.
    "            ",
    "VICTORIA STATION, BRIGGS AND KIOSK DEMO ",
    "JUE             "
};
