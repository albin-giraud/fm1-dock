/* SPDX-License-Identifier: GPL-3.0-only */
/* DSQ-32 for fm1-dock: seven drum voices, a 32-step sequencer with accent, shuffle and morph, a
 * mixer and a tempo-synced delay. After the Reaktor ensemble by Martin Brinkmann (NI, 2000):
 * the panel, the ranges and the snapshots come from the ensemble file; what happens inside each
 * macro is reconstructed (see README.md, "Hypotheses").
 *
 * Integers only, no 64-bit division. Audio is Q15 (+-32767 = full scale), envelopes Q31,
 * phases 32-bit, filter coefficients Q28. */
#include "dsq_engine.h"

dsq_preset_t dsq_cur;
volatile uint32_t dsq_step, dsq_ticks, dsq_hits;

#define BLK 256
#define INC_MAX 1803886264u /* 0.42 fs: the filters stop there */
#define FSH 6               /* filter headroom: audio << FSH inside the filters */

/* ---------------------------------------------------------------- small helpers */

static inline int32_t clamp32(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline int32_t iabs(int32_t x) { return x < 0 ? -x : x; }
static inline int32_t mul15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }

/* a note (Q8 semitones, MIDI numbering) -> phase increment */
static uint32_t note_inc(int32_t q8)
{
    int32_t n = q8 >> 8;
    uint32_t f = (uint32_t)q8 & 255u;
    if (n < NOTE_LO) { n = NOTE_LO; f = 0; }
    if (n >= NOTE_HI) { n = NOTE_HI - 1; f = 255; }
    return (uint32_t)(((uint64_t)NOTE_INC[n - NOTE_LO] * FINE_Q30[f]) >> 30);
}

static inline int32_t hz_inc(int32_t v100) { return (v100 / 100) * (int32_t)HZ_INC; } /* <= 5000 Hz */
static inline int32_t q8_of(int32_t v100) { return v100 * 64 / 25; }                  /* v100 * 256 / 100 */
static inline int32_t q15_of(int32_t v100) { return (v100 * 32767 + 50) / 100; }

static inline uint32_t time_k(int32_t v100)
{
    int32_t k = (v100 - TIME_LO100) / 50;
    return (uint32_t)clamp32(k, 0, TIME_N - 1);
}

static inline int32_t db_q14(int32_t v100)
{
    int32_t k = (v100 - DB_LO100) / 50;
    return DB_Q14[clamp32(k, 0, DB_N - 1)];
}

/* the morph between a (morph 0) and b (morph 1), m 0..100, in hundredths */
static inline int32_t mix100(uint32_t a, uint32_t b, int32_t m)
{
    int32_t va = dsq_v100(a), vb = dsq_v100(b);
    return va + (vb - va) * m / 100;
}

static inline void pan_q15(int32_t v100, int32_t *l, int32_t *r)
{
    int32_t k = clamp32((v100 + 100) * 64 / 200, 0, 64);
    *l = PAN_Q15[64 - k];
    *r = PAN_Q15[k];
}

/* tanh(drive * x), drive Q8 */
static inline int32_t sat(int32_t x, int32_t drive_q8)
{
    int32_t z = (int32_t)(((int64_t)x * drive_q8) >> 8) + 4 * 32768;
    if (z <= 0) return -32767;
    if (z >= 8 * 32768) return 32767;
    int32_t k = z >> 9, fr = z & 511;
    return TANH_Q15[k] + (((TANH_Q15[k + 1] - TANH_Q15[k]) * fr) >> 9);
}

/* waveforms from a 32-bit phase, Q15 */
static inline int32_t w_saw(uint32_t ph) { return (int32_t)ph >> 16; }
static inline int32_t w_sq(uint32_t ph) { return (ph & 0x80000000u) ? -32767 : 32767; }
static inline int32_t w_tri(uint32_t ph) { return clamp32(32767 - 2 * iabs((int32_t)ph >> 16), -32767, 32767); }
static inline int32_t w_par(uint32_t ph) { int32_t s = (int32_t)ph >> 16; return (s * (32767 - iabs(s))) >> 13; }

static inline int32_t noise(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return (int32_t)x >> 16;
}

