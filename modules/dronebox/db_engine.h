/* SPDX-License-Identifier: GPL-3.0-only */
/* DRONEBOX engine: three CD40106 square oscillators into a 74HC151 (after René Schmitz's "Dronebox"),
 * a 16-step VCA sequence, a state-variable filter, a tempo-synced ping-pong delay and a kick.
 * A port of the Dronebox artifact's dsp.js, sample for sample, in single-precision float.
 *
 * Threads: db_set(), db_reset() and db_snap() are called from the main loop, db_process() from the
 * audio interrupt. Parameters go through two buffers: the main loop never writes the one the
 * interrupt reads. */
#ifndef DB_ENGINE_H
#define DB_ENGINE_H
#include <stdint.h>

#define DB_SR 44100
#define DB_BEAT 2646000u      /* 60 x 44100: one beat, in steps of 1 BPM per frame */
#define DB_DL 50000             /* delay frames: 6/16 at 80 BPM is 49613; int16 x 2 = 200 KB */

enum { DB_F_OFF = 0, DB_F_LP = 1, DB_F_BP = 2 };

/* the modulation matrix: 8 slots, each a source, a destination, an amount (-1..1) and a VIA (a second source that
   scales the amount: 0..1, bipolar sources taken as (v + 1) / 2) */
#define DB_SLOTS 8
enum { DB_S_OFF, DB_S_LFO1, DB_S_LFO2, DB_S_ALEA, DB_S_CHAOS, DB_S_MUX, DB_S_SEQ, DB_S_KICK, DB_S_MAREE, DB_NSRC };
enum { DB_D_OSC1, DB_D_OSC2, DB_D_OSC3, DB_D_WIDTH, DB_D_BITS, DB_D_MUX, DB_D_CUT, DB_D_RES, DB_D_DTIME, DB_D_FB,
       DB_D_PAN, DB_D_KTONE, DB_D_LRATE1, DB_D_LRATE2, DB_NDST };
#define DB_NDIV 14              /* the synced oscillators' divisions (DB_DIV_P / DB_DIV_Q) */
extern const uint8_t DB_DIV_P[DB_NDIV], DB_DIV_Q[DB_NDIV];

typedef struct {
    float f[3];                 /* free-running frequency, Hz (used when mult_q is 0) */
    uint8_t mult_p[3], mult_q[3];   /* synced: the oscillator runs at p/q per beat; q 0 = free */
    uint8_t bits[8];            /* D0..D7 of the 74HC151 */
    float g[4];                 /* levels: osc 1..3, mux */
    float master;
    int32_t bpm;                /* whole BPM, 80..170: the clock counts exactly in 1/(60 x 44100) beats */
    uint8_t vca_on, fmode, kick_on, drift;
    uint8_t step_on[16], step_acc[16];
    float dec;                  /* 0..1 */
    float cut, res, env_amt, sweep;     /* 0..1 */
    int32_t sweep_bars;         /* 1..32 */
    int32_t dtime;              /* delay time in 16ths: 2, 3, 4, 6 */
    float fb, dmix;             /* feedback (already x 0.8), level */
    float kick_lvl;
    float kick_f0;              /* Hz, the body's pitch at the end of the sweep (45: the original) */
    float kick_dec;             /* s, the amplitude's decay (0.2: the original) */
    float kick_punch;           /* 0..1: a faster second sweep, a hold, drive and a click (0: the original kick) */
    float duck;                 /* 0..1: how much the kick pushes the drone down (sidechain "pump") */
    /* modulation */
    uint8_t div_idx[3];         /* a synced oscillator's division, for its pitch modulation (in steps of the table) */
    uint8_t m_src[DB_SLOTS], m_dst[DB_SLOTS], m_via[DB_SLOTS];
    float m_amt[DB_SLOTS];      /* -1..1 */
    float lfo_hz[2];            /* a free LFO's rate */
    float lfo_beats[2];         /* > 0: synced, one cycle in this many beats */
    float lfo_shape[2];         /* 0..1: sine, triangle, saw, square, sample & hold, morphed */
    float alea_hz;              /* ALEA: new random targets a second, glided */
    float chaos_r;              /* CHAOS: the logistic map's r, 3.4 (cycles) .. 4.0 (chaos), stepped every 16th */
    int32_t tide_bars;          /* MAREE: one cycle in this many bars */
    float gain;                 /* linear */
} db_params_t;

typedef struct {
    /* parameters: two buffers, the interrupt reads p[cur] */
    db_params_t pb[2];
    volatile uint32_t cur, req_reset, req_snap, seen_reset, seen_snap;
    db_params_t p;              /* the interrupt's own copy */
    /* oscillators */
    uint32_t ph[3];             /* free: of 2^32; synced: of q x DB_BEAT */
    uint8_t s[3];
    float f[3], dr[3];
    float g[4], m;
    float prev, hx, hy;
    uint32_t cnt, rnd;
    /* clock: whole beats (and modulo 60, where every p/q comes round) and the fraction, of DB_BEAT */
    uint32_t bi, bi60, bf, first;
    int32_t step;
    /* sequence */
    float env, env_pk, vca;
    uint8_t atk;
    /* filter */
    float cut_s, ic1, ic2, gg, kk;
    /* delay */
    float fb_s, dmix_s, dts, lp_l, lp_r;
    uint32_t w;
    int16_t buf_l[DB_DL], buf_r[DB_DL];
    /* kick */
    uint32_t kt, kph;
    float ka, kp, kp2, kc, kd, gd, khx, khy, klast, koff, kdcx, kdcy;
    /* modulation: the sources' state, the destinations' (smoothed), what they make of the parameters */
    float lph[2], lsh[2], aph, aa, ab, cx;
    uint32_t stepped;
    float src[DB_NSRC], dm[DB_NDST];
    uint8_t bits_e[8], mp_e[3], mq_e[3];
    float g3add, pan_l, pan_r, fmul[3], duty_sync, k_f0m, res_e, cut_add, dts_mul, fb_add;
    uint32_t fall_free;
    volatile float src_now[DB_NSRC], dst_now[DB_NDST];
    float gain_s;
    /* for the screen: time on each mux address, the step playing, a scope */
    volatile uint32_t hist[8];
    volatile int32_t step_now;
    volatile uint32_t scope_w;
    int8_t scope[256];
    uint32_t scope_div;
} db_t;

void db_init(db_t *d, uint32_t seed);
void db_set(db_t *d, const db_params_t *p);     /* main loop */
void db_reset(db_t *d);                          /* main loop: the clock to beat 0 */
void db_snap(db_t *d);                           /* main loop: jump to the targets, no glide */
void db_process(db_t *d, float *l, float *r, uint32_t n);   /* audio */
float db_lfo_shape(float ph, float shape, float held);     /* -1..1: an LFO's shape at phase ph (0..1) */

#endif
