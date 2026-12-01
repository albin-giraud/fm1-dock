/* SPDX-License-Identifier: GPL-3.0-only */
/* DRONEBOX engine (db_engine.h). The comments name dsp.js's parts so the two can be read side by side. */
#include "db_engine.h"
#include "db_math.h"

#define SRF ((float)DB_SR)
#define DQ 8192.0f                              /* the delay's int16 scale: +-4.0 fits */
#define KMAX ((uint32_t)(DB_SR * 2))           /* kick: 2 s at most (it stops sooner, when it has faded) */
#define KATK 66u                                /* 1.5 ms */

const uint8_t DB_DIV_P[DB_NDIV] = {1, 1, 2, 4, 1, 4, 3, 2, 3, 4, 6, 8, 12, 16};
const uint8_t DB_DIV_Q[DB_NDIV] = {4, 2, 3, 5, 1, 3, 2, 1, 1, 1, 1, 1, 1, 1};

static float sm, dsm, dlp, hp_a, k_dc_hp, k_dp2, k_dc, k_dd, k_off, k_hp, a_duck, a_coef;

static uint32_t rnd_next(db_t *d)
{
    uint32_t x = d->rnd;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return d->rnd = x;
}
static float rnd01(db_t *d) { return (float)(rnd_next(d) >> 8) * (1.0f / 16777216.0f); }

static void zero(void *p, uint32_t n)
{
    uint8_t *b = (uint8_t *)p;
    while (n--) *b++ = 0;
}

void db_init(db_t *d, uint32_t seed)
{
    uint32_t k;
    zero(d, sizeof *d);
    d->rnd = seed ? seed : 0x9E3779B9u;
    for (k = 0; k < 3; k++) d->ph[k] = (uint32_t)(rnd01(d) * 4294967040.0f);
    d->f[0] = 55.0f; d->f[1] = 82.0f; d->f[2] = 110.0f;
    for (k = 0; k < 3; k++) d->g[k] = 0.3f;
    d->g[3] = 0.5f; d->m = 0.7f;
    d->first = 1; d->step = -1; d->step_now = -1;
    d->env = 1.0f; d->env_pk = 1.0f; d->vca = 1.0f;
    d->cut_s = 0.6f; d->gg = 0.0f; d->kk = 2.0f;
    d->kt = 0xFFFFFFFFu; d->gain_s = 1.0f; d->gd = 1.0f;
    d->cx = 0.5123f;                            /* (ALEA draws its first target at its first step: the drift keeps its numbers) */
    d->pan_l = d->pan_r = 1.0f; d->dts_mul = 1.0f;
    for (k = 0; k < 3; k++) d->fmul[k] = 1.0f;
    d->p.lfo_hz[0] = d->p.lfo_hz[1] = 1.0f; d->p.alea_hz = 1.0f; d->p.chaos_r = 3.7f; d->p.tide_bars = 32;
    d->p.f[0] = 55.0f; d->p.f[1] = 82.0f; d->p.f[2] = 110.0f;
    for (k = 0; k < 3; k++) d->p.g[k] = 0.3f;
    d->p.g[3] = 0.5f; d->p.master = 0.7f; d->p.bpm = 128; d->p.dtime = 3; d->p.sweep_bars = 8;
    d->p.dec = 0.35f; d->p.cut = 0.6f; d->p.res = 0.3f; d->p.env_amt = 0.4f; d->p.kick_lvl = 0.8f; d->p.gain = 1.0f;
    d->p.kick_f0 = 45.0f; d->p.kick_dec = 0.2f;
    for (k = 0; k < 16; k++) d->p.step_on[k] = 1;
    d->pb[0] = d->pb[1] = d->p;
    sm = -db_expm1f(-1.0f / (0.025f * SRF));
    dsm = -db_expm1f(-1.0f / (0.08f * SRF));
    dlp = -db_expm1f(-DB_2PI * 3500.0f / SRF);
    hp_a = db_expf(-DB_2PI * 25.0f / SRF);
    k_dc_hp = db_expf(-DB_2PI * 15.0f / SRF);  /* the kick's DC blocker (the drive's asymmetry) */
    k_dp2 = db_expf(-1.0f / (0.0025f * SRF));   /* the punch's fast sweep: 2.5 ms */
    k_dc = db_expf(-1.0f / (0.004f * SRF));     /* the click: 4 ms */
    k_dd = db_expf(-1.0f / (0.12f * SRF));      /* the pump's release: 120 ms */
    k_off = db_expf(-1.0f / (0.002f * SRF));    /* a retrigger's step, faded out in 2 ms */
    k_hp = db_expf(-DB_2PI * 1200.0f / SRF);    /* the click's high-pass */
    a_duck = -db_expm1f(-1.0f / (0.002f * SRF));
    a_coef = -db_expm1f(-1.0f / (0.0007f * SRF));
}