/* ---------------------------------------------------------------- envelopes */

typedef struct { uint32_t e, att, dec; uint8_t st; } env_t; /* st 0 off, 1 attack, 2 decay */

static void env_go(env_t *e, int attack, int32_t a100, int32_t d100)
{
    e->dec = DECAY_Q31[time_k(d100)];
    if (attack) { e->att = ATTACK_INC[time_k(a100)]; e->st = 1; }  /* from where it is, as Reaktor's */
    else { e->e = 0x7FFFFFFFu; e->st = 2; }
}

static inline int32_t env_run(env_t *e) /* Q15 */
{
    if (e->st == 1) {
        uint32_t n = e->e + e->att;
        if (n >= 0x7FFFFFFFu) { e->e = 0x7FFFFFFFu; e->st = 2; } else e->e = n;
    } else if (e->st == 2) {
        e->e = (uint32_t)(((uint64_t)e->e * e->dec) >> 31);
        if (e->e < 8192u) { e->e = 0; e->st = 0; }
    }
    return (int32_t)(e->e >> 16);
}

/* ---------------------------------------------------------------- the 2-pole filter (ZDF SVF) */

typedef struct { int32_t ic1, ic2, a1, a2, a3, k; } svf_t;

static void svf_set(svf_t *f, uint32_t inc, int32_t res_q15)
{
    if (inc > INC_MAX) inc = INC_MAX;
    if (inc < 2000u) inc = 2000u;                     /* ~20 mHz: keeps g above zero */
    uint32_t k = inc >> 21, fr = (inc >> 5) & 0xFFFFu;
    int32_t g = TAN_Q28[k] + (int32_t)(((int64_t)(TAN_Q28[k + 1] - TAN_Q28[k]) * fr) >> 16);
    int32_t kk = (2 << 28) - (clamp32(res_q15, 0, 32440) << 14);  /* k = 2 - 2 res */
    int32_t den = (1 << 14) + (int32_t)(((int64_t)g * (g + kk)) >> 42);
    int32_t a1 = (int32_t)((1u << 30) / (uint32_t)den) << 12;
    f->k = kk;
    f->a1 = a1;
    f->a2 = (int32_t)(((int64_t)g * a1) >> 28);
    f->a3 = (int32_t)(((int64_t)g * f->a2) >> 28);
}

/* one sample; returns the low pass, *hp the high pass (x and the outputs << FSH) */
static inline int32_t svf_run(svf_t *f, int32_t x, int32_t *hp)
{
    int32_t v3 = x - f->ic2;
    int32_t v1 = (int32_t)(((int64_t)f->a1 * f->ic1 + (int64_t)f->a2 * v3) >> 28);
    int32_t v2 = f->ic2 + (int32_t)(((int64_t)f->a2 * f->ic1 + (int64_t)f->a3 * v3) >> 28);
    f->ic1 = clamp32(2 * v1 - f->ic1, -0x3FFFFFFF, 0x3FFFFFFF);
    f->ic2 = clamp32(2 * v2 - f->ic2, -0x3FFFFFFF, 0x3FFFFFFF);
    if (hp) *hp = x - (int32_t)(((int64_t)f->k * v1) >> 28) - v2;
    return v2;
}

/* ---------------------------------------------------------------- voices */

typedef struct {
    uint8_t on;
    int32_t lvl;                    /* the gate's level (accent), Q15 */
    uint32_t ph, ph2, ph3;          /* oscillator phases */
    uint32_t inc, inc2, inc3;
    env_t ea, ef, ex;               /* amplitude, modulation, extra */
    svf_t f1, f2;
    uint32_t cut;                   /* cutoff increment at rest */
    int32_t amt1, amt2;             /* envelope amounts, in increments */
    int32_t res, res2;              /* Q15 */
    int32_t mix, mix2, am;          /* Q15 balances */
    int32_t drive, clip, penv, thr; /* Q8, Q15, Q12, pulse threshold */
    uint32_t nz;                    /* this voice's noise */
    uint8_t sub;                    /* filter update counter */
} voice_t;

static voice_t vo[NVOICE];
static int32_t tune_q8;

