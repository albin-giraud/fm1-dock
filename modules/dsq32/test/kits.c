/* SPDX-License-Identifier: GPL-3.0-only */
/* The track sounds by kit: for each genre and each of its three sounds a track, every track set to that sound,
 * this port's own patterns, two bars each, into one WAV (stereo int16, 44.1 kHz, the module's output stage). */
#include <stdio.h>
#include <string.h>
#include "dsq_engine.h"
#include "../dsq_engine.c"
#define DSQ_NO_FACTORY 1
#include "presets_any.h"
#include "../dsq_sounds.h"

static void wr32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }

int main(int argc, char **argv)
{
    static const int PAT[4] = {1, 1, 3, 2}, BPM[4] = {124, 132, 100, 128};
    FILE *f = fopen(argc > 1 ? argv[1] : "kits.wav", "wb");
    fwrite("RIFF\0\0\0\0WAVEfmt ", 1, 16, f);
    wr32(f, 16); wr32(f, 0x00020001u); wr32(f, 44100); wr32(f, 44100 * 4); wr32(f, 0x00100004u);
    fwrite("data", 1, 4, f); wr32(f, 0);
    uint32_t frames = 0;
    for (int g = 0; g < 4; g++)
        for (int j = 0; j < 3; j++) {
            dsq_init();
            dsq_preset(preset_any(PAT[g]));
            for (int v = 0; v < NVOICE; v++)
                for (int i = 0; i < GRP_N[v]; i++) dsq_cur.p[GRP[v][i]] = SND[v][g * 3 + j].p[i];
            if (g == 2) { dsq_cur.p[P_FX_BD + V_SD] = 110; dsq_cur.p[P_FX_BD + V_T1] = 110; }   /* some delay */
            dsq_tempo((uint32_t)BPM[g]);
            dsq_play(1);
            fprintf(stderr, "%5.1f s  %-7s:", frames / 44100.0, SND_GENRE[g]);
            for (int v = 0; v < NVOICE; v++) fprintf(stderr, " %s%s", SND[v][g * 3 + j].name, v < 6 ? "," : "\n");
            uint32_t n = (uint32_t)(44100.0 * 60 / BPM[g] * 8);           /* two bars */
            int32_t out[512];
            for (uint32_t b = 0; b < n / 256; b++) {
                memset(out, 0, sizeof out);
                dsq_render(out, 256);
                for (int i = 0; i < 512; i++) {
                    int32_t s = out[i] > 32767 ? 32767 : (out[i] < -32767 ? -32767 : out[i]);
                    int16_t q = (int16_t)s;
                    fwrite(&q, 2, 1, f);
                }
                frames += 256;
            }
        }
    fseek(f, 4, SEEK_SET); wr32(f, 36 + frames * 4);
    fseek(f, 40, SEEK_SET); wr32(f, frames * 4);
    fclose(f);
    return 0;
}