void db_set(db_t *d, const db_params_t *p)
{
    uint32_t nxt = d->cur ^ 1u;                 /* the buffer the interrupt is not reading */
    d->pb[nxt] = *p;
    d->cur = nxt;                               /* one word: atomic */
}
void db_reset(db_t *d) { d->req_reset++; }
void db_snap(db_t *d) { d->req_snap++; }

static float g3(const db_t *d)                  /* the mux's level, with its modulation */
{
    float g = d->g[3] + d->g3add;
    return g < 0.0f ? 0.0f : g > 1.5f ? 1.5f : g;
}

static float level(const db_t *d, const uint8_t *s)
{
    uint32_t idx = (uint32_t)s[0] | (uint32_t)s[1] << 1 | (uint32_t)s[2] << 2;
    return d->g[0] * s[0] + d->g[1] * s[1] + d->g[2] * s[2] + g3(d) * d->bits_e[idx];
}

static float softclip(float x)
{
    float a = db_absf(x);
    if (a <= 0.6f) return x;
    a = 0.6f + 0.4f * db_tanhf((a - 0.6f) * 2.5f);
    return x < 0.0f ? -a : a;
}

static int16_t q16(float x)
{
    x *= DQ;
    if (x > 32767.0f) x = 32767.0f;
    if (x < -32767.0f) x = -32767.0f;
    return (int16_t)x;
}

static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

float db_lfo_shape(float ph, float sh, float held)      /* 0 sine .. 0.25 triangle .. 0.5 saw .. 0.75 square .. 1 S&H */
{
    float pos = clampf(sh, 0.0f, 1.0f) * 4.0f, fr, a, b;
    int32_t seg = (int32_t)pos;
    float w[5];
    if (seg > 3) seg = 3;
    fr = pos - (float)seg;
    w[0] = db_sinf(DB_2PI * ph);
    w[1] = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    w[2] = 2.0f * ph - 1.0f;
    w[3] = ph < 0.5f ? 1.0f : -1.0f;
    w[4] = held;
    a = w[seg]; b = w[seg + 1];
    return a + (b - a) * fr;
}

#define MOD_EVERY 32u                           /* the matrix runs every 32 frames: 1.4 kHz */

