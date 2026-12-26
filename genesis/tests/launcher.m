// On Apple Silicon: ./Play\ Genesis.command --check
// Exercise the player's callbacks without opening a window or an audio device.
#include <assert.h>
#define main player_main
#include "../../tools/genesis/macos/player.m"
#undef main
#ifdef NDEBUG
#error This test must be run with assertions enabled
#endif

enum { KeyReturn = 36, KeySpace = 49, KeyB = 11, KeyC = 8,
       KeyLeft = 123, KeyRight = 124, KeyDown = 125, KeyUp = 126 };

static unsigned heardChannels;

static void advance(Screen *screen, int ticks)
{
    int16_t pcm[4096 * 2];
    AudioQueueBuffer buffer = { .mAudioDataBytesCapacity = sizeof pcm, .mAudioData = pcm };
    writing = &buffer;
    for (int i = 0; i < ticks; ++i) {
        buffer.mAudioDataByteSize = 0;
        [screen tick:nil];
        unsigned bytes = buffer.mAudioDataByteSize;
        assert(bytes && bytes < sizeof pcm && bytes % 4 == 0);
        for (unsigned j = 0; heardChannels != 3 && j < bytes / sizeof *pcm; ++j)
            if (pcm[j]) heardChannels |= 1u << (j % 2);
    }
    writing = NULL;
}

static NSEvent *keyEvent(NSEventType type, unsigned short key)
{
    return [NSEvent keyEventWithType:type location:NSZeroPoint
        modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:@""
        charactersIgnoringModifiers:@"" isARepeat:NO keyCode:key];
}

static void tap(Screen *screen, unsigned short key, int wait)
{
    // Both events arrive before the next emulated frame. Test the tap latch.
    [screen keyDown:keyEvent(NSEventTypeKeyDown, key)];
    [screen keyUp:keyEvent(NSEventTypeKeyUp, key)];
    assert(!held && tapped);
    advance(screen, 1 + wait);
    assert(!tapped);
}

static NSData *picture(void)
{
    assert(frame.pixelsWide == 320 && frame.pixelsHigh == 224);
    return [NSData dataWithBytes:frame.bitmapData length:frame.bytesPerRow * frame.pixelsHigh];
}

static void checkLauncher(NSString *root)
{
    NSFileManager *files = NSFileManager.defaultManager;
    NSString *rom = [root stringByAppendingPathComponent:@"DerClou.bin"];
    NSData *image = [NSData dataWithContentsOfFile:rom];
    const uint8_t noSRAM[12] = {' ', ' '};
    assert(image.length > 0x200 && !memcmp((const uint8_t *)image.bytes + 0x1b0, noSRAM, sizeof noSRAM));
    assert(!memcmp((const uint8_t *)image.bytes + 0x190, "6               ", 16));
    NSString *save = [root stringByAppendingPathComponent:@"DerClou.srm"];
    NSData *legacy = [@"unused legacy save" dataUsingEncoding:NSUTF8StringEncoding];
    assert([legacy writeToFile:save options:NSDataWritingWithoutOverwriting error:NULL]);

    Screen *screen = [Screen new];
    assert(loadGame(rom));
    advance(screen, 120);
    NSData *intro = picture();
    tap(screen, KeyReturn, 45);
    NSData *title = picture();
    assert(![title isEqualToData:intro]);
    tap(screen, KeyC, 45);
    NSData *grid = picture();
    assert(![grid isEqualToData:title]);
    tap(screen, KeySpace, 45);
    NSData *one = picture();
    assert(![one isEqualToData:grid]);
    tap(screen, KeyReturn, 45);
    assert(![picture() isEqualToData:one]);
    tap(screen, KeyB, 45);
    assert([picture() isEqualToData:grid]);
    tap(screen, KeyC, 45);
    assert([picture() isEqualToData:title]);

    // V1 Justin/Maloya checkpoint (chapters.c). The hotel can show the
    // password with C, dismiss it with A, and go back to the title with B.
    tap(screen, KeyC, 45);
    assert([picture() isEqualToData:grid]);
    const char *alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    int x = 0, y = 0;
    for (const char *p = "CJAE8BG56EBH2ASFEZAAKT"; *p; ++p) {
        const char *entry = strchr(alphabet, *p);
        assert(entry);
        int cell = (int)(entry - alphabet);
        while (x != cell % 8) {
            tap(screen, x < cell % 8 ? KeyRight : KeyLeft, 5);
            x += x < cell % 8 ? 1 : -1;
        }
        while (y != cell / 8) {
            tap(screen, y < cell / 8 ? KeyDown : KeyUp, 5);
            y += y < cell / 8 ? 1 : -1;
        }
        tap(screen, KeySpace, 5);
    }
    tap(screen, KeyReturn, 100);
    NSData *hotel = picture();
    assert(![hotel isEqualToData:grid] && ![hotel isEqualToData:title]);
    tap(screen, KeyC, 45);
    assert(![picture() isEqualToData:hotel]);
    tap(screen, KeySpace, 45);
    assert([picture() isEqualToData:hotel]);
    tap(screen, KeyB, 45);
    assert([picture() isEqualToData:title]);
    assert(heardChannels == 3);
    [screen shutdown:nil];
    assert([files contentsOfDirectoryAtPath:root error:NULL].count == 2);
    assert([legacy isEqualToData:[NSData dataWithContentsOfFile:save]]);
    assert([image isEqualToData:[NSData dataWithContentsOfFile:rom]]);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        assert(argc == 2);
        checkLauncher([NSURL fileURLWithPath:@(argv[1]) isDirectory:YES].absoluteURL.path);
        puts("OK: GX video, PCM, keyboard taps, invalid password, hotel restore, title and untouched legacy save");
    }
    return 0;
}