static void trig_bd(voice_t *v, int32_t m)
{
    v->inc = note_inc(q8_of(mix100(P_BD_P0, P_BD_P1, m)) + tune_q8);
    v->amt1 = hz_inc(dsq_v100(P_BD_PMD));
    v->cut = note_inc(q8_of(mix100(P_BD_CUT0, P_BD_CUT1, m)));
    v->amt2 = hz_inc(dsq_v100(P_BD_FMD));
    v->res = q15_of(dsq_v100(P_BD_RES));
    v->mix = q15_of(dsq_v100(P_BD_WAV));
    v->drive = q8_of(dsq_v100(P_BD_SAT));
    v->clip = q15_of((dsq_v100(P_BD_CLIP) + 100) / 2);
    env_go(&v->ef, 0, 0, mix100(P_BD_FD0, P_BD_FD1, m));
    env_go(&v->ea, 0, 0, dsq_v100(P_BD_DEC));
    v->ph = v->ph2 = v->ph3 = 0;
}

static void run_bd(voice_t *v, int32_t *o, int n)
{
    for (int i = 0; i < n; i++) {
        int32_t ef = env_run(&v->ef);
        uint32_t inc = v->inc + (uint32_t)(((int64_t)ef * v->amt1) >> 15);
        uint32_t m0 = v->ph2;
        v->ph += inc;
        v->ph2 += v->inc;                           /* the sync master stays at the pitch */
        v->ph3 = (v->ph2 < m0) ? 0 : v->ph3 + inc;  /* the swept saw, reset by the master */
        int32_t par = w_par(v->ph), saw = w_saw(v->ph3);
        int32_t x = par + mul15(saw - par, v->mix);
        if ((v->sub++ & 7) == 0) svf_set(&v->f1, v->cut + (uint32_t)(((int64_t)ef * v->amt2) >> 15), v->res);
        int32_t y = svf_run(&v->f1, x << FSH, 0) >> FSH;
        int32_t a = mul15(env_run(&v->ea), v->lvl);
        y = sat(mul15(y, a), v->drive);
        if (v->clip > 0) {
            int32_t c = 32767 - mul15(16000, v->clip);  /* clip harder as Clip goes up */
            y = clamp32(y + mul15(y, v->clip * 3), -c, c);
        }
        o[i] = y;
    }
    if (v->ea.st == 0) v->on = 0;
}

/* the snare and both toms: one envelope for the level, the pitch and the cutoff */
static void trig_sd(voice_t *v, int32_t m)
{
    v->inc = note_inc(q8_of(mix100(P_SD_P0, P_SD_P1, m)) + tune_q8);
    v->penv = dsq_v100(P_SD_PENV) * 4096 / 100;
    v->amt1 = hz_inc(dsq_v100(P_SD_NS));
    v->cut = note_inc(q8_of(mix100(P_SD_CUT0, P_SD_CUT1, m)));
    v->amt2 = hz_inc(dsq_v100(P_SD_FENV));
    v->res = q15_of(dsq_v100(P_SD_RES));
    v->mix = q15_of(dsq_v100(P_SD_NSBAL));
    v->drive = q8_of(dsq_v100(P_SD_SAT));
    env_go(&v->ea, 0, 0, mix100(P_SD_DEC0, P_SD_DEC1, m));
    v->ph = 0;
}

static void run_sd(voice_t *v, int32_t *o, int n)
{
    for (int i = 0; i < n; i++) {
        int32_t e = env_run(&v->ea);
        int32_t nz = noise(&v->nz);
        int64_t inc = (int64_t)v->inc + (((int64_t)v->inc * v->penv * e) >> 27) + (((int64_t)nz * v->amt1) >> 15);
        v->ph += (uint32_t)inc;
        int32_t t = w_tri(v->ph);
        int32_t x = t + mul15(nz - t, v->mix);
        if ((v->sub++ & 7) == 0) svf_set(&v->f1, v->cut + (uint32_t)(((int64_t)e * v->amt2) >> 15), v->res);
        int32_t y = svf_run(&v->f1, x << FSH, 0) >> FSH;
        o[i] = sat(mul15(y, mul15(e, v->lvl)), v->drive);
    }
    if (v->ea.st == 0) v->on = 0;
}