/* the sources, the matrix, and what the destinations make of the parameters (every MOD_EVERY frames) */
static void modulate(db_t *d, const db_params_t *p, float bff)
{
    const float dt = (float)MOD_EVERY / SRF;
    float tgt[DB_NDST], v;
    uint32_t k, sl, any = 0;

    /* LFO 1, 2: free, or locked to the beat (their rate's modulation then doubles or halves them) */
    for (k = 0; k < 2; k++) {
        float ph0 = d->lph[k], ph;
        if (p->lfo_beats[k] > 0.0f) {
            float mul = db_exp2f(db_floorf(d->dm[DB_D_LRATE1 + k] * 2.0f + 0.5f));
            float cyc = ((float)(d->bi % 768u) + bff) * mul / p->lfo_beats[k];
            ph = cyc - db_floorf(cyc);
        } else {
            float hz = clampf(p->lfo_hz[k] * db_exp2f(d->dm[DB_D_LRATE1 + k] * 3.0f), 0.005f, 40.0f);
            ph = ph0 + hz * dt;
            ph -= db_floorf(ph);
        }
        if (ph < ph0) d->lsh[k] = rnd01(d) * 2.0f - 1.0f;    /* a new cycle: a new held value */
        d->lph[k] = ph;
        d->src[DB_S_LFO1 + k] = db_lfo_shape(ph, p->lfo_shape[k], d->lsh[k]);
    }
    /* ALEA: a random walk, glided from one target to the next */
    d->aph += p->alea_hz * dt;
    if (d->aph >= 1.0f) { d->aph -= db_floorf(d->aph); d->aa = d->ab; d->ab = rnd01(d) * 2.0f - 1.0f; }
    d->src[DB_S_ALEA] = d->aa + (d->ab - d->aa) * (0.5f - 0.5f * db_cosf(DB_PI * d->aph));
    /* CHAOS: x = r x (1 - x), once a 16th */
    if (d->stepped) {
        d->stepped = 0;
        d->cx = clampf(p->chaos_r, 3.0f, 4.0f) * d->cx * (1.0f - d->cx);
        if (d->cx < 1e-4f || d->cx > 0.9999f) d->cx = 0.5123f;     /* off the attractor: start again */
    }
    d->src[DB_S_CHAOS] = d->cx * 2.0f - 1.0f;
    /* MUX: the 74HC151's address, as it is now */
    d->src[DB_S_MUX] = (float)((uint32_t)d->s[0] | (uint32_t)d->s[1] << 1 | (uint32_t)d->s[2] << 2) * (2.0f / 7.0f) - 1.0f;
    d->src[DB_S_SEQ] = d->env;
    d->src[DB_S_KICK] = d->kt < KMAX && d->ka > 1e-4f ? d->ka : 0.0f;
    {   /* MAREE: a sine over many bars */
        uint32_t per = 4u * (uint32_t)(p->tide_bars < 1 ? 1 : p->tide_bars);
        d->src[DB_S_MAREE] = db_sinf(DB_2PI * ((float)(d->bi % per) + bff) / (float)per);
    }
    d->src[DB_S_OFF] = 0.0f;

    for (k = 0; k < DB_NDST; k++) tgt[k] = 0.0f;
    for (sl = 0; sl < DB_SLOTS; sl++) {
        uint32_t s = p->m_src[sl], ds = p->m_dst[sl], via = p->m_via[sl];
        if (!s || s >= DB_NSRC || ds >= DB_NDST || p->m_amt[sl] == 0.0f) continue;
        v = d->src[s] * p->m_amt[sl];
        if (via && via < DB_NSRC) {
            float w = d->src[via];
            if (via != DB_S_SEQ && via != DB_S_KICK) w = (w + 1.0f) * 0.5f;    /* bipolar to 0..1 */
            v *= w;
        }
        tgt[ds] += v;
        any = 1;
    }
    for (k = 0; k < DB_NDST; k++) {             /* ~2 ms glide: no zipper, steps stay steps */
        d->dm[k] += (tgt[k] - d->dm[k]) * 0.3f;
        if (!any && d->dm[k] > -1e-6f && d->dm[k] < 1e-6f) d->dm[k] = 0.0f;
    }

    /* what they make of the parameters (no modulation: exactly the parameters) */
    for (k = 0; k < 3; k++) {
        float m = d->dm[DB_D_OSC1 + k];
        d->fmul[k] = m != 0.0f ? db_exp2f(m * 2.0f) : 1.0f;         /* free: +-2 octaves */
        if (p->mult_q[k] && m != 0.0f) {                           /* synced: +-6 divisions */
            int32_t i = (int32_t)p->div_idx[k] + (int32_t)db_floorf(m * 6.0f + 0.5f);
            i = i < 0 ? 0 : i > DB_NDIV - 1 ? DB_NDIV - 1 : i;
            d->mp_e[k] = DB_DIV_P[i]; d->mq_e[k] = DB_DIV_Q[i];
        } else { d->mp_e[k] = p->mult_p[k]; d->mq_e[k] = p->mult_q[k]; }
    }
    v = d->dm[DB_D_WIDTH];
    d->fall_free = v != 0.0f ? (uint32_t)(clampf(0.48f + 0.45f * v, 0.03f, 0.97f) * 4294967040.0f) : 2061584302u;
    d->duty_sync = v != 0.0f ? clampf(0.5f + 0.45f * v, 0.03f, 0.97f) : 0.5f;
    {   /* BITS: D0..D7 turned round */
        int32_t rot = (int32_t)db_floorf(d->dm[DB_D_BITS] * 8.0f + 0.5f) & 7;
        for (k = 0; k < 8; k++) d->bits_e[k] = p->bits[(k + (uint32_t)rot) & 7u];
    }
    d->g3add = d->dm[DB_D_MUX];
    d->cut_add = d->dm[DB_D_CUT] * 4.0f;                           /* +-4 octaves */
    d->res_e = clampf(p->res + d->dm[DB_D_RES] * 0.6f, 0.0f, 1.0f);
    d->dts_mul = d->dm[DB_D_DTIME] != 0.0f ? db_exp2f(d->dm[DB_D_DTIME] * 0.5f) : 1.0f;   /* +-half an octave */
    d->fb_add = d->dm[DB_D_FB] * 0.5f;
    v = clampf(d->dm[DB_D_PAN], -1.0f, 1.0f);
    d->pan_l = v > 0.0f ? 1.0f - v : 1.0f;
    d->pan_r = v < 0.0f ? 1.0f + v : 1.0f;
    d->k_f0m = d->dm[DB_D_KTONE] != 0.0f ? db_exp2f(d->dm[DB_D_KTONE]) : 1.0f;    /* +-1 octave */
}

