#include "voice.h"

#if defined(__m68k__) || defined(VOICE_TEST)
#include <stdint.h>

typedef struct
{
    const char *key;
    const uint8_t *data;
    uint32_t length; // DAC samples, including any partial final group
} VoiceClip;

typedef struct
{
    int16_t delta;
    uint16_t next;
} VoiceStep;

#include "voice_data.h"

static const VoiceClip *voiceClip;
static const uint8_t *source;
static uint32_t remaining;
static uint16_t value, state;
static uint8_t tail[6], consumed;

void voiceStop(void)
{
    voiceClip = 0;
}

int voiceActive(void)
{
    return voiceClip != 0;
}

void voicePlay(const char *key)
{
    voiceStop();
    if (!key) return;
    unsigned lo = 0, hi = sizeof(voiceClips) / sizeof(voiceClips[0]);
    while (lo < hi)
    {
        unsigned mid = (lo + hi) >> 1;
        const VoiceClip *clip = &voiceClips[mid];
        const char *a = key, *b = clip->key;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a < *b) hi = mid;
        else if (*a > *b) lo = mid + 1;
        else
        {
            voiceClip = clip;
            source = clip->data;
            remaining = clip->length;
            value = 2740;
            state = 0;
            consumed = sizeof(tail);
            return;
        }
    }
}

// The encoder constrains the reconstruction to 0..5461. Predictor = 3/4
// of the previous signal; the table includes the offset for unsigned PCM.
static inline uint16_t decode(uint16_t code)
{
    const VoiceStep *step = &voiceSteps[state + (code & 3)];
    state = step->next;
    value = value - (value >> 2) + step->delta;
    return value;
}

// Four 4 kHz codes per byte (MSB first). At 6 kHz the phases are 0, 2/3,
// 1/3. Scaling the predictor by 64/3 makes interpolation a 16-bit sum
// followed by a shift, even at full scale.
static inline void renderByte(uint8_t *dst)
{
    uint16_t codes = *source++;
    uint16_t a = value;
    uint16_t b = decode(codes >> 6);
    uint16_t c = decode(codes >> 4);
    uint16_t d = decode(codes >> 2);
    uint16_t e = decode(codes);
    dst[0] = (a + a + a) >> 6;
    dst[1] = (a + b + b) >> 6;
    dst[2] = (b + b + c) >> 6;
    dst[3] = (c + c + c) >> 6;
    dst[4] = (c + d + d) >> 6;
    dst[5] = (d + d + e) >> 6;
}

unsigned voiceRender(unsigned char *dst, unsigned capacity)
{
    if (!voiceClip || !capacity) return 0;
    unsigned count = remaining < capacity ? (unsigned)remaining : capacity;
    unsigned left = count;
    while (left && consumed < sizeof(tail))
    {
        *dst++ = tail[consumed++];
        --left;
    }
    while (left >= sizeof(tail))
    {
        renderByte(dst);
        dst += sizeof(tail);
        left -= sizeof(tail);
    }
    if (left)
    {
        renderByte(tail);
        consumed = 0;
        while (left--) *dst++ = tail[consumed++];
    }
    remaining -= count;
    if (!remaining) voiceStop();
    return count;
}
#endif