static void trig_tom(voice_t *v, int32_t m, int t2)
{
    const uint32_t P0 = t2 ? P_T2_P0 : P_T1_P0, P1 = t2 ? P_T2_P1 : P_T1_P1;
    const uint32_t C0 = t2 ? P_T2_CUT0 : P_T1_CUT0, C1 = t2 ? P_T2_CUT1 : P_T1_CUT1;
    v->inc = note_inc(q8_of(mix100(P0, P1, m)) + tune_q8);
    v->penv = dsq_v100(t2 ? P_T2_PENV : P_T1_PENV) * 4096 / 100;
    v->cut = note_inc(q8_of(mix100(C0, C1, m)));
    v->amt2 = hz_inc(dsq_v100(t2 ? P_T2_FENV : P_T1_FENV));
    v->res = q15_of(dsq_v100(t2 ? P_T2_RES : P_T1_RES));
    v->mix = q15_of(dsq_v100(t2 ? P_T2_WAV : P_T1_WAV));
    v->drive = q8_of(dsq_v100(t2 ? P_T2_SAT : P_T1_SAT));
    v->thr = t2 ? clamp32(dsq_v100(P_T2_PW), -95, 95) * 21474836 : 0;   /* PW -> threshold offset */
    env_go(&v->ea, 0, 0, dsq_v100(t2 ? P_T2_DEC : P_T1_DEC));
    v->ph = 0;
}

static void run_tom(voice_t *v, int32_t *o, int n, int t2)
{
    for (int i = 0; i < n; i++) {
        int32_t e = env_run(&v->ea);
        v->ph += v->inc + (uint32_t)(((int64_t)v->inc * v->penv * e) >> 27);
        int32_t a = w_tri(v->ph);
        int32_t b = t2 ? ((v->ph < 0x80000000u + (uint32_t)v->thr) ? 32767 : -32767) : w_saw(v->ph);
        int32_t x = a + mul15(b - a, v->mix);
        if ((v->sub++ & 7) == 0) svf_set(&v->f1, v->cut + (uint32_t)(((int64_t)e * v->amt2) >> 15), v->res);
        int32_t y = svf_run(&v->f1, x << FSH, 0) >> FSH;
        o[i] = sat(mul15(y, mul15(e, v->lvl)), v->drive);
    }
    if (v->ea.st == 0) v->on = 0;
}

/* the hihats and the crash: two square oscillators ring-modulated, noise, a resonant low pass
 * whose cutoff follows the pitch (P + Cut) and is swept by an oscillator (FMR, FMD) */
typedef struct { uint32_t P, INV, FINE, NOISE, CUT, RES, FMR, FMD, A, D; } metal_ids_t;
static const metal_ids_t MID[3] = {
    {P_CH_P, P_CH_INV, P_CH_FINE, P_CH_NOISE, P_CH_CUT, P_CH_RES, P_CH_FMR, P_CH_FMD, P_CH_A, P_CH_D},
    {P_OH_P, P_OH_INV, P_OH_FINE, P_OH_NOISE, P_OH_CUT, P_OH_RES, P_OH_FMR, P_OH_FMD, P_OH_A, P_OH_D},
    {P_CR_P0, P_CR_INV, P_CR_FINE, P_CR_NOISE, P_CR_CUT, P_CR_RES, P_CR_FMR, P_CR_FMD, P_CR_A, P_CR_D}};

static void trig_metal(voice_t *v, int32_t m, int w)
{
    const metal_ids_t *d = &MID[w];
    int32_t p = (w == 2 ? q8_of(mix100(P_CR_P0, P_CR_P1, m)) : q8_of(dsq_v100(d->P))) + tune_q8;
    v->inc = note_inc(p);
    v->inc2 = note_inc(p + q8_of(dsq_v100(d->INV)) + q8_of(dsq_v100(d->FINE)));
    v->cut = note_inc(p + q8_of(dsq_v100(d->CUT)));
    v->inc3 = note_inc(q8_of(dsq_v100(d->FMR)));
    v->amt2 = hz_inc(dsq_v100(d->FMD));
    v->res = q15_of(dsq_v100(d->RES));
    v->mix = q15_of(dsq_v100(d->NOISE));
    env_go(&v->ea, 1, dsq_v100(d->A), dsq_v100(d->D));
    if (w == 2) {
        v->am = q15_of(dsq_v100(P_CR_AM));
        v->mix2 = q15_of(dsq_v100(P_CR_ON));
        v->res2 = q15_of(dsq_v100(P_CR_RESN));
        svf_set(&v->f2, note_inc(q8_of(dsq_v100(P_CR_CUTN))), v->res2);
        env_go(&v->ex, 1, dsq_v100(P_CR_AA), dsq_v100(P_CR_DA));
        env_go(&v->ef, 1, dsq_v100(P_CR_AN), dsq_v100(P_CR_DN));
    }
}

