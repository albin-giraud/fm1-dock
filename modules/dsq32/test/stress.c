/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
/* The worst case: every voice on every step, every send open, at 250 BPM: the render time per block. */
#include <string.h>
#include <time.h>
#include "dsq_engine.h"
#include "../dsq_engine.c"
#include "presets_any.h"
int main(void) {
    dsq_init(); dsq_preset(preset_any(4));
    for (int r = 0; r < 8; r++) dsq_cur.grid[r] = 0xFFFFFFFFu;
    for (int k = 0; k < 7; k++) dsq_cur.p[P_FX_BD + k] = 127;   /* every send on */
    dsq_cur.p[P_OH_D] = 127; dsq_cur.p[P_CR_D] = 127; dsq_cur.p[P_CR_DN] = 127; dsq_cur.p[P_T2_DEC] = 120;
    dsq_tempo(250); dsq_play(1);
    int32_t out[512]; unsigned long long n = 0, act = 0;
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int b = 0; b < 20000; b++) { memset(out, 0, sizeof out); dsq_render(out, 256); for (int k=0;k<7;k++) act += vo[k].on; n++; }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / n;
    printf("all voices: %.1f us per 256-frame block on this PC, %.2f voices active on average\n", ns / 1000, act / (double)n);
    return 0;
}
