// Linux bridge for launcher_gx.py. Only the fields used for collecting PCM
// are needed here. There is no AudioQueue or Cocoa event loop in this test.
typedef struct {
    unsigned mAudioDataBytesCapacity, mAudioDataByteSize;
    void *mAudioData;
} AudioQueueBuffer;
typedef AudioQueueBuffer *AudioQueueBufferRef;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#include "../../tools/genesis/macos/player.m"

static unsigned heard;
static bool (*options)(unsigned, void *);
static double samplesPerFrame;
static uint8_t rgb[320 * 224 * 3];
static bool capture, ready;

static bool regionEnvironment(unsigned cmd, void *data)
{
    return cmd == 10 ? environment(cmd, data) : options(cmd, data);
}

static void video(const void *pixels, unsigned width, unsigned height, size_t pitch)
{
    if (!capture || !pixels || width != 320 || height != 224 || pitch < 640) return;
    copyRGB(pixels, width, height, pitch, rgb, width * 3);
    ready = true;
}

void requestPicture(void) { capture = true; ready = false; }
const uint8_t *picture(void) { capture = false; return ready ? rgb : NULL; }

// Two rows with different source and destination padding. Include a midtone
// and the low green bit to distinguish 0RGB1555 from RGB565.
int colors(void)
{
    const uint16_t pixels[] = {0xf800, 0x07e0, 0, 0x001f, 0x8020, 0};
    const uint8_t expected[][16] = {
        {246, 0, 0, 8, 255, 0, 0, 0, 0, 0, 255, 0, 8, 0, 0, 0},
        {255, 0, 0, 0, 255, 0, 0, 0, 0, 0, 255, 131, 4, 0, 0, 0}
    };
    for (unsigned i = 0; i < 2; i++) {
        unsigned format = i * 2;
        uint8_t result[16] = {0};
        if (!environment(10, &format)) return 0;
        copyRGB(pixels, 2, 2, 6, result, 8);
        if (memcmp(result, expected[i], sizeof result)) return 0;
    }
    unsigned xrgb8888 = 1;
    return !environment(10, &xrgb8888);
}

int boot(const char *path, bool (*region)(unsigned, void *))
{
    releaseKeys();
    heard = 0;
    rgb565 = false;
    options = region;
    retro_set_environment(region ? regionEnvironment : environment);
    retro_set_video_refresh(video);
    if (!loadCartridge(path)) return 0;
    struct AVInfo av;
    retro_get_system_av_info(&av);
    samplesPerFrame = av.timing.sampleRate / av.timing.fps;
    return 1;
}

void key(unsigned code, unsigned letter, int down) { setKey(code, letter, down); }
void blur(void) { releaseKeys(); }
void observe(void) { retro_set_input_state(checkInput); }
int polled(void) { return observed; }
int audible(void) { return heard; }

int step(void)
{
    int16_t pcm[4096 * 2];
    AudioQueueBuffer buffer = { .mAudioDataBytesCapacity = sizeof pcm, .mAudioData = pcm };
    observed = 0;
    writing = &buffer;
    runFrame();
    writing = NULL;
    unsigned bytes = buffer.mAudioDataByteSize;
    if (bytes >= sizeof pcm || bytes % 4) return -1;
    double difference = bytes / 4 - samplesPerFrame;
    if (!(difference >= -1 && difference <= 1)) return -2;
    for (unsigned i = 0; heard != 3 && i < bytes / sizeof *pcm; ++i)
        if (pcm[i]) heard |= 1u << (i % 2);
    return bytes;
}