static void run_metal(voice_t *v, int32_t *o, int n, int w)
{
    for (int i = 0; i < n; i++) {
        v->ph += v->inc;
        v->ph2 += v->inc2;
        v->ph3 += v->inc3;
        int32_t a = w_sq(v->ph), ring = (w_sq(v->ph2) > 0) ? a : -a;
        int32_t t = ring;
        if (w == 2) t = a + mul15(ring - a, mul15(v->am, env_run(&v->ex)));   /* AM: ring at the start */
        int32_t nz = noise(&v->nz);
        int32_t x = t + mul15(nz - t, v->mix);
        if ((v->sub++ & 7) == 0) {
            int64_t c = (int64_t)v->cut + (((int64_t)w_tri(v->ph3) * v->amt2) >> 15);
            svf_set(&v->f1, c < 2000 ? 2000u : (uint32_t)(c > INC_MAX ? INC_MAX : c), v->res);
        }
        int32_t y = svf_run(&v->f1, x << FSH, 0) >> FSH;
        y = mul15(y, env_run(&v->ea));
        if (w == 2) {
            int32_t hp;
            svf_run(&v->f2, nz << FSH, &hp);
            int32_t y2 = mul15(hp >> FSH, env_run(&v->ef));
            y = y + mul15(y2 - y, v->mix2);
        }
        o[i] = clamp32(mul15(y, v->lvl), -65534, 65534);
    }
    if (v->ea.st == 0 && (w != 2 || v->ef.st == 0)) v->on = 0;
}

static void trigger(uint32_t k, int32_t lvl, int32_t m)
{
    voice_t *v = &vo[k];
    v->lvl = lvl;
    switch (k) {
    case V_BD: trig_bd(v, m); break;
    case V_SD: trig_sd(v, m); break;
    case V_T1: trig_tom(v, m, 0); break;
    case V_T2: trig_tom(v, m, 1); break;
    case V_CH: trig_metal(v, m, 0); break;
    case V_OH: trig_metal(v, m, 1); break;
    default: trig_metal(v, m, 2); break;
    }
    v->sub = 0;
    v->on = 1;
    dsq_hits |= 1u << k;
}

static void run_voice(uint32_t k, int32_t *o, int n)
{
    voice_t *v = &vo[k];
    switch (k) {
    case V_BD: run_bd(v, o, n); break;
    case V_SD: run_sd(v, o, n); break;
    case V_T1: run_tom(v, o, n, 0); break;
    case V_T2: run_tom(v, o, n, 1); break;
    case V_CH: run_metal(v, o, n, 0); break;
    case V_OH: run_metal(v, o, n, 1); break;
    default: run_metal(v, o, n, 2); break;
    }
}

/* ---------------------------------------------------------------- the sequencer */

static volatile uint32_t play_req, bpm_req = 125;
static volatile uint32_t hit_req[NVOICE];
static volatile int32_t hit_lvl[NVOICE];
static uint32_t hit_ack[NVOICE], play_on, play_seen;
static uint32_t seq_pos, seq_fired, step_q8, c_q8;   /* c_q8: time into the current step, Q8 samples */

/* the MIDI clock: a queue (one writer, midi(); one reader, render), then the state render keeps */
static volatile uint8_t rt_q[32];
static volatile uint32_t rt_w;
static uint32_t rt_r, now, ext, ext_wait, ext_clk, last_clk, clk_q8;

void dsq_midi_rt(uint32_t st)
{
    uint32_t w = rt_w;
    if (w - rt_r >= 32u) return;               /* full: render has not run for 32 messages */
    rt_q[w & 31u] = (uint8_t)st;
    rt_w = w + 1u;
}

