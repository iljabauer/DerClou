/* Render through the desktop mixer, retaining tracker events instead of PCM.
 * Include the original implementation to observe its private row/voice state. */
#include "sound/mxr_hsc.c"

void *MemAlloc(uint32_t size) { return calloc(1, size); }
void MemFree(void *mem, uint32_t size)
{
    (void)size;
    free(mem);
}

int main(int argc, char **argv)
{
    if (argc != 2 || YM3812Init(OPL_NUM_CHIPS, OPL_INTERNAL_FREQ, OPL_FREQUENCY)) return 1;
    MXR_InputHSC *input = (MXR_InputHSC *)MXR_CreateInputHSC(argv[1]);
    if (!input) return 1;
    HSC_File *h = &input->hscFile;
    /* TITLE requests nonexistent instrument 207 on the unused ninth intro
     * channel. Keep its default instrument to avoid an out-of-bounds read. */
    if (h->pattern[0].note[8][7] == 128 && h->pattern[0].effect[8][7] == 207)
        h->pattern[0].effect[8][7] = 8;

    short samples[HSC_BUFFER_SIZE];
    int started = 0, audible = 0;
    printf("%u %d %d", HSC_BUFFER_SIZE, OPL_FREQUENCY, OPL_INTERNAL_FREQ);
    for (int i = 0; i < 12; ++i) printf(" %d", freq_table[i]);
    putchar('\n');
    for (int tick = 0; tick < 50 * 64 * 16; ++tick)
    {
        int index = h->hsc_index, line = h->hsc_line, pattern = h->pattern_table[index];
        int previous[9];
        for (int c = 0; c < 9; ++c) previous[c] = h->hsc_ch_note[c];
        MXR_ProcessInputHSC(input, samples, HSC_BUFFER_SIZE);
        for (unsigned i = 0; !audible && i < HSC_BUFFER_SIZE; ++i) audible = samples[i] != 0;
        if (index == h->hsc_index && line == h->hsc_line) continue;
        if (!index && !line && started)
        {
            printf("repeat %d\n", tick);
            MXR_DestroyInputHSC(input);
            YM3812Shutdown();
            return !audible;
        }
        started = 1;
        /* On the wrap row the mixer releases all channels before synthesis. */
        if (!h->hsc_index && !h->hsc_line)
        {
            printf("reset %d\n", tick);
            continue;
        }
        printf("%d %d %d", tick, pattern, line);
        for (int c = 0; c < 9; ++c)
        {
            int note = h->pattern[pattern].note[c][line];
            int multiple = h->instrument[h->hsc_ch_inst[c]].car_am_vib_eg_ksr_multi & 15;
            /* Report actual frequency changes, including slides after key-off. */
            if (!note && previous[c] != h->hsc_ch_note[c]) note = -1;
            printf(" %d %d %d %d", note, multiple, h->hsc_ch_octave[c], h->hsc_ch_note[c]);
        }
        putchar('\n');
    }
    return 1; /* missing repeat */
}
