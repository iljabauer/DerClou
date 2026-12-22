#import <Cocoa/Cocoa.h>

// Libretro callbacks used by the silent, three-button Genesis demo.
struct Game { const char *path; const void *data; size_t size; const char *meta; };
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
static void sample(int16_t left, int16_t right) {}
static size_t batch(const int16_t *samples, size_t count) { return count; }

static unsigned button(unsigned keyCode)
{
    // Genesis A/B correspond to RetroPad Y/B.
    switch (keyCode) {
        case 36: case 76: return 1 << 3; // Return: Start
        case 49: case 0: return 1 << 1;  // Space or A
        case 51: case 11: return 1;      // Delete or B
        case 126: return 1 << 4;         // Up
        case 125: return 1 << 5;         // Down
        default: return 0;
    }
}

@interface Screen : NSView <NSWindowDelegate>
@end

@implementation Screen
- (BOOL)acceptsFirstResponder { return YES; }
- (void)keyDown:(NSEvent *)event {
    if (event.keyCode == 53) [NSApp terminate:nil];
    if (event.isARepeat) return;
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
@end

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSString *rom = [NSBundle.mainBundle pathForResource:@"DerClou" ofType:@"bin"];
        struct Game game = { .path = rom.fileSystemRepresentation };
        retro_set_environment(environment);
        retro_set_video_refresh(video);
        retro_set_input_poll(pollInput);
        retro_set_input_state(input);
        retro_set_audio_sample(sample);
        retro_set_audio_sample_batch(batch);
        retro_init();
        if (!rom || !retro_load_game(&game)) {
            NSAlert *alert = [NSAlert new];
            alert.messageText = @"Could not load DerClou.bin. Rebuild the Genesis app.";
            [alert runModal];
            return 1;
        }
        retro_set_controller_port_device(0, 257); // Genesis 3-button pad
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 960, 672)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                      NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        window.title = @"Der Clou!   •   Return: Start    Space: Next    ↑ ↓: Choose    B: Back    Esc: Quit";
        window.contentAspectRatio = NSMakeSize(320, 224);
        Screen *screen = [[Screen alloc] initWithFrame:window.contentView.bounds];
        window.contentView = screen;
        window.delegate = screen;
        [window makeFirstResponder:screen];
        [window center];
        [window makeKeyAndOrderFront:nil];
        [NSApp activate];
        [NSTimer scheduledTimerWithTimeInterval:1.0/60 target:screen selector:@selector(tick:)
                                      userInfo:nil repeats:YES];
        [NSApp run];
    }
    return 0;
}