int dsq_ext(void) { return (int)ext; }
uint32_t dsq_ext_bpm(void) { return clk_q8 ? 28224000u / clk_q8 : 0; }   /* 44100 * 60 * 256 / 24 / clk */

void dsq_play(int on) { play_req = ((play_req + 2u) & ~1u) | (on ? 1u : 0u); }   /* always a new request */
int dsq_playing(void) { return (int)play_on; }
void dsq_tempo(uint32_t bpm) { bpm_req = (uint32_t)clamp32((int32_t)bpm, 40, 250); }
void dsq_hit(uint32_t v, uint32_t vel)
{
    if (v >= NVOICE) return;
    hit_lvl[v] = (int32_t)clamp32((int32_t)vel, 1, 127) * 258;
    hit_req[v]++;
}

void dsq_preset(const dsq_preset_t *p)
{
    uint8_t *d = (uint8_t *)&dsq_cur;
    const uint8_t *s = (const uint8_t *)p;
    for (uint32_t i = 0; i < sizeof(dsq_preset_t); i++) d[i] = s[i];
}

static int32_t cur_morph(void)
{
    return dsq_cur.p[P_S_MAN] ? dsq_v100(P_S_MRPH) : dsq_cur.morph[seq_pos & 31];
}

static void fire(uint32_t s)
{
    int32_t lvl = q15_of(dsq_v100(((dsq_cur.grid[ROW_ACC] >> s) & 1u) ? P_S_HI : P_S_LO));
    int32_t m = dsq_cur.p[P_S_MAN] ? dsq_v100(P_S_MRPH) : dsq_cur.morph[s];
    for (uint32_t k = 0; k < NVOICE; k++)
        if (((dsq_cur.grid[k] >> s) & 1u) && dsq_cur.p[P_S_ON_BD + k]) trigger(k, lvl, m);
    dsq_step = s;
    dsq_ticks++;
}

static uint32_t next_pos(uint32_t s)
{
    uint32_t st = (uint32_t)dsq_v100(P_S_ST) / 100, end = (uint32_t)dsq_v100(P_S_END) / 100;
    if (st >= end) return st;
    s++;
    return (s >= end || s < st) ? st : s;
}

static void rt_take(void)
{
    while (rt_r != rt_w) {
        uint32_t st = rt_q[rt_r & 31u];
        rt_r++;
        if (st == 0xF8u) {
            if (ext && last_clk) {
                uint32_t d = (now - last_clk) << 8;
                if (d > (5000u << 8)) d = 5000u << 8;       /* under 22 BPM: a pause, not a tempo */
                clk_q8 = clk_q8 ? clk_q8 + (uint32_t)(((int32_t)d - (int32_t)clk_q8) / 16) : d;
            }
            ext = 1;
            last_clk = now;
            if (!play_on) continue;
            if (ext_wait) { ext_wait = 0; ext_clk = 1; seq_pos = (uint32_t)dsq_v100(P_S_ST) / 100; c_q8 = 0; seq_fired = 0; }
            else if (++ext_clk >= 6u) { ext_clk = 0; seq_pos = next_pos(seq_pos); c_q8 = 0; seq_fired = 0; }
        } else if (st == 0xFAu) {                   /* start: from the start step, at the next clock */
            ext = 1; play_on = 1; ext_wait = 1; seq_fired = 1; last_clk = 0;
        } else if (st == 0xFBu) {                   /* continue: where it stopped */
            ext = 1; play_on = 1; seq_fired = 1;
        } else if (st == 0xFCu) {
            play_on = 0;
        }
    }
    if (ext && now - last_clk > 22050u) { ext = 0; ext_wait = 0; }   /* half a second without clocks */
    if (ext && clk_q8) step_q8 = clk_q8 * 6u;
}

/* the swing: odd steps late by Shfl beats (a beat is four steps) */
static uint32_t swing_q8(uint32_t s)
{
    if (!(s & 1u)) return 0;
    uint32_t w = (step_q8 >> 4) * (uint32_t)dsq_v100(P_S_SHFL) / 25u * 16u;  /* step * 4 * shfl/100 */
    uint32_t mx = step_q8 - step_q8 / 8u;
    return w > mx ? mx : w;
}

