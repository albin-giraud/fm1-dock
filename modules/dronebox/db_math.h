/* SPDX-License-Identifier: GPL-3.0-only */
/* DRONEBOX: the few float functions the engine needs, without libm and without double (the FM-1's
 * FPU is single precision only, docs/RULES.md). Accuracy: ~1e-6 relative for exp2, ~2e-7 for sin. */
#ifndef DB_MATH_H
#define DB_MATH_H
#include <stdint.h>

#define DB_PI 3.14159265f
#define DB_2PI 6.28318531f

static inline float db_floorf(float x)
{
    int32_t i = (int32_t)x;                     /* truncates toward zero */
    return (float)(i - (x < (float)i));
}

static inline float db_absf(float x) { return x < 0.0f ? -x : x; }

/* 2^x, x clamped to [-126, 126] */
static inline float db_exp2f(float x)
{
    union { float f; uint32_t u; } v;
    float fi, r, p;
    if (x < -126.0f) x = -126.0f;
    if (x > 126.0f) x = 126.0f;
    fi = db_floorf(x);
    r = x - fi;                                 /* 0..1 */
    /* 2^r on [0,1): degree 6, fitted for relative error (~2e-9 before float rounding) */
    p = 2.169060917e-4f;
    p = p * r + 1.244308151e-3f;
    p = p * r + 9.678472555e-3f;
    p = p * r + 5.548352472e-2f;
    p = p * r + 2.402297958e-1f;
    p = p * r + 6.931469871e-1f;
    p = p * r + 1.0f;
    v.u = (uint32_t)((int32_t)fi + 127) << 23;
    return v.f * p;
}

/* e^x - 1, accurate for small x too (the coefficients 1 - e^-x of smoothers and decays) */
static inline float db_expm1f(float x)
{
    if (x > -0.25f && x < 0.25f)
        return x * (1.0f + x * (0.5f + x * (1.66666667e-1f + x * (4.16666667e-2f + x * (8.33333333e-3f + x * 1.38888889e-3f)))));
    return db_exp2f(x * 1.44269504f) - 1.0f;
}

static inline float db_expf(float x)
{
    if (x > -0.25f && x < 0.25f) return 1.0f + db_expm1f(x);
    return db_exp2f(x * 1.44269504f);
}

/* log2(x), x > 0 */
static inline float db_log2f(float x)
{
    union { float f; uint32_t u; } v = {x};
    int32_t e = (int32_t)((v.u >> 23) & 255u) - 127;
    float m, t, t2;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;   /* mantissa 1..2 */
    m = v.f;
    if (m > 1.41421356f) { m *= 0.5f; e++; }
    t = (m - 1.0f) / (m + 1.0f);               /* atanh series: ln m = 2(t + t^3/3 + t^5/5 + t^7/7) */
    t2 = t * t;
    return (float)e + 2.88539008f * t * (1.0f + t2 * (0.333333333f + t2 * (0.2f + t2 * 0.142857143f)));
}

/* sin(x), any x */
static inline float db_sinf(float x)
{
    float k = db_floorf(x * 0.159154943f + 0.5f), x2;
    x -= k * DB_2PI;                            /* -pi..pi */
    if (x > 1.57079633f) x = DB_PI - x;
    else if (x < -1.57079633f) x = -DB_PI - x;  /* -pi/2..pi/2 */
    x2 = x * x;
    return x * (1.0f + x2 * (-1.66666667e-1f + x2 * (8.33333333e-3f + x2 * (-1.98412698e-4f
              + x2 * (2.75573192e-6f + x2 * -2.50521084e-8f)))));
}

static inline float db_cosf(float x) { return db_sinf(x + 1.57079633f); }
static inline float db_tanf(float x) { return db_sinf(x) / db_cosf(x); }

static inline float db_tanhf(float x)
{
    float e;
    if (x > 9.0f) return 1.0f;
    if (x < -9.0f) return -1.0f;
    e = db_exp2f(2.88539008f * x);             /* e^(2x) */
    return (e - 1.0f) / (e + 1.0f);
}

#endif
