#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <string.h>

// Libretro callbacks used by the three-button Genesis demo.
struct Game { const char *path; const void *data; size_t size; const char *meta; };
struct AVInfo {
    struct { unsigned width, height, maxWidth, maxHeight; float aspect; } geometry;
    struct { double fps, sampleRate; } timing;
};
extern void retro_get_system_av_info(struct AVInfo *);
extern void retro_set_environment(bool (*)(unsigned, void *));
extern void retro_set_video_refresh(void (*)(const void *, unsigned, unsigned, size_t));
extern void retro_set_input_poll(void (*)(void));
extern void retro_set_input_state(int16_t (*)(unsigned, unsigned, unsigned, unsigned));
extern void retro_set_audio_sample(void (*)(int16_t, int16_t));
extern void retro_set_audio_sample_batch(size_t (*)(const int16_t *, size_t));
extern void retro_set_controller_port_device(unsigned, unsigned);
extern void retro_init(void), retro_run(void), retro_unload_game(void), retro_deinit(void);
extern bool retro_load_game(const struct Game *);
static NSBitmapImageRep *frame;
static unsigned held, tapped;
static bool rgb565;

static bool environment(unsigned cmd, void *data)
{
    if (cmd == 10) { // SET_PIXEL_FORMAT: prefer RGB565 over default 0RGB1555
        if (*(unsigned *)data == 1) return false;
        rgb565 = *(unsigned *)data == 2;
        return true;
    }
    return false; // Use the core's built-in defaults.
}

static void video(const void *pixels, unsigned width, unsigned height, size_t pitch)
{
    if (!pixels) return;
    if (frame.pixelsWide != width || frame.pixelsHigh != height) {
        frame = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:width
            pixelsHigh:height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO
            colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:24];
    }
    for (unsigned y = 0; y < height; y++) {
        const uint16_t *src = (const uint16_t *)((const uint8_t *)pixels + y * pitch);
        uint8_t *dst = frame.bitmapData + y * frame.bytesPerRow;
        for (unsigned x = 0; x < width; x++) {
            unsigned p = src[x];
            *dst++ = ((p >> (rgb565 ? 11 : 10)) & 31) * 255 / 31;
            *dst++ = rgb565 ? ((p >> 5) & 63) * 255 / 63 : ((p >> 5) & 31) * 255 / 31;
            *dst++ = (p & 31) * 255 / 31;
        }
    }
}

static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    if (port || device != 1 || index || id >= 16) return 0;
    return ((held | tapped) >> id) & 1;
}

static void pollInput(void) {}

// Queue callbacks and retro_run both run on the main run loop. Each queue
// buffer holds one emulated frame, which can vary by a few stereo samples.
static AudioQueueRef output;
static AudioQueueBufferRef writing;
static bool muted;

static size_t batch(const int16_t *samples, size_t count)
{
    if (!writing) return count;
    size_t available = writing->mAudioDataBytesCapacity - writing->mAudioDataByteSize;
    size_t bytes = MIN(count * 4, available);
    memcpy((uint8_t *)writing->mAudioData + writing->mAudioDataByteSize, samples, bytes);
    writing->mAudioDataByteSize += bytes;
    return bytes / 4;
}

static void sample(int16_t left, int16_t right)
{
    int16_t pair[] = {left, right};
    batch(pair, 1);
}

static unsigned button(unsigned keyCode)
{
    // Genesis A/B correspond to RetroPad Y/B.
    switch (keyCode) {
        case 36: case 76: return 1 << 3; // Return: Start
        case 49: case 0: return 1 << 1;  // Space or A
        case 51: case 11: return 1;      // Delete or B
        case 8: return 1 << 8;           // C
        case 123: return 1 << 6;         // Left
        case 124: return 1 << 7;         // Right
        case 126: return 1 << 4;         // Up
        case 125: return 1 << 5;         // Down
        default: return 0;
    }
}

@interface Screen : NSView <NSWindowDelegate>
- (void)tick:(NSTimer *)timer;
- (void)shutdown:(NSNotification *)note;
@end

static void fillAudio(void *context, AudioQueueRef queue, AudioQueueBufferRef buffer)
{
    buffer->mAudioDataByteSize = 0;
    writing = buffer;
    [(__bridge Screen *)context tick:nil];
    writing = NULL;
    AudioQueueEnqueueBuffer(queue, buffer, 0, NULL);
}

