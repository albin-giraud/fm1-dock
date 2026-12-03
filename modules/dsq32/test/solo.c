/* SPDX-License-Identifier: GPL-3.0-only */
/* Renders each voice of a preset alone, one hit, to solo_<voice>.raw (mono int16) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsq_engine.h"
#include "../dsq_engine.c"
#include "presets_any.h"
int main(int argc, char **argv) {
    int pi = argc > 1 ? atoi(argv[1]) : 4;
    int m = argc > 2 ? atoi(argv[2]) : 0;   /* morph 0..100 via manual */
    const char *nm[7] = {"BD","SD","CH","OH","T1","T2","CR"};
    for (int v = 0; v < 7; v++) {
        dsq_init(); dsq_preset(preset_any(pi));
        dsq_cur.p[P_S_MAN] = 1; dsq_cur.p[P_S_MRPH] = (uint8_t)m;
        for (int k = 0; k < 7; k++) { dsq_cur.p[P_PAN_BD + k] = 50; dsq_cur.p[P_LV_BD + k] = 120; } /* 0 dB centre */
        dsq_cur.p[P_MSTR] = 120; dsq_cur.p[P_D_ON] = 0;
        dsq_hit(v, 127);
        char fn[64]; sprintf(fn, "solo_%d_%s.raw", pi, nm[v]);
        FILE *f = fopen(fn, "wb");
        for (int b = 0; b < 44100 * 2 / 256; b++) {
            int32_t out[512]; memset(out, 0, sizeof out); dsq_render(out, 256);
            for (int i = 0; i < 256; i++) { int32_t s = out[2*i]; if (s > 32767) s = 32767; if (s < -32767) s = -32767; int16_t q = (int16_t)s; fwrite(&q, 2, 1, f); }
        }
        fclose(f);
    }
    return 0;
}