/* ---------------------------------------------------------------- the delay (half rate) */

#define DLY_N 65536u                   /* 22.05 kHz samples: 2.97 s */
static int16_t dly[DLY_N];
static uint32_t dly_w;
static int32_t dly_acc;

/* ---------------------------------------------------------------- render */

static int32_t vbuf[BLK], mixl[BLK], mixr[BLK], snd[BLK];
static int32_t dc_x[2], dc_y[2];   /* the output's DC blocker (3.5 Hz), y in Q23 */

/* the output stage: a gain (0..+24 dB), then a stereo-linked peak limiter that holds the result under LIM_T
 * (instant attack, ~90 ms release): drums have a high crest factor, so this is what makes the module loud */
static const uint16_t OUT_Q12[25] = {4096, 4596, 5157, 5786, 6492, 7284, 8173, 9170, 10289, 11544, 12953, 14533, 16306,
                                     18296, 20529, 23034, 25844, 28997, 32536, 36506, 40960, 45958, 51566, 57858, 64917};
#define LIM_T 31000
static volatile uint32_t eng_out_db = DSQ_OUT_DEF;
static int32_t lim_env;
uint32_t dsq_lim_q8;                  /* the limiter's gain reduction now, dB x 8 (rough, for the screen) */

void dsq_out_gain(uint32_t db) { eng_out_db = db > 24u ? 24u : db; }

static inline int32_t iabs32(int32_t x) { return x < 0 ? -x : x; }

static inline int32_t dc_block(int c, int32_t x)
{
    dc_y[c] = ((x - dc_x[c]) << 8) + (int32_t)(((int64_t)dc_y[c] * 32751) >> 15);
    dc_x[c] = x;
    return dc_y[c] >> 8;
}

void dsq_init(void)
{
    for (uint32_t k = 0; k < NVOICE; k++) { vo[k].on = 0; vo[k].nz = 0x9E3779B9u * (k + 1); }
    for (uint32_t i = 0; i < DLY_N; i++) dly[i] = 0;
    play_on = play_seen = 0;
    step_q8 = 169344000u / 125u;
}

static void voices(int off, int n, const int32_t *gl, const int32_t *gr, const int32_t *gf)
{
    for (uint32_t k = 0; k < NVOICE; k++) {
        if (!vo[k].on) continue;
        run_voice(k, vbuf, n);
        for (int i = 0; i < n; i++) {
            int32_t y = vbuf[i];
            mixl[off + i] += y * gl[k] >> 6;      /* Q15 x Q14 >> 6 = Q23 */
            mixr[off + i] += y * gr[k] >> 6;
            snd[off + i] += y * gf[k] >> 6;
        }
    }
}

