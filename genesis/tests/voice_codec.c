/* Host-only check of the generated table and the cartridge streaming API. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VOICE_TEST
#include "../src/voice.c"

static void checkClip(const VoiceClip *clip)
{
    unsigned char buf[178];
    unsigned length = clip->length;
    unsigned frames = (length + 5) / 6 * 4;
    int *pcm = malloc((frames + 1) * sizeof(*pcm));
    assert(pcm);

    // Scalar reference: decode each 4 kHz sample first. Check the range
    // required by the cartridge's branch-free interpolation.
    pcm[0] = 2740;
    unsigned base = 0;
    for (unsigned i = 0; i < frames; ++i)
    {
        unsigned code = (clip->data[i / 4] >> (6 - 2 * (i % 4))) & 3;
        const VoiceStep *step = &voiceSteps[base + code];
        pcm[i + 1] = (3 * pcm[i] + 3) / 4 + step->delta;
        assert(pcm[i + 1] >= 0 && pcm[i + 1] <= 5461);
        base = step->next;
    }

    voicePlay(clip->key);
    assert(voiceRender(NULL, 0) == 0);
    for (unsigned pos = 0, cap = 0; pos < length; cap = (cap + 73) % 177)
    {
        assert(voiceActive() && voiceClip == clip);
        memset(buf, 0x55, sizeof(buf));
        unsigned n = voiceRender(buf + 1, cap);
        assert(n == (cap < length - pos ? cap : length - pos));
        assert(buf[0] == 0x55);
        for (unsigned i = 1 + n; i < sizeof(buf); ++i) assert(buf[i] == 0x55);
        for (unsigned i = 0; i < n; ++i)
        {
            unsigned index = 2 * (pos + i) / 3, frac = 2 * (pos + i) % 3;
            int sample = (3 - frac) * pcm[index] + frac * pcm[index + 1];
            assert(buf[1 + i] == sample / 64);
        }
        assert(fwrite(buf + 1, 1, n, stdout) == n);
        pos += n;
    }
    assert(!voiceActive() && !voiceClip && !voiceRender(buf, 176));
    free(pcm);
}

int main(void)
{
    unsigned char buf[176];
    const char *missing[] = {NULL, "", "INTRO_01", "INTRO_020", "POLI_MATT_3",
                             "POLI_MATT_4", "MATT_STAYS_HOLY", "ZZZ"};
    assert(!voiceActive() && !voiceRender(buf, sizeof(buf)));
    for (unsigned i = 0; i < sizeof(missing) / sizeof(*missing); ++i)
    {
        voicePlay("INTRO_02");
        assert(voiceRender(buf, 173) == 173);
        voicePlay(missing[i]);
        assert(!voiceActive() && !voiceRender(buf, sizeof(buf)));
    }
    voicePlay("BYE");
    assert(voiceRender(buf, 1) == 1);
    voiceStop();
    assert(!voiceActive() && !voiceRender(buf, 1));

    assert(sizeof(voiceClips) / sizeof(voiceClips[0]) == 145);
    for (unsigned i = 0; i < 145; ++i)
    {
        if (i) assert(strcmp(voiceClips[i-1].key, voiceClips[i].key) < 0);
        voicePlay("LOBHUDEL");
        assert(voiceRender(buf, 175) == 175); // replace mid-byte, even on restart
        checkClip(&voiceClips[i]);
    }
    return 0;
}
