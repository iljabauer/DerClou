#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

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
extern void *retro_get_memory_data(unsigned);
extern size_t retro_get_memory_size(unsigned);

enum { RETRO_MEMORY_SAVE_RAM = 0, GX_SAVE_BYTES = 64 * 1024 };

// The pinned Genesis Plus GX exposes the full 64 KiB before the first run.
// After that it excludes trailing 0xff bytes (even reporting zero on erase).
// Keep the entire raw image, including the unused byte lane of odd-only SRAM.
@interface SaveRAM : NSObject
- (instancetype)initWithDirectory:(NSURL *)directory;
- (BOOL)flush;
@end

@implementation SaveRAM {
    int _lock;
    NSURL *_file;
    void *_ram;
    NSData *_snapshot;
    BOOL _exists;
}

// Only a genuinely absent file may start a new save. In particular, don't
// follow dangling symlinks or replace an image we couldn't read completely.
- (BOOL)readImage:(NSData **)image {
    struct stat info;
    if (lstat(_file.fileSystemRepresentation, &info) < 0) {
        if (errno != ENOENT) return NO;
        *image = nil;
        return YES;
    }
    if (!S_ISREG(info.st_mode) || info.st_size != GX_SAVE_BYTES) return NO;
    *image = [NSData dataWithContentsOfURL:_file];
    return (*image).length == GX_SAVE_BYTES;
}

- (instancetype)initWithDirectory:(NSURL *)directory {
    if (!(self = [super init])) return nil;
    _lock = -1;
    _ram = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t size = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!_ram || size != GX_SAVE_BYTES) {
        NSLog(@"Unexpected Genesis Plus GX save RAM size: %zu", size);
        return nil;
    }
    NSError *error;
    if (!directory || ![NSFileManager.defaultManager createDirectoryAtURL:directory
            withIntermediateDirectories:YES attributes:nil error:&error]) {
        NSLog(@"Cannot create save directory: %@", error);
        return nil;
    }
    // Lock the directory, since atomic writes replace the file itself.
    _lock = open(directory.fileSystemRepresentation, O_RDONLY | O_DIRECTORY | O_EXLOCK | O_NONBLOCK);
    _file = [directory URLByAppendingPathComponent:@"DerClou.srm"];
    NSData *image;
    if (_lock < 0 || ![self readImage:&image]) {
        NSLog(@"Cannot lock or read %@", _file.path);
        return nil;
    }
    _exists = image != nil;
    if (image) memcpy(_ram, image.bytes, size);
    _snapshot = image ?: [NSData dataWithBytes:_ram length:size];
    return self;
}

- (BOOL)flush {
    if (retro_get_memory_data(RETRO_MEMORY_SAVE_RAM) != _ram) return NO;
    if (!memcmp(_ram, _snapshot.bytes, _snapshot.length)) return YES;

    NSData *disk;
    if (![self readImage:&disk] || (_exists ? ![disk isEqualToData:_snapshot] : disk != nil)) {
        NSLog(@"Save changed or unreadable; refusing to replace %@", _file.path);
        return NO;
    }
    NSData *image = [NSData dataWithBytes:_ram length:_snapshot.length];
    NSError *error;
    if (![image writeToURL:_file options:NSDataWritingAtomic error:&error]) {
        NSLog(@"Cannot save %@: %@", _file.path, error);
        return NO;
    }
    _snapshot = image;
    _exists = YES;
    return YES;
}

- (void)dealloc {
    if (_lock >= 0) close(_lock);
}
@end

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
@property(nonatomic, strong) SaveRAM *saveRAM;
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

@implementation Screen {
    unsigned _saveFrames;
}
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
    if (_saveRAM && ++_saveFrames == 60) {
        _saveFrames = 0;
        self.window.subtitle = [_saveRAM flush] ? @"" : @"Save failed — retrying";
    }
    tapped = 0;
    self.needsDisplay = YES;
}
- (void)shutdown:(NSNotification *)note {
    stopAudio();
    [_saveRAM flush];
    _saveRAM = nil;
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

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSString *rom = [NSBundle.mainBundle pathForResource:@"DerClou" ofType:@"bin"];
        if (!loadGame(rom)) {
            NSAlert *alert = [NSAlert new];
            alert.messageText = @"Could not load DerClou.bin. Rebuild the Genesis app.";
            [alert runModal];
            return 1;
        }
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 960, 672)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                      NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed = NO;
        window.title = @"Der Clou!   •   Return: Start    Space: Next    ↑ ↓: Choose    B: Back    M: Mute    Esc: Quit";
        window.contentAspectRatio = NSMakeSize(320, 224);
        Screen *screen = [[Screen alloc] initWithFrame:window.contentView.bounds];
        NSURL *support = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory
            inDomains:NSUserDomainMask].firstObject;
        screen.saveRAM = [[SaveRAM alloc] initWithDirectory:
            [support URLByAppendingPathComponent:NSBundle.mainBundle.bundleIdentifier isDirectory:YES]];
        if (!screen.saveRAM) window.subtitle = @"Save RAM unavailable — changes will not be saved";
        window.contentView = screen;
        window.delegate = screen;
        [window makeFirstResponder:screen];
        [window center];
        [window makeKeyAndOrderFront:nil];
        [NSApp activate];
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
