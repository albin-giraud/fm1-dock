/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test: renders a preset of DSQ-32 to a WAV file, as the FM-1 would (256-frame blocks,
 * Q15, clipped at +-32767 after the module), and reports peaks, clipping and render time.
 *   cc -O2 -mgeneral-regs-only -I.. render.c -o render
 *   ./render PRESET_INDEX SECONDS BPM out.wav */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dsq_engine.h"
#include "../dsq_engine.c"
#include "presets_any.h"
#include "../dsq_presets_artist.h"

static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void w16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

int main(int argc, char **argv)
{
    int art = argc > 1 && argv[1][0] == 'a';          /* a0 .. a14: the artists' presets, at their tempo */
    int pi = argc > 1 ? atoi(argv[1] + art) : 4;
    int secs = argc > 2 ? atoi(argv[2]) : 8;
    int bpm = argc > 3 ? atoi(argv[3]) : 128;
    const char *path = argc > 4 ? argv[4] : "out.wav";
    dsq_init();
    dsq_preset(art ? &DSQ_ARTIST[pi % DSQ_NARTIST] : preset_any(pi));
    if (art) bpm = DSQ_ARTIST[pi % DSQ_NARTIST].bpm;
    dsq_tempo((uint32_t)bpm);
    dsq_play(1);
    uint32_t frames = (uint32_t)secs * 44100u / 256u * 256u;
    FILE *f = fopen(path, "wb");
    fwrite("RIFF", 1, 4, f); w32(f, 36 + frames * 4); fwrite("WAVEfmt ", 1, 8, f);
    w32(f, 16); w16(f, 1); w16(f, 2); w32(f, 44100); w32(f, 44100 * 4); w16(f, 4); w16(f, 16);
    fwrite("data", 1, 4, f); w32(f, frames * 4);
    int32_t out[512];
    int32_t peak = 0, peak_raw = 0;
    uint32_t clipped = 0;
    uint64_t worst = 0, total = 0;
    for (uint32_t b = 0; b < frames / 256; b++) {
        memset(out, 0, sizeof out);
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        dsq_render(out, 256);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        uint64_t ns = (uint64_t)(t1.tv_sec - t0.tv_sec) * 1000000000ull + (uint64_t)(t1.tv_nsec - t0.tv_nsec);
        total += ns;
        if (ns > worst) worst = ns;
        for (int i = 0; i < 512; i++) {
            int32_t s = out[i];
            if (s > peak_raw) peak_raw = s;
            if (-s > peak_raw) peak_raw = -s;
            if (s > 32767) { s = 32767; clipped++; }
            if (s < -32767) { s = -32767; clipped++; }
            if (s > peak) peak = s;
            if (-s > peak) peak = -s;
            w16(f, (uint16_t)(int16_t)s);
        }
    }
    fclose(f);
    printf("%-16s %3d BPM  peak %6d (raw %6d)  clipped %u samples  render avg %llu us, worst %llu us (budget 5805)\n",
           dsq_cur.name, bpm, peak, peak_raw, clipped,
           (unsigned long long)(total / (frames / 256) / 1000), (unsigned long long)(worst / 1000));
    return 0;
}
