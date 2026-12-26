#ifdef __OBJC__
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Libretro callbacks used by the Genesis Plus GX launcher.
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
static unsigned held, tapped, keyButtons[128];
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

static void copyRGB(const void *pixels, unsigned width, unsigned height, size_t pitch,
                    uint8_t *bitmap, size_t stride)
{
    for (unsigned y = 0; y < height; y++) {
        const uint16_t *src = (const uint16_t *)((const uint8_t *)pixels + y * pitch);
        uint8_t *dst = bitmap + y * stride;
        for (unsigned x = 0; x < width; x++) {
            unsigned p = src[x];
            *dst++ = ((p >> (rgb565 ? 11 : 10)) & 31) * 255 / 31;
            *dst++ = rgb565 ? ((p >> 5) & 63) * 255 / 63 : ((p >> 5) & 31) * 255 / 31;
            *dst++ = (p & 31) * 255 / 31;
        }
    }
}

#ifdef __OBJC__
static NSBitmapImageRep *frame;
static void video(const void *pixels, unsigned width, unsigned height, size_t pitch)
{
    if (!pixels) return;
    if (frame.pixelsWide != width || frame.pixelsHigh != height) {
        frame = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:width
            pixelsHigh:height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO
            colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:24];
    }
    copyRGB(pixels, width, height, pitch, frame.bitmapData, frame.bytesPerRow);
}
#endif

static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    if (port || device != 1 || index || id >= 16) return 0;
    return ((held | tapped) >> id) & 1;
}

static void pollInput(void) {}

// Queue callbacks and retro_run both run on the main run loop. Each queue
// buffer holds one emulated frame, which can vary by a few stereo samples.
static AudioQueueBufferRef writing;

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

static unsigned button(unsigned keyCode, unsigned letter)
{
    // Follow the Y/Z key labels on both QWERTZ and QWERTY keyboards.
    // Synthetic events with no characters use the US physical positions.
    if (letter == 'y' || letter == 'Y') keyCode = 16;
    if (letter == 'z' || letter == 'Z') keyCode = 6;

    // GX maps Genesis A/B/C to RetroPad Y/B/A and X/Y/Z to L/X/R.
    switch (keyCode) {
        case 36: case 76: return 1 << 3; // Return: Start
        case 49: case 0: return 1 << 1;  // Space or A
        case 51: case 11: return 1;      // Delete or B
        case 8: return 1 << 8;           // C
        case 7: return 1 << 10;          // X
        case 16: return 1 << 9;          // Y
        case 6: return 1 << 11;          // Z
        case 123: return 1 << 6;         // Left
        case 124: return 1 << 7;         // Right
        case 126: return 1 << 4;         // Up
        case 125: return 1 << 5;         // Down
        default: return 0;
    }
}

static void setKey(unsigned keyCode, unsigned letter, bool down)
{
    if (keyCode >= sizeof keyButtons / sizeof *keyButtons) return;
    // Remember each physical key until release. Space and A can overlap,
    // and the keyboard layout can change while a key is down.
    keyButtons[keyCode] = down ? button(keyCode, letter) : 0;
    tapped |= keyButtons[keyCode];
    held = 0;
    for (unsigned i = 0; i < sizeof keyButtons / sizeof *keyButtons; ++i)
        held |= keyButtons[i];
}

// Keep the event-to-frame path shared with the Linux GX regression.
static void releaseKeys(void)
{
    memset(keyButtons, 0, sizeof keyButtons);
    held = tapped = 0;
}

static void runFrame(void)
{
    retro_run();
    tapped = 0;
}

static bool loadCartridge(const char *path)
{
    struct Game game = { .path = path };
    retro_set_input_poll(pollInput);
    retro_set_input_state(input);
    retro_set_audio_sample(sample);
    retro_set_audio_sample_batch(batch);
    retro_init();
    if (!path || !retro_load_game(&game)) {
        retro_deinit();
        return false;
    }
    retro_set_controller_port_device(0, 513); // GX RETRO_DEVICE_MDPAD_6B
    return true;
}

