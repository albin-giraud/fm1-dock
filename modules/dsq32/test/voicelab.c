/* SPDX-License-Identifier: GPL-3.0-only */
/* The track sounds' bench: reads lines "voice morph idx idx ..." (the voice's EDIT settings in GRP order, as step
 * indices), renders one hit of each (vel 127, 0 dB, centre, no delay, out 0 dB) and prints what it measures:
 * peak, the pitch at 10 / 60 / 200 ms (zero crossings), the time to -20 / -40 dB, the brightness (a crude
 * centroid from the first difference). With -w DIR, also DIR/NNN.raw (mono int16) for listening. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "dsq_engine.h"
#include "../dsq_engine.c"

#define N (44100 * 4)
static int16_t buf[N];

static double zc_hz(int a, int b)        /* from the first to the last upward crossing, interpolated */
{
    double t0 = -1, t1 = -1;
    int z = 0;
    for (int i = a + 1; i < b && i < N; i++)
        if (buf[i - 1] < 0 && buf[i] >= 0) {
            double t = i - 1 + (double)-buf[i - 1] / (buf[i] - buf[i - 1]);
            if (t0 < 0) t0 = t;
            t1 = t;
            z++;
        }
    return z > 1 ? (z - 1) * 44100.0 / (t1 - t0) : 0;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 2 && !strcmp(argv[1], "-w") ? argv[2] : 0;
    char line[2048];
    int no = 0;
    while (fgets(line, sizeof line, stdin)) {
        char *p = line;
        int v = (int)strtol(p, &p, 10), m = (int)strtol(p, &p, 10);
        dsq_init();
        dsq_preset_t pr; memset(&pr, 0, sizeof pr);
        for (int i = 0; i < NPARAM; i++) pr.p[i] = PDESC[i].def;
        dsq_preset(&pr);
        for (int k = 0; k < GRP_N[v]; k++) dsq_cur.p[GRP[v][k]] = (uint8_t)strtol(p, &p, 10);
        for (int k = 0; k < 7; k++) { dsq_cur.p[P_PAN_BD + k] = 50; dsq_cur.p[P_LV_BD + k] = 96; }   /* -12 dB: under the limiter */
        dsq_cur.p[P_MSTR] = 120; dsq_cur.p[P_D_ON] = 0;
        dsq_cur.p[P_S_MAN] = 1; dsq_cur.p[P_S_MRPH] = (uint8_t)m;
        dsq_out_gain(0);
        dsq_hit((uint32_t)v, 127);
        int32_t out[512];
        for (int b = 0; b < N / 256; b++) {
            memset(out, 0, sizeof out);
            dsq_render(out, 256);
            for (int i = 0; i < 256; i++) buf[b * 256 + i] = (int16_t)out[2 * i];
        }
        int pk = 0, ipk = 0;
        for (int i = 0; i < N; i++) { int a = abs(buf[i]); if (a > pk) { pk = a; ipk = i; } }
        /* envelope: max over 5 ms windows */
        double t20 = 0, t40 = 0;
        for (int i = ipk; i < N; i += 220) {
            int w = 0;
            for (int j = i; j < i + 220 && j < N; j++) if (abs(buf[j]) > w) w = abs(buf[j]);
            double db = 20 * log10((w + 1.0) / (pk + 1.0));
            if (!t20 && db < -20) t20 = i / 44.1;
            if (!t40 && db < -40) { t40 = i / 44.1; break; }
        }
        double e0 = 0, e1 = 0;
        int L = (int)(t20 > 5 ? t20 * 44.1 : 2205);
        for (int i = 1; i < L; i++) { double d = buf[i] - buf[i - 1]; e1 += d * d; e0 += (double)buf[i] * buf[i]; }
        double bright = e0 > 0 ? 44100 / (2 * M_PI) * sqrt(e1 / e0) : 0;
        printf("%3d  pk %5.1fdB  f3-17 %5.0f f40-80 %5.0f f180-220 %5.0f  t20 %5.0fms t40 %5.0fms  bright %5.0fHz\n", no,
               20 * log10(pk / 32767.0 + 1e-9) + 12, zc_hz(132, 750), zc_hz(1764, 3528), zc_hz(7938, 9702), t20, t40, bright);
        if (dir) {
            char fn[256]; snprintf(fn, sizeof fn, "%s/%03d.raw", dir, no);
            FILE *f = fopen(fn, "wb"); fwrite(buf, 2, (size_t)(t40 > 0 ? t40 * 44.1 + 4410 : N), f); fclose(f);
        }
        no++;
        fflush(stdout);
    }
    return 0;
}