void dsq_render(int32_t *out, uint32_t n)
{
    if (n > BLK) n = BLK;
    /* the block's constants */
    int32_t gl[NVOICE], gr[NVOICE], gf[NVOICE];
    for (uint32_t k = 0; k < NVOICE; k++) {
        int32_t l, r, g = db_q14(dsq_v100(P_LV_BD + k));
        pan_q15(dsq_v100(P_PAN_BD + k), &l, &r);
        gl[k] = mul15(g, l);
        gr[k] = mul15(g, r);
        gf[k] = db_q14(dsq_v100(P_FX_BD + k));
    }
    int32_t mstr = db_q14(dsq_v100(P_MSTR));
    tune_q8 = q8_of(dsq_v100(P_TUNE));
    step_q8 = 169344000u / bpm_req;              /* 44100 * 60 * 256 / 4 / bpm (the clock's, below, if it comes) */
    for (uint32_t i = 0; i < n; i++) mixl[i] = mixr[i] = snd[i] = 0;

    /* the main loop's requests */
    if (play_req != play_seen) {
        play_seen = play_req;
        play_on = play_req & 1u;
        ext_wait = 0;
        if (play_on) { seq_pos = (uint32_t)dsq_v100(P_S_ST) / 100; c_q8 = 0; seq_fired = 0; ext_clk = 0; }
    }
    for (uint32_t k = 0; k < NVOICE; k++)
        if (hit_req[k] != hit_ack[k]) { hit_ack[k] = hit_req[k]; trigger(k, hit_lvl[k], cur_morph()); }
    rt_take();
    now += n;

    /* voices, cut at the sequencer's events */
    uint32_t pos = 0;
    while (pos < n) {
        uint32_t len = n - pos;
        if (play_on && !(ext && (seq_fired || ext_wait))) {   /* on the clock, the next step is the clock's */
            uint32_t due = seq_fired ? step_q8 : swing_q8(seq_pos);
            uint32_t to = due > c_q8 ? (due - c_q8 + 255u) >> 8 : 0;
            if (to == 0) {
                if (!seq_fired) { fire(seq_pos); seq_fired = 1; }
                else { c_q8 -= step_q8; seq_pos = next_pos(seq_pos); seq_fired = 0; }
                continue;
            }
            if (to < len) len = to;
        }
        voices((int)pos, (int)len, gl, gr, gf);
        if (play_on && !ext_wait) c_q8 += len << 8;
        pos += len;
    }

    /* the delay: mono line at half rate, fed by the sends, panned */
    int32_t on = dsq_cur.p[P_D_ON];
    int32_t din = db_q14(dsq_v100(P_D_IN)), dfb = db_q14(dsq_v100(P_D_FB)), dout = db_q14(dsq_v100(P_D_OUT));
    int32_t eff = q15_of(dsq_v100(P_D_EFF)), pl, pr;
    pan_q15(dsq_v100(P_D_PAN), &pl, &pr);
    uint32_t d = (uint32_t)dsq_v100(P_D_STEPS) / 100u * (step_q8 >> 8);
    if (dsq_cur.p[P_D_43]) d = d / 4u * 3u;
    if (d > 2u * DLY_N - 8u) d = 2u * DLY_N - 8u;
    if (d < 8u) d = 8u;
    int32_t og = OUT_Q12[eng_out_db], gr_max = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t l = mixl[i] >> 8, r = mixr[i] >> 8;           /* Q23 -> Q15 */
        l = (int32_t)(((int64_t)l * mstr) >> 14);
        r = (int32_t)(((int64_t)r * mstr) >> 14);
        if (on) {
            int32_t x = (int32_t)(((int64_t)(snd[i] >> 8) * din) >> 14);
            uint32_t rp = dly_w - d, j = (rp >> 1) & (DLY_N - 1u);
            int32_t y = (rp & 1u) ? (dly[j] + dly[(j + 1u) & (DLY_N - 1u)]) >> 1 : dly[j];
            dly_acc += x + (int32_t)(((int64_t)y * dfb) >> 14);
            if (dly_w & 1u) { dly[(dly_w >> 1) & (DLY_N - 1u)] = (int16_t)clamp32(dly_acc >> 1, -32767, 32767); dly_acc = 0; }
            dly_w++;
            int32_t o = x + mul15(y - x, eff);
            o = (int32_t)(((int64_t)o * dout) >> 14);
            l += mul15(o, pl);
            r += mul15(o, pr);
        }
        l = (int32_t)(((int64_t)dc_block(0, l) * og) >> 12);
        r = (int32_t)(((int64_t)dc_block(1, r) * og) >> 12);
        int32_t pk = iabs32(l) > iabs32(r) ? iabs32(l) : iabs32(r);
        if (pk > lim_env) lim_env = pk;
        else lim_env -= (lim_env - pk) >> 12;
        if (lim_env > LIM_T) {
            int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);   /* Q15, 32-bit division */
            l = mul15(l, g);
            r = mul15(r, g);
            if (lim_env > gr_max) gr_max = lim_env;
        }
        out[2 * i] += clamp32(l, -32767, 32767);
        out[2 * i + 1] += clamp32(r, -32767, 32767);
    }
    /* reduction in dB x 8 ~ 8 * 20 log10(env / T): log2 by the top bit, 6.02 dB a bit (enough for a meter) */
    uint32_t q = 0;
    for (uint32_t e = (uint32_t)gr_max; e > (uint32_t)LIM_T; e >>= 1) q += 48u;
    dsq_lim_q8 = q;
}