// --check-bundle: check what the bundled core actually polls. A three-button
// configuration would never request the RetroPad L, X and R inputs.
static unsigned observed;
static int16_t checkInput(unsigned port, unsigned device, unsigned index, unsigned id)
{
    int16_t pressed = input(port, device, index, id);
    if (pressed) observed |= 1u << id;
    return pressed;
}

#ifdef __OBJC__
static AudioQueueRef output;
static bool muted;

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
    NSString *chars = event.charactersIgnoringModifiers;
    setKey(event.keyCode, chars.length ? [chars characterAtIndex:0] : 0, true);
}
- (void)keyUp:(NSEvent *)event { setKey(event.keyCode, 0, false); }
- (void)windowDidResignKey:(NSNotification *)note {
    releaseKeys();
}
- (void)windowWillClose:(NSNotification *)note { [NSApp terminate:nil]; }
- (void)drawRect:(NSRect)dirty {
    [[NSColor blackColor] setFill];
    NSRectFill(self.bounds);
    NSGraphicsContext.currentContext.imageInterpolation = NSImageInterpolationNone;
    [frame drawInRect:self.bounds];
}
- (void)tick:(NSTimer *)timer {
    runFrame();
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
    retro_set_environment(environment);
    retro_set_video_refresh(video);
    return loadCartridge(rom.fileSystemRepresentation);
}

static bool checkFrame(Screen *screen, unsigned expected)
{
    observed = 0;
    [screen tick:nil];
    if (observed == expected) return true;
    fprintf(stderr, "GX input: expected %#x, got %#x\n", expected, observed);
    return false;
}

static NSEvent *padEvent(NSEventType type, unsigned short key, NSString *label)
{
    return [NSEvent keyEventWithType:type location:NSZeroPoint
        modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:label
        charactersIgnoringModifiers:label isARepeat:NO keyCode:key];
}

static bool checkPad(void)
{
    Screen *screen = [Screen new];
    retro_set_input_state(checkInput);
    // A, B, C, X, Y, Z, Start. Include German Y/Z positions.
    const unsigned short keys[] = {0, 11, 8, 7, 6, 16, 36};
    const unsigned ids[] = {1, 0, 8, 10, 9, 11, 3};
    NSString *labels = @"abcxyz\r";
    unsigned chord = 0;
    for (unsigned i = 0; i < labels.length; ++i) {
        NSString *label = [labels substringWithRange:NSMakeRange(i, 1)];
        [screen keyDown:padEvent(NSEventTypeKeyDown, keys[i], label)];
        [screen keyUp:padEvent(NSEventTypeKeyUp, keys[i], label)];
        if (!checkFrame(screen, 1u << ids[i]) || !checkFrame(screen, 0)) return false;
        chord |= 1u << ids[i];
    }
    for (unsigned i = 0; i < labels.length; ++i) {
        NSString *label = [labels substringWithRange:NSMakeRange(i, 1)];
        [screen keyDown:padEvent(NSEventTypeKeyDown, keys[i], label)];
    }
    if (!checkFrame(screen, chord) || !checkFrame(screen, chord)) return false;
    [screen keyUp:padEvent(NSEventTypeKeyUp, 7, @"x")];
    if (!checkFrame(screen, chord & ~(1u << 10))) return false;
    [screen windowDidResignKey:nil];
    return checkFrame(screen, 0);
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
            if (!ready) fputs("Expected a 320x224 intro frame from bundled GX\n", stderr);
            if (ready) ready = checkPad();
            retro_unload_game();
            retro_deinit();
            return ready ? 0 : 1;
        }
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 960, 672)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                      NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        window.title = @"Der Clou!   •   Arrows: D-pad    A B C / X Y Z    Space: A    Return: Start    M: Mute    Esc: Quit";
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
#endif