void db_process(db_t *d, float *outl, float *outr, uint32_t n)
{
    db_params_t *p = &d->p;
    uint32_t i, k, inc;
    float d_coef, k_da, k_pu, k_f0, k_drv, k_drvn, k_bias, k_bias0, k_dp;
    uint32_t k_hold;

    /* the main loop's latest parameters, then its requests (dsp.js set(): reset before snap) */
    *p = d->pb[d->cur];
    if (d->req_reset != d->seen_reset) {
        d->seen_reset = d->req_reset;
        d->bi = 0; d->bi60 = 0; d->bf = 0; d->first = 1; d->step = -1;
        for (k = 0; k < 3; k++)
            if (p->mult_q[k]) { d->ph[k] = 0; d->s[k] = 1; }
        d->env = 0.0f; d->atk = 0; d->kt = 0xFFFFFFFFu;
    }
    if (d->req_snap != d->seen_snap) {
        d->seen_snap = d->req_snap;
        for (k = 0; k < 3; k++) d->f[k] = p->f[k];
        for (k = 0; k < 4; k++) d->g[k] = p->g[k];
        d->m = p->master; d->cut_s = p->cut; d->gain_s = p->gain; d->fb_s = p->fb; d->dmix_s = p->dmix;
        d->dts = (float)p->dtime * 60.0f / (float)p->bpm / 4.0f * SRF;
    }

    d_coef = db_expf(-1.0f / ((0.008f * db_exp2f(p->dec * 7.0f)) * SRF));
    inc = p->bpm < 20 ? 20u : p->bpm > 300 ? 300u : (uint32_t)p->bpm;   /* of DB_BEAT per frame */
    {   /* the kick's, from its parameters */
        float dec = p->kick_dec < 0.02f ? 0.02f : p->kick_dec, pu = p->kick_punch < 0.0f ? 0.0f : p->kick_punch > 1.0f ? 1.0f : p->kick_punch;
        float f0 = p->kick_f0 < 20.0f ? 20.0f : p->kick_f0 > 200.0f ? 200.0f : p->kick_f0;
        k_da = 1.0f + db_expm1f(-1.0f / (dec * SRF));
        k_pu = pu;
        k_f0 = f0;
        k_hold = (uint32_t)(pu * 0.025f * SRF);           /* up to 25 ms at full level: more body */
        k_drv = 1.0f + 2.5f * pu;
        k_bias = 0.3f * pu;                               /* asymmetry: the 2nd harmonic, around 100 Hz */
        k_bias0 = db_tanhf(k_drv * k_bias);
        {   /* the larger of the two sides to 1: -1 goes further from the bias than +1 */
            float pos = db_tanhf(k_drv * (1.0f + k_bias)) - k_bias0, neg = db_tanhf(k_drv * (1.0f - k_bias)) + k_bias0;
            k_drvn = pu > 0.0f ? 1.0f / (pos > neg ? pos : neg) : 1.0f;
        }
        k_dp = db_expf(-1.0f / ((0.016f + 0.016f * pu) * SRF));   /* the sweep: 16 ms (the original), slower with PUNCH */
    }

    for (i = 0; i < n; i++) {
        float ev_fr[6], cur, raw, hy, tot, x, cp = 0.0f, cc = 0.0f;
        uint8_t ev_k[6], ev_v[6];
        uint32_t nev = 0, bf0 = d->bf, carry;
        float bff;

        if ((d->cnt++ & 255u) == 0u && p->drift)
            for (k = 0; k < 3; k++) {
                d->dr[k] += (rnd01(d) - 0.5f) * 0.0012f;
                d->dr[k] *= 0.995f;
            }
        for (k = 0; k < 3; k++) d->f[k] += (p->f[k] * (1.0f + d->dr[k]) - d->f[k]) * sm;
        for (k = 0; k < 4; k++) d->g[k] += (p->g[k] - d->g[k]) * sm;
        d->m += (p->master - d->m) * sm;

        /* horloge */
        d->bf = bf0 + inc;
        carry = d->bf >= DB_BEAT;
        if (carry) { d->bf -= DB_BEAT; d->bi++; if (++d->bi60 == 60u) d->bi60 = 0; }
        if (carry || d->bf / (DB_BEAT / 4u) != bf0 / (DB_BEAT / 4u) || d->step < 0) {
            int32_t si = (int32_t)(((d->bi & 3u) << 2) | (d->bf / (DB_BEAT / 4u)));
            d->step = si;
            d->stepped = 1;
            if (p->step_on[si]) { d->env_pk = p->step_acc[si] ? 1.0f : 0.62f; d->atk = 1; }
        }
        if ((carry || d->first) && p->kick_on) d->kt = 0;
        d->first = 0;
        bff = (float)d->bf * (1.0f / (float)DB_BEAT);
        if ((i & (MOD_EVERY - 1u)) == 0u) modulate(d, p, bff);

        /* oscillateurs (audio libre ou calés sur le tempo), in integer phase: no drift from float sums */
        for (k = 0; k < 3; k++) {
            uint32_t q = d->mq_e[k], ph0 = d->ph[k], ph1, dph, cyc, fall;
            if (q) {                            /* p/q cycles a beat: of q x DB_BEAT, from the clock itself */
                cyc = q * DB_BEAT;
                ph1 = ((d->bi60 * DB_BEAT + d->bf) * d->mp_e[k]) % cyc;
                dph = ph1 >= ph0 ? ph1 - ph0 : ph1 + cyc - ph0;
                fall = d->duty_sync == 0.5f ? cyc / 2u : (uint32_t)((float)cyc * d->duty_sync);
                if (ph0 >= cyc || dph == 0u || dph > cyc / 20u * 9u) {     /* du <= 0 or > 0.45: resync */
                    d->ph[k] = ph1; d->s[k] = ph1 < fall ? 1 : 0;
                    continue;
                }
                d->ph[k] = ph1;
                if (ph0 < fall && (ph1 >= fall || ph1 < ph0)) { ev_fr[nev] = (float)(fall - ph0) / (float)dph; ev_k[nev] = (uint8_t)k; ev_v[nev++] = 0; }
                if (ph1 < ph0) { ev_fr[nev] = (float)(cyc - ph0) / (float)dph; ev_k[nev] = (uint8_t)k; ev_v[nev++] = 1; }
            } else {                            /* free: of 2^32 */
                float fi = d->f[k] * d->fmul[k] * (4294967296.0f / SRF);
                if (fi <= 0.0f || fi > 1932735283.0f) {   /* du <= 0 or > 0.45 */
                    d->ph[k] = ph0 + (fi > 0.0f ? (uint32_t)fi : 0u);
                    d->s[k] = d->ph[k] < d->fall_free ? 1 : 0;
                    continue;
                }
                dph = (uint32_t)fi;
                ph1 = ph0 + dph;
                d->ph[k] = ph1;
                fall = d->fall_free;            /* duty 0.48, or its modulation */
                if (ph0 < fall && (ph1 >= fall || ph1 < ph0)) { ev_fr[nev] = (float)(fall - ph0) / (float)dph; ev_k[nev] = (uint8_t)k; ev_v[nev++] = 0; }
                if (ph1 < ph0) { ev_fr[nev] = (float)(0u - ph0) / (float)dph; ev_k[nev] = (uint8_t)k; ev_v[nev++] = 1; }
            }
        }
        if (nev) {
            uint32_t a, b;
            for (a = 1; a < nev; a++)           /* in time order */
                for (b = a; b > 0 && ev_fr[b - 1] > ev_fr[b]; b--) {
                    float tf = ev_fr[b]; uint8_t tk = ev_k[b], tv = ev_v[b];
                    ev_fr[b] = ev_fr[b - 1]; ev_k[b] = ev_k[b - 1]; ev_v[b] = ev_v[b - 1];
                    ev_fr[b - 1] = tf; ev_k[b - 1] = tk; ev_v[b - 1] = tv;
                }
            for (a = 0; a < nev; a++) {         /* each step band-limited (polyBLEP-like, as dsp.js) */
                float before, dl, fr = ev_fr[a];
                if (d->s[ev_k[a]] == ev_v[a]) continue;
                before = level(d, d->s);
                d->s[ev_k[a]] = ev_v[a];
                dl = level(d, d->s) - before;
                if (dl != 0.0f) { cp += dl * (1.0f - fr) * (1.0f - fr) * 0.5f; cc -= dl * fr * fr * 0.5f; }
            }
        }
        cur = level(d, d->s) + cc;
        raw = d->prev + cp;
        d->prev = cur;
        d->hist[(uint32_t)d->s[0] | (uint32_t)d->s[1] << 1 | (uint32_t)d->s[2] << 2]++;
        hy = hp_a * (d->hy + raw - d->hx);
        d->hx = raw; d->hy = hy;
        tot = d->g[0] + d->g[1] + d->g[2] + g3(d);
        x = hy * 0.6f / (tot > 0.25f ? tot : 0.25f);    /* niveau compensé selon les sources ouvertes */

        /* enveloppe de la séquence */
        if (d->atk) { d->env += (d->env_pk - d->env) * a_coef; if (d->env >= d->env_pk * 0.97f) d->atk = 0; }
        else d->env *= d_coef;
        d->vca += ((p->vca_on ? d->env : 1.0f) - d->vca) * 0.02f;

        /* filtre (SVF à trapèzes) */
        d->cut_s += (p->cut - d->cut_s) * sm;
        if (p->fmode != DB_F_OFF) {
            float v1, v2;
            if ((i & 15u) == 0u) {              /* coefficients tous les 16 échantillons */
                float lfo = 0.0f, fc;
                if (p->sweep > 0.0f) {
                    uint32_t per = 4u * (uint32_t)p->sweep_bars;
                    lfo = db_sinf(DB_2PI * ((float)(d->bi % per) + bff) / (float)per) * p->sweep * 2.0f;
                }
                fc = 40.0f * db_exp2f(d->cut_s * 9.0f + p->env_amt * (p->vca_on ? d->env : 0.0f) * 4.0f + lfo + d->cut_add);
                if (fc > SRF * 0.45f) fc = SRF * 0.45f;
                d->gg = db_tanf(DB_PI * fc / SRF);
                d->kk = 2.0f - 1.9f * d->res_e;
            }
            v1 = (d->ic1 + d->gg * (x - d->ic2)) / (1.0f + d->gg * (d->gg + d->kk));
            v2 = d->ic2 + d->gg * v1;
            d->ic1 = 2.0f * v1 - d->ic1;
            d->ic2 = 2.0f * v2 - d->ic2;
            x = p->fmode == DB_F_BP ? v1 * d->kk * 1.6f : v2 * (1.0f - d->res_e * 0.45f);
        }
        d->gain_s += (p->gain - d->gain_s) * sm;
        x *= d->vca * d->gain_s;

        /* delay ping-pong calé sur le tempo */
        {
            float rp, fr, rl, rr, ol, orr, dts, fb;
            uint32_t i0, i1;
            d->fb_s += (p->fb - d->fb_s) * sm;
            d->dmix_s += (p->dmix - d->dmix_s) * sm;
            d->dts += ((float)p->dtime * 60.0f / (float)p->bpm / 4.0f * SRF - d->dts) * dsm;
            if (d->dts > (float)(DB_DL - 2)) d->dts = (float)(DB_DL - 2);
            dts = clampf(d->dts * d->dts_mul, 1.0f, (float)(DB_DL - 2));
            fb = clampf(d->fb_s + d->fb_add, 0.0f, 0.95f);
            rp = (float)d->w - dts;
            if (rp < 0.0f) rp += (float)DB_DL;
            i0 = (uint32_t)rp;
            fr = rp - (float)i0;
            if (i0 >= DB_DL) i0 -= DB_DL;
            i1 = i0 + 1u == DB_DL ? 0u : i0 + 1u;
            rl = ((float)d->buf_l[i0] + ((float)d->buf_l[i1] - (float)d->buf_l[i0]) * fr) * (1.0f / DQ);
            rr = ((float)d->buf_r[i0] + ((float)d->buf_r[i1] - (float)d->buf_r[i0]) * fr) * (1.0f / DQ);
            d->lp_l += (rl - d->lp_l) * dlp;
            d->lp_r += (rr - d->lp_r) * dlp;
            d->buf_l[d->w] = q16(x + fb * d->lp_r);
            d->buf_r[d->w] = q16(fb * d->lp_l);
            if (++d->w == DB_DL) d->w = 0;
            ol = x * d->pan_l + d->dmix_s * rl;
            orr = x * d->pan_r + d->dmix_s * rr;

            /* the pump: the drone ducks under the kick (duck 0: untouched) */
            if (p->duck > 0.0f || d->gd != 1.0f) {
                d->kd *= k_dd;
                d->gd += ((1.0f - p->duck * d->kd) - d->gd) * a_duck;
                if (p->duck <= 0.0f && d->gd > 0.9999f) d->gd = 1.0f;
                ol *= d->gd; orr *= d->gd;
            }

            /* kick: a sine swept down to f0 (the original: 45 + 230 Hz, 16 ms), and with PUNCH a faster second
               sweep, a hold at full level, drive (odd harmonics, heard where 45 Hz is not) and a click of noise */
            if (d->kt < KMAX && (d->kt < KATK || d->ka > 1e-4f)) {
                float fq, s, kv;
                if (d->kt == 0) {
                    d->ka = 1.0f; d->kp = 1.0f; d->kp2 = 1.0f; d->kc = 1.0f; d->kd = 1.0f;
                    if (k_pu > 0.0f) d->kph = 0;        /* every hit alike */
                    d->koff += d->klast;                /* the last hit's value, faded out: no step */
                }
                fq = (k_f0 + 5.1111f * k_f0 * d->kp + k_pu * 12.0f * k_f0 * d->kp2) * d->k_f0m;
                d->kph += (uint32_t)(fq * (4294967296.0f / SRF));
                if (d->kt >= k_hold) d->ka *= k_da;
                d->kp *= k_dp; d->kp2 *= k_dp2;
                s = db_sinf(DB_2PI * (float)(d->kph >> 8) * (1.0f / 16777216.0f));
                if (k_pu > 0.0f) s = (db_tanhf(k_drv * (s + k_bias)) - k_bias0) * k_drvn;
                kv = s * d->ka * (d->kt < KATK ? (float)d->kt / (float)KATK : 1.0f);
                if (k_pu > 0.0f && d->kc > 1e-3f) {     /* the click: high-passed noise, 4 ms */
                    float nz = rnd01(d) - 0.5f;
                    d->khy = k_hp * (d->khy + nz - d->khx);
                    d->khx = nz;
                    kv += d->khy * d->kc * k_pu * 1.8f;
                    d->kc *= k_dc;
                }
                kv *= p->kick_lvl * 0.55f;
                if (k_pu > 0.0f) {                      /* DC out (the asymmetry's) */
                    float y = k_dc_hp * (d->kdcy + kv - d->kdcx);
                    d->kdcx = kv; d->kdcy = y; kv = y;
                }
                d->klast = kv;
                kv += d->koff;
                d->koff *= k_off;
                ol += kv; orr += kv;
                d->kt++;
            } else if (d->klast != 0.0f || d->koff != 0.0f) {
                d->klast = 0.0f; d->koff = 0.0f;
            }
            ol = softclip(ol * d->m);
            orr = softclip(orr * d->m);
            outl[i] = ol;
            if (outr) outr[i] = orr;
            if (++d->scope_div >= 12u) {        /* the scope: one frame in twelve (160 points: 44 ms) */
                d->scope_div = 0;
                d->scope[d->scope_w & 255u] = (int8_t)(ol > 1.0f ? 127 : ol < -1.0f ? -127 : (int32_t)(ol * 127.0f));
                d->scope_w++;
            }
        }
    }
    d->step_now = d->step;
    for (k = 0; k < DB_NSRC; k++) d->src_now[k] = d->src[k];
    for (k = 0; k < DB_NDST; k++) d->dst_now[k] = d->dm[k];
}
