// Link like player.m against Cocoa, AudioToolbox and the pinned GX core.
// Run from the repository root; only a private copy of the ROM is loaded.
#define main player_main
#include "../../tools/genesis/macos/player.m"
#undef main
#ifdef NDEBUG
#error This test must be run with assertions enabled
#endif

static void checkLauncher(NSURL *root)
{
    NSFileManager *files = NSFileManager.defaultManager;
    NSURL *rom = [root URLByAppendingPathComponent:@"cart.bin"];
    NSURL *directory = [root URLByAppendingPathComponent:@"saves"];
    NSURL *file = [directory URLByAppendingPathComponent:@"DerClou.srm"];
    assert([files copyItemAtPath:@"build/genesis/DerClou.bin" toPath:rom.path error:nil]);

    Screen *screen = [Screen new];
    assert(loadGame(rom.path));
    screen.saveRAM = [[SaveRAM alloc] initWithDirectory:directory];
    assert(screen.saveRAM);
    assert(![[SaveRAM alloc] initWithDirectory:directory]); // second instance
    uint8_t *ram = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    for (int i = 0; i < 60; i++) [screen tick:nil];
    assert(![files fileExistsAtPath:file.path]);
    assert(retro_get_memory_size(RETRO_MEMORY_SAVE_RAM) == 0);

    ram[17] = 42;
    assert(retro_get_memory_size(RETRO_MEMORY_SAVE_RAM) == 18);
    for (int i = 0; i < 60; i++) [screen tick:nil];
    NSData *periodic = [NSData dataWithContentsOfURL:file];
    assert(periodic.length == GX_SAVE_BYTES && !memcmp(periodic.bytes, ram, GX_SAVE_BYTES));
    ram[GX_SAVE_BYTES - 1] = 1;
    NSData *expected = [NSData dataWithBytes:ram length:GX_SAVE_BYTES];
    [screen shutdown:nil];
    assert([expected isEqualToData:[NSData dataWithContentsOfURL:file]]);

    assert(loadGame(rom.path));
    screen.saveRAM = [[SaveRAM alloc] initWithDirectory:directory];
    assert(screen.saveRAM);
    ram = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    assert(!memcmp(expected.bytes, ram, GX_SAVE_BYTES));
    [screen tick:nil];
    assert(!memcmp(expected.bytes, ram, GX_SAVE_BYTES));
    memset(ram, 0xff, GX_SAVE_BYTES);
    assert(retro_get_memory_size(RETRO_MEMORY_SAVE_RAM) == 0);
    assert([screen.saveRAM flush]);
    NSData *erased = [NSData dataWithContentsOfURL:file];
    assert(erased.length == GX_SAVE_BYTES && !memcmp(erased.bytes, ram, GX_SAVE_BYTES));

    // Preserve external changes; a failed write must remain dirty for retry.
    ram[17] = 42;
    assert([expected writeToURL:file atomically:YES]);
    assert(![screen.saveRAM flush]);
    assert([expected isEqualToData:[NSData dataWithContentsOfURL:file]]);
    assert([erased writeToURL:file atomically:YES]);
    if (geteuid() != 0) {
        assert(!chmod(directory.fileSystemRepresentation, 0500));
        BOOL saved = [screen.saveRAM flush];
        assert(!chmod(directory.fileSystemRepresentation, 0700));
        assert(!saved && [erased isEqualToData:[NSData dataWithContentsOfURL:file]]);
    }
    assert([screen.saveRAM flush]);
    assert([periodic isEqualToData:[NSData dataWithContentsOfURL:file]]);
    [screen shutdown:nil];

    NSData *shortFile = [expected subdataWithRange:NSMakeRange(0, 18)];
    assert([shortFile writeToURL:file atomically:YES]);
    assert(loadGame(rom.path));
    screen.saveRAM = [[SaveRAM alloc] initWithDirectory:directory];
    assert(!screen.saveRAM);
    ((uint8_t *)retro_get_memory_data(RETRO_MEMORY_SAVE_RAM))[17] = 99;
    [screen shutdown:nil];
    assert([shortFile isEqualToData:[NSData dataWithContentsOfURL:file]]);
}

int main(void)
{
    @autoreleasepool {
        char path[] = "build/genesis/test/launcher-XXXXXX";
        assert(mkdtemp(path));
        NSURL *root = [NSURL fileURLWithPath:@(path) isDirectory:YES].absoluteURL;
        checkLauncher(root);
        assert([NSFileManager.defaultManager removeItemAtURL:root error:nil]);
        puts("OK: GX save RAM, periodic and exit writes, reload, erase and error handling");
    }
    return 0;
}