static bool startAudio(Screen *screen, double rate)
{
    AudioStreamBasicDescription format = {
        .mSampleRate = rate, .mFormatID = kAudioFormatLinearPCM,
        .mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
        .mBytesPerPacket = 4, .mFramesPerPacket = 1, .mBytesPerFrame = 4,
        .mChannelsPerFrame = 2, .mBitsPerChannel = 16
    };
    if (AudioQueueNewOutput(&format, fillAudio, (__bridge void *)screen,
                            CFRunLoopGetMain(), kCFRunLoopCommonModes, 0, &output)) return false;
    for (int i = 0; i < 4; i++) {
        AudioQueueBufferRef buffer;
        if (AudioQueueAllocateBuffer(output, 4096 * 4, &buffer)) return false;
        fillAudio((__bridge void *)screen, output, buffer);
        if (!buffer->mAudioDataByteSize) return false;
    }
    return AudioQueueStart(output, NULL) == noErr;
}

static void stopAudio(void)
{
    if (output) AudioQueueDispose(output, true);
    output = NULL;
}

@implementation Screen
- (BOOL)acceptsFirstResponder { return YES; }
- (void)keyDown:(NSEvent *)event {
    if (event.keyCode == 53) [NSApp terminate:nil];
    if (event.isARepeat) return;
    if (event.keyCode == 46 && output) { // M
        muted = !muted;
        AudioQueueSetParameter(output, kAudioQueueParam_Volume, muted ? 0 : 1);
        return;
    }
    held |= button(event.keyCode);
    tapped |= button(event.keyCode);
}
- (void)keyUp:(NSEvent *)event { held &= ~button(event.keyCode); }
- (void)windowDidResignKey:(NSNotification *)note { held = tapped = 0; }
- (void)windowWillClose:(NSNotification *)note { [NSApp terminate:nil]; }
- (void)drawRect:(NSRect)dirty {
    [[NSColor blackColor] setFill];
    NSRectFill(self.bounds);
    NSGraphicsContext.currentContext.imageInterpolation = NSImageInterpolationNone;
    [frame drawInRect:self.bounds];
}
- (void)tick:(NSTimer *)timer {
    retro_run();
    tapped = 0;
    self.needsDisplay = YES;
}
- (void)shutdown:(NSNotification *)note {
    stopAudio();
    retro_unload_game();
    retro_deinit();
}
@end

static bool loadGame(NSString *rom)
{
    struct Game game = { .path = rom.fileSystemRepresentation };
    retro_set_environment(environment);
    retro_set_video_refresh(video);
    retro_set_input_poll(pollInput);
    retro_set_input_state(input);
    retro_set_audio_sample(sample);
    retro_set_audio_sample_batch(batch);
    retro_init();
    if (!rom || !retro_load_game(&game)) {
        retro_deinit();
        return false;
    }
    retro_set_controller_port_device(0, 257); // Genesis 3-button pad
    return true;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        bool checkBundle = argc == 2 && !strcmp(argv[1], "--check-bundle");
        [NSApplication sharedApplication];
        if (!checkBundle) [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSString *rom = [NSBundle.mainBundle pathForResource:@"DerClou" ofType:@"bin"];
        if (!loadGame(rom)) {
            if (checkBundle) {
                fputs("Could not load bundled DerClou.bin\n", stderr);
                return 1;
            }
            NSAlert *alert = [NSAlert new];
            alert.messageText = @"Could not load DerClou.bin. Rebuild the Genesis app.";
            [alert runModal];
            return 1;
        }
        if (checkBundle) {
            // Exercise the signed executable's own GX link and bundle lookup.
            for (int i = 0; i < 120; ++i) retro_run();
            bool ready = frame.pixelsWide == 320 && frame.pixelsHigh == 224;
            retro_unload_game();
            retro_deinit();
            if (!ready) fputs("Expected a 320x224 intro frame from bundled GX\n", stderr);
            return ready ? 0 : 1;
        }
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 960, 672)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                      NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        window.title = @"Der Clou!   •   Return: Start    Space: Next    C: Password    B: Back    M: Mute    Esc: Quit";
        window.contentAspectRatio = NSMakeSize(320, 224);
        Screen *screen = [[Screen alloc] initWithFrame:window.contentView.bounds];
        window.contentView = screen;
        window.delegate = screen;
        [window makeFirstResponder:screen];
        [window center];
        [window makeKeyAndOrderFront:nil];
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 140000
        if (@available(macOS 14.0, *)) [NSApp activate];
        else
#endif
            [NSApp activateIgnoringOtherApps:YES];
        struct AVInfo av;
        retro_get_system_av_info(&av);
        // Let the audio device pace emulation to avoid drift and underruns.
        if (!startAudio(screen, av.timing.sampleRate)) {
            stopAudio();
            window.title = @"Der Clou! — Audio unavailable";
            [NSTimer scheduledTimerWithTimeInterval:1.0/av.timing.fps target:screen
                                           selector:@selector(tick:) userInfo:nil repeats:YES];
        }
        [NSNotificationCenter.defaultCenter addObserver:screen selector:@selector(shutdown:)
            name:NSApplicationWillTerminateNotification object:NSApp];
        [NSApp run];
    }
    return 0;
}
