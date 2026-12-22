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
    assert([files copyItemAtPath:@"build/genesis/DerClou.bin" toPath:rom.path error:nil]);

    Screen *screen = [Screen new];
    assert(loadGame(rom.path));
    for (int i = 0; i < 60; i++) [screen tick:nil];
    [screen shutdown:nil];
    assert([files contentsOfDirectoryAtPath:root.path error:nil].count == 1);
}

int main(void)
{
    @autoreleasepool {
        char path[] = "build/genesis/test/launcher-XXXXXX";
        assert(mkdtemp(path));
        NSURL *root = [NSURL fileURLWithPath:@(path) isDirectory:YES].absoluteURL;
        checkLauncher(root);
        assert([NSFileManager.defaultManager removeItemAtURL:root error:nil]);
        puts("OK: GX ROM-only launch and shutdown");
    }
    return 0;
}
