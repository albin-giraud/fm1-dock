/* SPDX-License-Identifier: GPL-3.0-only */
/* DRONEBOX for fm1-dock: three CD40106 oscillators into a 74HC151, after René Schmitz's "Dronebox"
 * (schmitzbits.de), with a 16-step VCA sequence, a filter, a delay and a kick. The engine is
 * db_engine.c, a port of the Dronebox artifact's dsp.js; this file is the FM-1's panel and screen.
 *
 *   white keys (16)        the steps: off -> on -> accent -> off
 *   black keys 1..8        D0..D7, the 74HC151's inputs (F#3 G#3 A#3 | C#4 D#4 | F#4 G#4 A#4)
 *   black keys 9..11       oscillator 1, 2, 3: AUDIO -> SYNC (on the tempo) -> SLOW (1 uF)
 *   KNOB1..4               the page's four values
 *   EDIT GLO SEQ ENV LFO FX ARP  the pages: OSC, MIX, SEQ, FILTRE, MOD, DELAY, KICK (ALGORITHM turns through them)
 *   SELECT                 the tempo, 80..170 BPM
 *   PRESETS                the presets
 *   PLAY                   start / stop        REC   the VCA sequence on / off
 *   ARP                    the KICK page; on it, the kick 4/4 on / off
 *   OCT- / OCT+            the steps one to the left / right
 *   SCL                    everything at random (pots and D0..D7)       SAVE  keep it all (it comes back at start)
 *   LFO                    the modulation pages in turn: MATRICE, LFO 1/2, ALEA/CHAOS/MAREE, MOD
 *   OCT- / OCT+ (MATRICE)  the slot, 1..8
 */
#include "hb_module.h"
#include "db_engine.h"
#include "db_math.h"

static const hb_host_t *H;
static db_t E;

/* ---- the state (what SAVE keeps, as the artifact's S) ---- */
enum { M_AUDIO = 0, M_SYNC = 1, M_SLOW = 2 };
#define ST_MAGIC 0x44425833u                    /* "DBX3": with the modulation matrix */
typedef struct {
    uint32_t magic;
    float pot[3], vol[4], master, dec, cut, res, env_amt, sweep, fb, dmix, kick_lvl, gain;
    float kick_tone, kick_dec, kick_punch, duck;         /* 0..1 each, as the knobs */
    uint16_t step_on, step_acc;
    uint8_t mode[3], bits, cap_i, drift, bpm, vca_on, fmode, sweep_bars, dtime, kick_on, page, preset, motif;
    /* the matrix and its sources */
    uint8_t m_src[DB_SLOTS], m_dst[DB_SLOTS], m_via[DB_SLOTS];
    int8_t m_amt[DB_SLOTS];                    /* -100..100 */
    float lfo_rate[2], lfo_shape[2], alea, chaos;   /* 0..1 each, as the knobs */
    uint8_t lfo_sync, tide_i, slot;            /* lfo_sync: bit 0 LFO 1, bit 1 LFO 2 */
} st_t;
static st_t S;

static const uint16_t CAPS[4] = {100, 47, 22, 10};
static const char *const DIV_NAME[14] = {"1 MES", "1/2", "3/8", "5/16", "1/4", "3/16", "1/4 T", "1/8", "1/8 T",
                                         "1/16", "1/16 T", "1/32", "1/32 T", "1/64"};
static const uint8_t DIV_P[14] = {1, 1, 2, 4, 1, 4, 3, 2, 3, 4, 6, 8, 12, 16};
static const uint8_t DIV_Q[14] = {4, 2, 3, 5, 1, 3, 2, 1, 1, 1, 1, 1, 1, 1};

static uint16_t steps16(const char *s, int acc)   /* the artifact's st16('XxxxXxxx...'): x on, X accent, . off */
{
    uint16_t m = 0;
    int i;
    for (i = 0; i < 16 && s[i]; i++)
        if (acc ? s[i] == 'X' : s[i] != '.') m = (uint16_t)(m | 1u << i);
    return m;
}
static uint8_t bits8(const uint8_t *b)
{
    uint8_t m = 0;
    int i;
    for (i = 0; i < 8; i++) if (b[i]) m = (uint8_t)(m | 1u << i);
    return m;
}

static void mtx_clear(void)                     /* no modulation, the sources at rest */
{
    uint32_t i;
    for (i = 0; i < DB_SLOTS; i++) { S.m_src[i] = 0; S.m_dst[i] = 0; S.m_via[i] = 0; S.m_amt[i] = 0; }
    S.lfo_rate[0] = 0.5f; S.lfo_rate[1] = 0.6f; S.lfo_shape[0] = 0.0f; S.lfo_shape[1] = 0.25f;
    S.alea = 0.4f; S.chaos = 0.5f; S.lfo_sync = 0; S.tide_i = 2; S.slot = 0;
}
static void mtx(uint32_t i, uint8_t src, uint8_t dst, int8_t amt, uint8_t via)
{
    S.m_src[i] = src; S.m_dst[i] = dst; S.m_amt[i] = amt; S.m_via[i] = via;
}

static void defaults(void)
{
    static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
    S.magic = ST_MAGIC;
    S.pot[0] = 0.42f; S.pot[1] = 0.62f; S.pot[2] = 0.74f;
    S.mode[0] = S.mode[1] = S.mode[2] = M_AUDIO;
    S.bits = bits8(B);
    S.vol[0] = S.vol[1] = S.vol[2] = 0.8f; S.vol[3] = 0.85f;
    S.master = 0.8f; S.cap_i = 0; S.drift = 0; S.bpm = 128; S.vca_on = 0;
    S.step_on = steps16("XxxxXxxxXxxxXxxx", 0); S.step_acc = steps16("XxxxXxxxXxxxXxxx", 1);
    S.dec = 0.35f; S.fmode = DB_F_OFF; S.cut = 0.6f; S.res = 0.3f; S.env_amt = 0.4f; S.sweep = 0.0f; S.sweep_bars = 8;
    S.dtime = 3; S.fb = 0.0f; S.dmix = 0.0f; S.kick_on = 0; S.kick_lvl = 1.3f; S.gain = 0.25f;
    S.kick_tone = 0.378f; S.kick_dec = 0.513f; S.kick_punch = 0.55f; S.duck = 0.35f;   /* 50 Hz, 0.32 s */
    S.page = 0; S.preset = 5; S.motif = 0;
    mtx_clear();
}

/* ---- the presets (the artifact's PRESETS: each sets only what it names) ---- */
#define NPRE 17
static const char *const PRE_NAME[NPRE] = {"HYPNOSE", "POLYRYTHMIE 3:4", "METALLIQUE", "PULSATION SOURDE",
                                          "MORSE ATONAL", "DRONE D'ORIGINE", "AUTOMATE", "MAREE NOIRE", "MECANIQUE",
                                          "ACIDE MINIMAL", "CHAMBRE SOURDE", "ANALOGUE TORDU", "AMBIANT 85",
                                          "PLANETAIRE", "GRAVITE", "MOTEUR TRIBAL", "SALLE COMBLE"};
static const char *const PRE_SHORT[NPRE] = {"HYPNOSE", "POLYRYTHMIE", "METALLIQUE", "PULSATION", "MORSE", "ORIGINE", "AUTOMATE", "MAREE NOIRE", "MECANIQUE",
                                            "ACIDE MINIMAL", "CHAMBRE SOURDE", "ANALOGUE TORDU", "AMBIANT 85",
                                            "PLANETAIRE", "GRAVITE", "MOTEUR TRIBAL", "SALLE COMBLE"};
static void set_osc(float p0, float p1, float p2, uint8_t m0, uint8_t m1, uint8_t m2)
{
    S.pot[0] = p0; S.pot[1] = p1; S.pot[2] = p2;
    S.mode[0] = m0; S.mode[1] = m1; S.mode[2] = m2;
}
static void set_vol(float a, float b, float c, float m) { S.vol[0] = a; S.vol[1] = b; S.vol[2] = c; S.vol[3] = m; }
static void set_flt(uint8_t mode, float cut, float res, float env, float sweep, uint8_t bars)
{
    S.fmode = mode; S.cut = cut; S.res = res; S.env_amt = env; S.sweep = sweep; S.sweep_bars = bars;
}
static void set_steps(const char *s) { S.step_on = steps16(s, 0); S.step_acc = steps16(s, 1); }
static uint8_t cap_index(uint32_t nf) { uint8_t i; for (i = 0; i < 4; i++) if (CAPS[i] == nf) return i; return 0; }

/* the presets after the matrix's: each starts from the defaults (nothing kept from what played before) and sets
   the kick too */
static void base(void)
{
    uint8_t page = S.page, preset = S.preset;
    defaults();
    S.page = page; S.preset = preset;
}
static void kick(float lvl, float tone, float dec, float punch, float duck)
{
    S.kick_on = 1; S.kick_lvl = lvl; S.kick_tone = tone; S.kick_dec = dec; S.kick_punch = punch; S.duck = duck;
}
static void lfo(uint32_t k, float rate, float shape, int sync)
{
    S.lfo_rate[k] = rate; S.lfo_shape[k] = shape;
    if (sync) S.lfo_sync = (uint8_t)(S.lfo_sync | 1u << k); else S.lfo_sync = (uint8_t)(S.lfo_sync & ~(1u << k));
}
#define DIV(i) ((float)(i) / 13.0f)             /* a synced oscillator's pot for division i (DIV_NAME) */
#define LDIV(i) ((float)(i) / 12.0f)            /* a synced LFO's rate for division i (LFO_BEATS_NAME) */

static void apply_preset(uint32_t i)
{
    mtx_clear();                                /* the artifact's six: no modulation, as they were */
    switch (i) {
    /* -- after Plastikman: minimal acid, dub space, few events and a lot of resonance -- */
    case 9: {                                   /* ACIDE MINIMAL: an A1 square under a screaming low-pass, dub delay */
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        base(); S.bpm = 128; S.cap_i = cap_index(100);
        set_osc(0.622f, DIV(9), DIV(5), M_AUDIO, M_SYNC, M_SYNC); S.bits = bits8(B);   /* A1, 1/16, 3/16 */
        set_vol(0.7f, 0.0f, 0.0f, 0.45f); S.vca_on = 1; set_steps("X.xX..x.X.x..xX."); S.dec = 0.28f;
        set_flt(DB_F_LP, 0.40f, 0.88f, 0.8f, 0.0f, 8); S.dtime = 3; S.fb = 0.55f; S.dmix = 0.3f; S.gain = 0.85f;
        kick(1.1f, 0.334f, 0.374f, 0.35f, 0.25f);                                       /* 48 Hz, 0.22 s, tight */
        mtx(0, DB_S_LFO1, DB_D_CUT, 35, 0); lfo(0, LDIV(1), 0.25f, 1);                /* 8 bars, triangle */
        mtx(1, DB_S_ALEA, DB_D_RES, 12, 0); S.alea = 0.338f;                           /* 0.3 Hz */
        mtx(2, DB_S_SEQ, DB_D_CUT, 15, 0);
        mtx(3, DB_S_KICK, DB_D_MUX, -30, 0);
        return;
    }
    case 10: {                                  /* CHAMBRE SOURDE: deep, sparse, a long dub tail, the kick as the room */
        static const uint8_t B[8] = {0, 1, 0, 1, 0, 0, 1, 1};
        base(); S.bpm = 124; S.cap_i = cap_index(100); S.drift = 1;
        set_osc(0.385f, DIV(4), 0.5f, M_AUDIO, M_SYNC, M_SLOW); S.bits = bits8(B);     /* D1, 1/4, slow */
        set_vol(0.3f, 0.0f, 0.0f, 0.85f); S.vca_on = 1; set_steps("..X.....X.....x."); S.dec = 0.55f;
        set_flt(DB_F_LP, 0.36f, 0.62f, 0.5f, 0.0f, 8); S.dtime = 6; S.fb = 0.7f; S.dmix = 0.45f; S.gain = 0.8f;
        kick(1.1f, 0.141f, 0.677f, 0.2f, 0.45f);                                        /* 40 Hz, 0.5 s, round */
        mtx(0, DB_S_MAREE, DB_D_CUT, 40, 0); S.tide_i = 3;                             /* 64 bars */
        mtx(1, DB_S_ALEA, DB_D_DTIME, 8, 0); S.alea = 0.262f;                          /* tape wow, 0.2 Hz */
        mtx(2, DB_S_LFO1, DB_D_PAN, 60, 0); lfo(0, 0.181f, 0.0f, 0);                  /* 0.07 Hz */
        mtx(3, DB_S_KICK, DB_D_MUX, -60, 0);
        return;
    }
    /* -- after Aphex Twin: detuned, crooked, acid that never plays the same bar twice -- */
    case 11: {                                  /* ANALOGUE TORDU: two squares beating a third of a semitone apart */
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        base(); S.bpm = 136; S.cap_i = cap_index(47); S.drift = 1;
        set_osc(0.530f, 0.547f, DIV(10), M_AUDIO, M_AUDIO, M_SYNC); S.bits = bits8(B);  /* G2, G2 +50 c, 1/16 T */
        set_vol(0.4f, 0.3f, 0.0f, 0.8f); S.vca_on = 1; set_steps("XxX.xX.xX.Xx.x.X"); S.dec = 0.2f;
        set_flt(DB_F_BP, 0.48f, 0.75f, 0.6f, 0.0f, 8); S.dtime = 3; S.fb = 0.4f; S.dmix = 0.25f; S.gain = 0.8f;
        kick(1.1f, 0.45f, 0.421f, 0.8f, 0.3f);                                          /* 54 Hz, 0.25 s, crunchy */
        mtx(0, DB_S_CHAOS, DB_D_OSC1, 10, 0); S.chaos = 0.967f;                        /* r 3.98 */
        mtx(1, DB_S_CHAOS, DB_D_BITS, 35, DB_S_LFO2);
        mtx(2, DB_S_LFO2, DB_D_CUT, 30, 0); lfo(1, LDIV(10), 0.75f, 1);               /* 3/16, square */
        mtx(3, DB_S_LFO1, DB_D_DTIME, 10, 0); lfo(0, 0.834f, 1.0f, 0);                /* 6.5 Hz S&H: glitches */
        mtx(4, DB_S_ALEA, DB_D_PAN, 45, 0); S.alea = 0.566f;                           /* 1 Hz */
        return;
    }
    case 12: {                                  /* AMBIANT 85: a D minor chord on worn tape, no beat */
        static const uint8_t B[8] = {0, 0, 0, 1, 0, 1, 1, 1};
        base(); S.bpm = 90; S.cap_i = cap_index(22); S.drift = 1;
        set_osc(0.287f, 0.416f, 0.557f, M_AUDIO, M_AUDIO, M_AUDIO); S.bits = bits8(B);  /* D3, F3, A3 */
        set_vol(0.5f, 0.45f, 0.4f, 0.25f); S.vca_on = 0; S.kick_on = 0;
        set_flt(DB_F_LP, 0.45f, 0.3f, 0.0f, 0.0f, 8); S.dtime = 6; S.fb = 0.65f; S.dmix = 0.5f; S.gain = 0.45f;
        mtx(0, DB_S_LFO1, DB_D_OSC2, 1, 0); lfo(0, 0.2f, 0.0f, 0);                    /* 0.08 Hz: wow */
        mtx(1, DB_S_LFO2, DB_D_OSC3, -1, 0); lfo(1, 0.246f, 0.25f, 0);                /* 0.11 Hz */
        mtx(2, DB_S_ALEA, DB_D_DTIME, 12, 0); S.alea = 0.338f;                         /* tape flutter */
        mtx(3, DB_S_MAREE, DB_D_CUT, 30, 0); S.tide_i = 2;                             /* 32 bars */
        mtx(4, DB_S_MAREE, DB_D_WIDTH, -30, 0);
        mtx(5, DB_S_ALEA, DB_D_PAN, 40, 0);
        return;
    }
    /* -- after Luke Slater (Planetary Assault Systems): hypnotic, metallic, a loop that drives -- */
    case 13: {                                  /* PLANETAIRE: two metal squares (A#3, E4) rolling in 16ths */
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        base(); S.bpm = 133; S.cap_i = cap_index(22);
        set_osc(0.588f, 0.739f, DIV(9), M_AUDIO, M_AUDIO, M_SYNC); S.bits = bits8(B);
        set_vol(0.25f, 0.25f, 0.0f, 0.9f); S.vca_on = 1; set_steps("XxxXxxXxXxxXxxXx"); S.dec = 0.18f;
        set_flt(DB_F_BP, 0.6f, 0.65f, 0.3f, 0.0f, 8); S.dtime = 2; S.fb = 0.35f; S.dmix = 0.2f; S.gain = 0.5f;
        kick(1.4f, 0.38f, 0.488f, 0.6f, 0.35f);                                         /* 50 Hz, 0.3 s */
        mtx(0, DB_S_LFO1, DB_D_CUT, 25, 0); lfo(0, LDIV(3), 0.25f, 1);                /* 2 bars, triangle */
        mtx(1, DB_S_SEQ, DB_D_WIDTH, 40, 0);
        mtx(2, DB_S_KICK, DB_D_MUX, -40, 0);
        mtx(3, DB_S_ALEA, DB_D_OSC2, 2, 0); S.alea = 0.435f;                           /* 0.5 Hz */
        return;
    }
    case 14: {                                  /* GRAVITE: a low E1 pumping under the kick, its pattern turning */
        static const uint8_t B[8] = {0, 0, 0, 1, 0, 1, 1, 1};
        base(); S.bpm = 135; S.cap_i = cap_index(100);
        set_osc(0.462f, 0.3f, DIV(8), M_AUDIO, M_SLOW, M_SYNC); S.bits = bits8(B);     /* E1, slow, 1/8 T */
        set_vol(0.45f, 0.0f, 0.0f, 0.85f); S.vca_on = 1; set_steps("X.XxX.XxX.XxX.Xx"); S.dec = 0.25f;
        set_flt(DB_F_LP, 0.4f, 0.5f, 0.55f, 0.0f, 8); S.dtime = 3; S.fb = 0.45f; S.dmix = 0.2f; S.gain = 0.6f;
        kick(1.5f, 0.25f, 0.594f, 0.5f, 0.5f);                                          /* 44 Hz, 0.4 s, pumping */
        mtx(0, DB_S_CHAOS, DB_D_BITS, 40, 0); S.chaos = 0.333f;                        /* r 3.6: a cycle, not chaos */
        mtx(1, DB_S_LFO1, DB_D_CUT, 30, 0); lfo(0, LDIV(2), 0.5f, 1);                 /* 4 bars, saw */
        mtx(2, DB_S_MUX, DB_D_OSC1, 6, 0);
        mtx(3, DB_S_KICK, DB_D_RES, -25, 0);
        return;
    }
    /* -- after Carl Cox: driving, percussive, the kick in front, built for a big room -- */
    case 15: {                                  /* MOTEUR TRIBAL: a C3 square, plucked through the band-pass like a drum,
                                                   cut up by two synced clocks */
        static const uint8_t B[8] = {0, 1, 0, 1, 1, 0, 1, 0};
        base(); S.bpm = 134; S.cap_i = cap_index(47);
        set_osc(0.673f, DIV(5), DIV(6), M_AUDIO, M_SYNC, M_SYNC); S.bits = bits8(B);   /* C3, 3/16, 1/4 T */
        set_vol(0.55f, 0.0f, 0.0f, 0.8f); S.vca_on = 1; set_steps("x.Xxx.Xxx.Xxx.Xx"); S.dec = 0.15f;
        set_flt(DB_F_BP, 0.50f, 0.55f, 0.6f, 0.0f, 8); S.dtime = 2; S.fb = 0.25f; S.dmix = 0.12f; S.gain = 0.85f;
        kick(1.3f, 0.42f, 0.488f, 0.75f, 0.4f);                                         /* 52 Hz, 0.3 s, punchy */
        mtx(0, DB_S_LFO1, DB_D_CUT, 20, 0); lfo(0, LDIV(5), 1.0f, 1);                 /* 1 bar, S&H */
        mtx(1, DB_S_ALEA, DB_D_PAN, 50, 0); S.alea = 0.566f;
        mtx(2, DB_S_SEQ, DB_D_RES, 20, 0);
        mtx(3, DB_S_CHAOS, DB_D_BITS, 15, 0); S.chaos = 0.717f;                        /* r 3.83: a window of order */
        return;
    }
    case 16: {                                  /* SALLE COMBLE: an offbeat F#1 bass, a 16-bar filter build */
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        base(); S.bpm = 132; S.cap_i = cap_index(100);
        set_osc(0.531f, DIV(7), DIV(9), M_AUDIO, M_SYNC, M_SYNC); S.bits = bits8(B);   /* F#1, 1/8, 1/16 */
        set_vol(0.6f, 0.0f, 0.0f, 0.6f); S.vca_on = 1; set_steps("..X...X...X...X."); S.dec = 0.3f;
        set_flt(DB_F_LP, 0.38f, 0.6f, 0.6f, 0.0f, 8); S.dtime = 3; S.fb = 0.35f; S.dmix = 0.2f; S.gain = 0.8f;
        kick(1.3f, 0.40f, 0.545f, 0.7f, 0.45f);                                         /* 51 Hz, 0.35 s */
        mtx(0, DB_S_MAREE, DB_D_CUT, 55, 0); S.tide_i = 1;                             /* 16 bars */
        mtx(1, DB_S_MAREE, DB_D_FB, 30, 0);
        mtx(2, DB_S_KICK, DB_D_RES, -30, 0);
        mtx(3, DB_S_ALEA, DB_D_PAN, 30, 0); S.alea = 0.435f;
        return;
    }
    case 6: {                                   /* AUTOMATE: the circuit modulates itself (the mux's address -> the oscillators) */
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        S.bpm = 118; set_osc(0.35f, 0.55f, 0.70f, M_AUDIO, M_AUDIO, M_AUDIO); S.bits = bits8(B);
        set_vol(0.5f, 0.3f, 0.3f, 0.9f); S.vca_on = 0; S.kick_on = 0; S.cap_i = cap_index(100);
        set_flt(DB_F_LP, 0.55f, 0.55f, 0.0f, 0.0f, 8); S.dtime = 3; S.fb = 0.45f; S.dmix = 0.3f; S.gain = 0.4f;
        mtx(0, DB_S_MUX, DB_D_OSC1, 18, 0);
        mtx(1, DB_S_MUX, DB_D_OSC3, -25, 0);
        mtx(2, DB_S_CHAOS, DB_D_BITS, 50, 0);
        mtx(3, DB_S_LFO1, DB_D_WIDTH, 60, 0);
        mtx(4, DB_S_ALEA, DB_D_PAN, 70, 0);
        mtx(5, DB_S_MUX, DB_D_CUT, 20, 0);
        mtx(6, DB_S_LFO2, DB_D_DTIME, 15, DB_S_MAREE);
        S.lfo_rate[0] = 0.24f; S.lfo_rate[1] = 0.79f; S.lfo_shape[1] = 0.25f;   /* 0.11 Hz sine, 4 Hz triangle */
        S.alea = 0.47f; S.chaos = 0.77f; S.tide_i = 1;                          /* 0.6 Hz, r 3.86, 16 bars */
        return;
    }
    case 7: {                                   /* MAREE NOIRE: a dark drone that turns over 32 bars */
        static const uint8_t B[8] = {0, 0, 0, 1, 0, 1, 1, 1};
        S.bpm = 100; set_osc(0.20f, 0.38f, 0.52f, M_AUDIO, M_AUDIO, M_AUDIO); S.bits = bits8(B);
        set_vol(0.6f, 0.5f, 0.4f, 0.6f); S.vca_on = 0; S.kick_on = 0; S.cap_i = cap_index(100); S.drift = 1;
        set_flt(DB_F_LP, 0.35f, 0.65f, 0.0f, 0.0f, 8); S.dtime = 6; S.fb = 0.6f; S.dmix = 0.4f; S.gain = 0.45f;
        mtx(0, DB_S_MAREE, DB_D_CUT, 55, 0);
        mtx(1, DB_S_LFO1, DB_D_OSC2, 4, 0);
        mtx(2, DB_S_LFO2, DB_D_BITS, 40, DB_S_MAREE);
        mtx(3, DB_S_ALEA, DB_D_RES, 35, 0);
        mtx(4, DB_S_MAREE, DB_D_WIDTH, -40, 0);
        mtx(5, DB_S_ALEA, DB_D_PAN, 50, 0);
        S.lfo_rate[0] = 0.13f; S.lfo_rate[1] = 0.36f; S.lfo_shape[1] = 1.0f;    /* 0.05 Hz sine, 0.25 Hz S&H */
        S.alea = 0.16f; S.tide_i = 2;                                           /* 0.15 Hz, 32 bars */
        return;
    }
    case 8: {                                   /* MECANIQUE: the matrix on the beat */
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        S.bpm = 132; set_osc(0.50f, 9.0f / 13.0f, 4.0f / 13.0f, M_AUDIO, M_SYNC, M_SYNC); S.bits = bits8(B);
        set_vol(0.25f, 0.0f, 0.0f, 0.95f); S.vca_on = 1; set_steps("X.xXX.xXX.xXX.xX"); S.dec = 0.3f;
        set_flt(DB_F_BP, 0.5f, 0.6f, 0.4f, 0.0f, 8); S.dtime = 3; S.fb = 0.4f; S.dmix = 0.25f; S.kick_on = 1; S.duck = 0.4f;
        S.cap_i = cap_index(100); S.gain = 0.55f;
        mtx(0, DB_S_LFO1, DB_D_CUT, 45, 0);
        mtx(1, DB_S_CHAOS, DB_D_OSC1, 20, 0);
        mtx(2, DB_S_KICK, DB_D_RES, -50, 0);
        mtx(3, DB_S_SEQ, DB_D_MUX, 40, 0);
        mtx(4, DB_S_LFO2, DB_D_DTIME, 6, 0);
        mtx(5, DB_S_CHAOS, DB_D_BITS, 60, 0);
        S.lfo_sync = 3; S.lfo_rate[0] = 2.0f / 12.0f; S.lfo_rate[1] = 11.0f / 12.0f;   /* 4 bars, 1/8 */
        S.lfo_shape[0] = 0.5f; S.lfo_shape[1] = 1.0f;                           /* saw, S&H */
        S.chaos = 0.92f;                                                        /* r 3.95 */
        return;
    }
    case 0: {
        static const uint8_t B[8] = {0, 1, 0, 0, 0, 1, 1, 0};
        S.bpm = 128; set_osc(0.30f, 7.0f / 13.0f, 2.0f / 13.0f, M_AUDIO, M_SYNC, M_SYNC); S.bits = bits8(B);
        set_vol(0.35f, 0.0f, 0.0f, 0.95f); S.vca_on = 1; set_steps("XxxxXxxxXxxxXxxx"); S.dec = 0.38f;
        set_flt(DB_F_LP, 0.42f, 0.62f, 0.5f, 0.45f, 8); S.dtime = 3; S.fb = 0.5f; S.dmix = 0.3f; S.kick_on = 1;
        S.cap_i = cap_index(100); S.gain = 0.511f;
        break;
    }
    case 1: {
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        S.bpm = 132; set_osc(0.55f, 8.0f / 13.0f, 7.0f / 13.0f, M_AUDIO, M_SYNC, M_SYNC); S.bits = bits8(B);
        set_vol(0.2f, 0.0f, 0.0f, 0.95f); S.vca_on = 0;
        set_flt(DB_F_BP, 0.5f, 0.72f, 0.0f, 0.35f, 4); S.dtime = 2; S.fb = 0.45f; S.dmix = 0.28f; S.kick_on = 1;
        S.cap_i = cap_index(100); S.gain = 0.428f;
        break;
    }
    case 2: {
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        S.bpm = 130; set_osc(0.62f, 0.48f, 7.0f / 13.0f, M_AUDIO, M_AUDIO, M_SYNC); S.bits = bits8(B);
        set_vol(0.0f, 0.0f, 0.0f, 0.95f); S.vca_on = 1; set_steps("X.xX.xX.xX.xX.x."); S.dec = 0.22f;
        set_flt(DB_F_BP, 0.52f, 0.5f, 0.35f, 0.25f, 16); S.dtime = 3; S.fb = 0.55f; S.dmix = 0.35f; S.kick_on = 1;
        S.cap_i = cap_index(22); S.gain = 0.63f;
        break;
    }
    case 3: {
        static const uint8_t B[8] = {0, 0, 0, 1, 0, 1, 1, 1};
        S.bpm = 124; set_osc(0.2f, 0.35f, 1.0f / 13.0f, M_AUDIO, M_SLOW, M_SYNC); S.bits = bits8(B);
        set_vol(0.4f, 0.0f, 0.0f, 0.9f); S.vca_on = 1; set_steps("..X...X...X...X."); S.dec = 0.5f;
        set_flt(DB_F_LP, 0.28f, 0.7f, 0.7f, 0.2f, 8); S.dtime = 3; S.fb = 0.4f; S.dmix = 0.25f; S.kick_on = 1;
        S.cap_i = cap_index(100); S.gain = 0.63f;
        break;
    }
    case 4: {
        static const uint8_t B[8] = {0, 1, 0, 0, 1, 1, 0, 1};
        S.bpm = 136; set_osc(0.86f, 10.0f / 13.0f, 0.92f, M_AUDIO, M_SYNC, M_SLOW); S.bits = bits8(B);
        set_vol(0.0f, 0.0f, 0.0f, 0.95f); S.vca_on = 1; set_steps("XxXxXxXxXxXxXxXx"); S.dec = 0.12f;
        set_flt(DB_F_LP, 0.62f, 0.45f, 0.3f, 0.3f, 4); S.dtime = 4; S.fb = 0.35f; S.dmix = 0.3f; S.kick_on = 1;
        S.cap_i = cap_index(47); S.gain = 0.586f;
        break;
    }
    default: {
        static const uint8_t B[8] = {0, 1, 1, 0, 1, 0, 0, 1};
        set_osc(0.42f, 0.62f, 0.74f, M_AUDIO, M_AUDIO, M_AUDIO); S.bits = bits8(B);
        set_vol(0.8f, 0.8f, 0.8f, 0.85f); S.vca_on = 0; S.fmode = DB_F_OFF; S.sweep = 0.0f; S.fb = 0.0f; S.dmix = 0.0f;
        S.kick_on = 0; S.cap_i = cap_index(100); S.gain = 0.25f;
        break;
    }
    }
}

/* the 74HC151's patterns (the artifact's PATS); bit i of the result is D_i */
#define NMOTIF 8
static const char *const MOTIF_NAME[NMOTIF] = {"XOR", "MAJORITE", "ET", "OU", "A XOR B", "A ET /C", "A SEUL", "HASARD"};
static uint8_t motif_bits(uint32_t m)
{
    uint8_t r = 0;
    uint32_t i;
    for (i = 0; i < 8; i++) {
        uint32_t a = i & 1u, b = i >> 1 & 1u, c = i >> 2 & 1u, v;
        switch (m) {
        case 0: v = a ^ b ^ c; break;
        case 1: v = a + b + c >= 2u; break;
        case 2: v = i == 7u; break;
        case 3: v = i != 0u; break;
        case 4: v = a ^ b; break;
        case 5: v = a && !c; break;
        case 6: v = a; break;
        default: v = H->rand() >> 7 & 1u; break;
        }
        if (v) r = (uint8_t)(r | 1u << i);
    }
    return r;
}

/* ---- the components (the artifact's resOhm, freq, logPot, params) ---- */
static uint32_t div_of(uint32_t k) { float x = S.pot[k] * 13.0f + 0.5f; return (uint32_t)x > 13u ? 13u : (uint32_t)x; }
static float freq(uint32_t k)
{
    float r = 47e3f + (1.0f - S.pot[k]) * 470e3f;
    if (S.mode[k] == M_SYNC) return (float)S.bpm / 60.0f * (float)DIV_P[div_of(k)] / (float)DIV_Q[div_of(k)];
    return 1.0f / (0.81f * r * (S.mode[k] == M_SLOW ? 1000.0f : (float)CAPS[S.cap_i]) * 1e-9f);
}
static float log_pot(float p) { return p <= 0.0f ? 0.0f : (db_exp2f(2.0f * p * 3.32192809f) - 1.0f) / 99.0f; }

static float kick_f0(void) { return 35.0f * db_exp2f(S.kick_tone * 1.3625f); }       /* 35..90 Hz */
static float kick_decay(void) { return 0.08f * db_exp2f(S.kick_dec * 3.907f); }  /* 0.08..1.2 s */

/* the matrix's sources, from their knobs */
static const float LFO_BEATS[13] = {64.0f, 32.0f, 16.0f, 8.0f, 6.0f, 4.0f, 3.0f, 2.0f, 1.5f, 1.0f, 0.75f, 0.5f, 0.25f};
static const char *const LFO_BEATS_NAME[13] = {"16 MES", "8 MES", "4 MES", "2 MES", "3/2 MES", "1 MES", "3/4 MES", "1/2",
                                               "3/8", "1/4", "3/16", "1/8", "1/16"};
static const uint16_t TIDES[6] = {8, 16, 32, 64, 128, 256};
static uint32_t lfo_div(uint32_t k) { float x = S.lfo_rate[k] * 12.0f + 0.5f; return (uint32_t)x > 12u ? 12u : (uint32_t)x; }
static float lfo_hz(uint32_t k) { return 0.02f * db_exp2f(S.lfo_rate[k] * 10.0f); }        /* 0.02..20 Hz */
static float alea_hz(void) { return 0.05f * db_exp2f(S.alea * 7.64f); }                    /* 0.05..10 Hz */
static float chaos_r(void) { return 3.4f + 0.6f * S.chaos; }                                /* 3.4..4.0 */

static void push(void)
{
    db_params_t p;
    uint32_t k;
    for (k = 0; k < 3; k++) {
        p.f[k] = freq(k);
        p.mult_p[k] = S.mode[k] == M_SYNC ? DIV_P[div_of(k)] : 0;
        p.mult_q[k] = S.mode[k] == M_SYNC ? DIV_Q[div_of(k)] : 0;
    }
    for (k = 0; k < 8; k++) p.bits[k] = (uint8_t)(S.bits >> k & 1u);
    for (k = 0; k < 4; k++) p.g[k] = log_pot(S.vol[k]);
    for (k = 0; k < 16; k++) { p.step_on[k] = (uint8_t)(S.step_on >> k & 1u); p.step_acc[k] = (uint8_t)(S.step_acc >> k & 1u); }
    p.master = S.master; p.bpm = S.bpm; p.vca_on = S.vca_on; p.fmode = S.fmode; p.kick_on = S.kick_on; p.drift = S.drift;
    p.dec = S.dec; p.cut = S.cut; p.res = S.res; p.env_amt = S.env_amt; p.sweep = S.sweep; p.sweep_bars = S.sweep_bars;
    p.dtime = S.dtime; p.fb = S.fb * 0.8f; p.dmix = S.dmix; p.kick_lvl = S.kick_lvl;
    p.kick_f0 = kick_f0(); p.kick_dec = kick_decay(); p.kick_punch = S.kick_punch; p.duck = S.duck;
    for (k = 0; k < 3; k++) p.div_idx[k] = (uint8_t)div_of(k);
    for (k = 0; k < DB_SLOTS; k++) {
        p.m_src[k] = S.m_src[k]; p.m_dst[k] = S.m_dst[k]; p.m_via[k] = S.m_via[k];
        p.m_amt[k] = (float)S.m_amt[k] * 0.01f;
    }
    for (k = 0; k < 2; k++) {
        p.lfo_hz[k] = lfo_hz(k);
        p.lfo_beats[k] = S.lfo_sync >> k & 1u ? LFO_BEATS[lfo_div(k)] : 0.0f;
        p.lfo_shape[k] = S.lfo_shape[k];
    }
    p.alea_hz = alea_hz(); p.chaos_r = chaos_r(); p.tide_bars = TIDES[S.tide_i % 6u];
    p.gain = 0.5f * db_exp2f(4.0f * S.gain);
    db_set(&E, &p);
}

/* ---- play / stop, and the sound out ---- */
static volatile uint32_t playing;
static float gate;
static float bl[256], br[256];

static void render(int32_t *out, uint32_t n)
{
    uint32_t i;
    float target = playing ? 1.0f : 0.0f;
    if (!playing && gate < 0.0005f) { gate = 0.0f; return; }   /* stopped: costs nothing */
    if (n > 256u) n = 256u;
    db_process(&E, bl, br, n);
    for (i = 0; i < n; i++) {
        float l, r;
        gate += (target - gate) * 0.0015f;      /* ~15 ms */
        l = bl[i] * gate * 32767.0f;
        r = br[i] * gate * 32767.0f;
        out[2u * i] += (int32_t)l;
        out[2u * i + 1u] += (int32_t)r;
    }
}

static void start(void) { db_reset(&E); playing = 1; }
static void stop(void) { playing = 0; }

/* ---- text without libc ---- */
static char *put_s(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
static char *put_u(char *o, uint32_t v)
{
    char t[12];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *o++ = t[--n];
    *o = 0;
    return o;
}
static char *put_f(char *o, float v, uint32_t dec)  /* v >= 0, dec decimals */
{
    uint32_t sc = dec == 0 ? 1u : dec == 1 ? 10u : 100u, x = (uint32_t)(v * (float)sc + 0.5f);
    o = put_u(o, x / sc);
    if (dec) {
        uint32_t f = x % sc;
        *o++ = '.';
        if (dec == 2 && f < 10u) *o++ = '0';
        o = put_u(o, f);
    }
    return o;
}
static char *put_hz(char *o, float f)
{
    o = put_f(o, f, f < 10.0f ? 2u : f < 100.0f ? 1u : 0u);
    return put_s(o, "HZ");
}
static char *put_note(char *o, float f)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    float m = 69.0f + 12.0f * db_log2f(f / 440.0f);
    int32_t r = (int32_t)db_floorf(m + 0.5f), c = (int32_t)db_floorf((m - (float)r) * 100.0f + 0.5f);
    if (r < 0) return put_s(o, "-");
    o = put_s(o, NN[r % 12]);
    if (r / 12 - 1 < 0) o = put_s(o, "-1"); else o = put_u(o, (uint32_t)(r / 12 - 1));
    if (c) { *o++ = ' '; *o++ = c > 0 ? '+' : '-'; o = put_u(o, (uint32_t)(c > 0 ? c : -c)); }
    return o;
}

/* ---- the pages ---- */
enum { P_OSC, P_MIX, P_SEQ, P_FLT, P_MOD, P_DLY, P_KCK, P_MTX, P_LFO, P_SRC, NPAGE };
static const char *const PAGE_NAME[NPAGE] = {"OSCILLATEURS", "MIXAGE", "SEQUENCE", "FILTRE", "BALAYAGE / MOTIF", "DELAY", "KICK", "MATRICE", "LFO 1 / LFO 2", "ALEA / CHAOS / MAREE"};
static const char *const LABEL[NPAGE][4] = {
    {"OSC 1", "OSC 2", "OSC 3", "CONDO"},
    {"OSC 1", "OSC 2", "OSC 3", "MUX"},
    {"DECLIN", "POMPE", "GAIN", "VOLUME"},
    {"COUPURE", "RESO", "ENV", "TYPE"},
    {"BALAYAGE", "DUREE", "DERIVE", "MOTIF"},
    {"NIVEAU", "RETOUR", "TEMPS", "TEMPO"},
    {"NIVEAU", "TON", "DECLIN", "PUNCH"},
    {"SOURCE", "DEST", "QTE", "VIA"},
    {"TAUX 1", "FORME 1", "TAUX 2", "FORME 2"},
    {"ALEA", "CHAOS", "MAREE", "SYNC"}};
static const uint8_t DTIMES[4] = {2, 3, 4, 6};
static const char *const DT_NAME[4] = {"1/8", "3/16", "1/4", "3/8"};
static const char *const FM_NAME[3] = {"OFF", "PASSE-BAS", "PASSE-BANDE"};

static const char *const SRC_NAME[DB_NSRC] = {"--", "LFO 1", "LFO 2", "ALEA", "CHAOS", "MUX", "SEQ", "KICK", "MAREE"};
static const char *const DST_NAME[DB_NDST] = {"OSC 1", "OSC 2", "OSC 3", "LARGEUR", "BITS", "MUX", "COUPURE", "RESO", "DELAI",
                                              "RETOUR", "PAN", "K.TON", "TAUX L1", "TAUX L2"};
static const char *const SHAPE_NAME[5] = {"SINUS", "TRI", "SCIE", "CARRE", "S&H"};
static const char *const SYNC_NAME[4] = {"LIBRES", "L1 SYNC", "L2 SYNC", "SYNC"};

static float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static int32_t clampi(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static uint32_t dt_index(void) { uint32_t i; for (i = 0; i < 4; i++) if (DTIMES[i] == S.dtime) return i; return 1; }

static void turn(uint32_t page, uint32_t knob, int32_t c)
{
    float d = (float)c * 0.01f;
    switch (page * 4u + knob) {
    case P_OSC * 4 + 0: case P_OSC * 4 + 1: case P_OSC * 4 + 2:
        if (S.mode[knob] == M_SYNC)             /* synced: one division a click */
            S.pot[knob] = (float)clampi((int32_t)div_of(knob) + c, 0, 13) / 13.0f;
        else
            S.pot[knob] = clamp01(S.pot[knob] + (float)c * 0.004f);
        break;
    case P_OSC * 4 + 3: S.cap_i = (uint8_t)clampi((int32_t)S.cap_i + (c > 0 ? 1 : -1), 0, 3); break;
    case P_MIX * 4 + 0: case P_MIX * 4 + 1: case P_MIX * 4 + 2: case P_MIX * 4 + 3: S.vol[knob] = clamp01(S.vol[knob] + d); break;
    case P_SEQ * 4 + 0: S.dec = clamp01(S.dec + d); break;
    case P_SEQ * 4 + 1: S.duck = clamp01(S.duck + d); break;
    case P_SEQ * 4 + 2: S.gain = clamp01(S.gain + d); break;
    case P_SEQ * 4 + 3: S.master = clamp01(S.master + d); break;
    case P_FLT * 4 + 0: S.cut = clamp01(S.cut + d * 0.5f); break;
    case P_FLT * 4 + 1: S.res = clamp01(S.res + d); break;
    case P_FLT * 4 + 2: S.env_amt = clamp01(S.env_amt + d); break;
    case P_FLT * 4 + 3: S.fmode = (uint8_t)clampi((int32_t)S.fmode + (c > 0 ? 1 : -1), 0, 2); break;
    case P_MOD * 4 + 0: S.sweep = clamp01(S.sweep + d); break;
    case P_MOD * 4 + 1: S.sweep_bars = (uint8_t)clampi((int32_t)S.sweep_bars + c, 1, 32); break;
    case P_MOD * 4 + 2: S.drift = c > 0; break;
    case P_MOD * 4 + 3: S.motif = (uint8_t)clampi((int32_t)S.motif + (c > 0 ? 1 : -1), 0, NMOTIF - 1); S.bits = motif_bits(S.motif); break;
    case P_DLY * 4 + 0: S.dmix = clamp01(S.dmix + d); break;
    case P_DLY * 4 + 1: S.fb = clamp01(S.fb + d); break;
    case P_DLY * 4 + 2: S.dtime = DTIMES[clampi((int32_t)dt_index() + (c > 0 ? 1 : -1), 0, 3)]; break;
    case P_DLY * 4 + 3: S.bpm = (uint8_t)clampi((int32_t)S.bpm + c, 80, 170); break;
    case P_KCK * 4 + 0: S.kick_lvl = clamp01((S.kick_lvl + d) * 0.5f) * 2.0f; break;   /* 0..200 %: past 100 it drives the output's soft clip */
    case P_KCK * 4 + 1: S.kick_tone = clamp01(S.kick_tone + d); break;
    case P_KCK * 4 + 2: S.kick_dec = clamp01(S.kick_dec + d); break;
    case P_KCK * 4 + 3: S.kick_punch = clamp01(S.kick_punch + d); break;
    case P_MTX * 4 + 0: S.m_src[S.slot] = (uint8_t)clampi((int32_t)S.m_src[S.slot] + (c > 0 ? 1 : -1), 0, DB_NSRC - 1); break;
    case P_MTX * 4 + 1: S.m_dst[S.slot] = (uint8_t)clampi((int32_t)S.m_dst[S.slot] + (c > 0 ? 1 : -1), 0, DB_NDST - 1); break;
    case P_MTX * 4 + 2: S.m_amt[S.slot] = (int8_t)clampi((int32_t)S.m_amt[S.slot] + c, -100, 100); break;
    case P_MTX * 4 + 3: S.m_via[S.slot] = (uint8_t)clampi((int32_t)S.m_via[S.slot] + (c > 0 ? 1 : -1), 0, DB_NSRC - 1); break;
    case P_LFO * 4 + 0: case P_LFO * 4 + 2: {
        uint32_t l = knob / 2u;
        if (S.lfo_sync >> l & 1u) S.lfo_rate[l] = (float)clampi((int32_t)lfo_div(l) + c, 0, 12) / 12.0f;   /* a division a click */
        else S.lfo_rate[l] = clamp01(S.lfo_rate[l] + (float)c * 0.005f);
        break;
    }
    case P_LFO * 4 + 1: case P_LFO * 4 + 3: S.lfo_shape[knob / 2u] = clamp01(S.lfo_shape[knob / 2u] + (float)c * 0.0125f); break;
    case P_SRC * 4 + 0: S.alea = clamp01(S.alea + (float)c * 0.005f); break;
    case P_SRC * 4 + 1: S.chaos = clamp01(S.chaos + (float)c * 0.005f); break;
    case P_SRC * 4 + 2: S.tide_i = (uint8_t)clampi((int32_t)S.tide_i + (c > 0 ? 1 : -1), 0, 5); break;
    case P_SRC * 4 + 3: S.lfo_sync = (uint8_t)clampi((int32_t)S.lfo_sync + (c > 0 ? 1 : -1), 0, 3); break;
    }
}

static void fmt(uint32_t page, uint32_t knob, char *val, char *sub)
{
    *val = *sub = 0;
    switch (page * 4u + knob) {
    case P_OSC * 4 + 0: case P_OSC * 4 + 1: case P_OSC * 4 + 2: {
        float f = freq(knob);
        if (S.mode[knob] == M_SYNC) { put_s(val, DIV_NAME[div_of(knob)]); put_hz(sub, f); }
        else if (S.mode[knob] == M_SLOW) { put_hz(val, f); put_s(put_u(sub, (uint32_t)(f * 60.0f + 0.5f)), " /MIN"); }
        else { put_hz(val, f); put_note(sub, f); }
        break;
    }
    case P_OSC * 4 + 3: put_s(put_u(val, CAPS[S.cap_i]), " NF"); put_s(sub, "AUDIO"); break;
    case P_MIX * 4 + 0: case P_MIX * 4 + 1: case P_MIX * 4 + 2: case P_MIX * 4 + 3: put_u(val, (uint32_t)(S.vol[knob] * 100.0f + 0.5f)); break;
    case P_SEQ * 4 + 0: {
        float s = 0.008f * db_exp2f(S.dec * 7.0f) * 3.0f;
        if (s < 1.0f) put_s(put_u(val, (uint32_t)(s * 1000.0f + 0.5f)), " MS"); else put_s(put_f(val, s, 2), " S");
        put_s(sub, S.vca_on ? "SEQ ON" : "SEQ OFF");
        break;
    }
    case P_SEQ * 4 + 1: put_u(val, (uint32_t)(S.duck * 100.0f + 0.5f)); break;
    case P_SEQ * 4 + 2: {
        float db = 20.0f * db_log2f(0.5f * db_exp2f(4.0f * S.gain)) * 0.30103f;
        char *o = val;
        if (db >= 0.0f) { *o++ = '+'; o = put_f(o, db, 1); } else { *o++ = '-'; o = put_f(o, -db, 1); }
        put_s(o, " DB");
        break;
    }
    case P_SEQ * 4 + 3: put_u(val, (uint32_t)(S.master * 100.0f + 0.5f)); break;
    case P_FLT * 4 + 0: {
        float f = 40.0f * db_exp2f(S.cut * 9.0f);
        if (f >= 1000.0f) put_s(put_f(val, f / 1000.0f, 1), "K"); else put_u(val, (uint32_t)(f + 0.5f));
        put_s(sub, "HZ");
        break;
    }
    case P_FLT * 4 + 1: put_u(val, (uint32_t)(S.res * 100.0f + 0.5f)); break;
    case P_FLT * 4 + 2: put_u(val, (uint32_t)(S.env_amt * 100.0f + 0.5f)); break;
    case P_FLT * 4 + 3: put_s(val, S.fmode == DB_F_OFF ? "OFF" : S.fmode == DB_F_LP ? "LP" : "BP"); break;
    case P_MOD * 4 + 0: { char *o = put_s(val, "+-"); put_s(put_f(o, S.sweep * 2.0f, 1), " OCT"); break; }
    case P_MOD * 4 + 1: put_s(put_u(val, S.sweep_bars), " MES"); break;
    case P_MOD * 4 + 2: put_s(val, S.drift ? "ON" : "OFF"); break;
    case P_MOD * 4 + 3: put_s(val, MOTIF_NAME[S.motif]); break;
    case P_DLY * 4 + 0: put_u(val, (uint32_t)(S.dmix * 100.0f + 0.5f)); break;
    case P_DLY * 4 + 1: put_u(val, (uint32_t)(S.fb * 100.0f + 0.5f)); break;
    case P_DLY * 4 + 2: put_s(val, DT_NAME[dt_index()]); break;
    case P_DLY * 4 + 3: put_s(put_u(val, S.bpm), " BPM"); break;
    case P_KCK * 4 + 0: put_u(val, (uint32_t)(S.kick_lvl * 100.0f + 0.5f)); put_s(sub, S.kick_on ? "4/4 ON" : "4/4 OFF"); break;
    case P_KCK * 4 + 1: { float f = kick_f0(); put_hz(val, f); put_note(sub, f); break; }
    case P_KCK * 4 + 2: {
        float s = kick_decay();
        if (s < 1.0f) put_s(put_u(val, (uint32_t)(s * 1000.0f + 0.5f)), " MS"); else put_s(put_f(val, s, 2), " S");
        break;
    }
    case P_KCK * 4 + 3: put_u(val, (uint32_t)(S.kick_punch * 100.0f + 0.5f)); put_s(sub, S.kick_punch > 0.0f ? "" : "D'ORIGINE"); break;
    /* the matrix: its sub row is the live bars (draw_mtx_bars) */
    case P_MTX * 4 + 0: put_s(val, SRC_NAME[S.m_src[S.slot] % DB_NSRC]); break;
    case P_MTX * 4 + 1: put_s(val, S.m_src[S.slot] ? DST_NAME[S.m_dst[S.slot] % DB_NDST] : "--"); break;
    case P_MTX * 4 + 2: {
        int32_t a = S.m_amt[S.slot];
        char *o = val;
        if (a > 0) *o++ = '+'; else if (a < 0) *o++ = '-';
        put_u(o, (uint32_t)(a < 0 ? -a : a));
        break;
    }
    case P_MTX * 4 + 3: put_s(val, SRC_NAME[S.m_via[S.slot] % DB_NSRC]); break;
    case P_LFO * 4 + 0: case P_LFO * 4 + 2: {
        uint32_t l = knob / 2u;
        if (S.lfo_sync >> l & 1u) { put_s(val, LFO_BEATS_NAME[lfo_div(l)]); put_s(sub, "SYNC"); }
        else { put_hz(val, lfo_hz(l)); put_s(sub, "LIBRE"); }
        break;
    }
    case P_LFO * 4 + 1: case P_LFO * 4 + 3: {
        float pos = S.lfo_shape[knob / 2u] * 4.0f;
        put_s(val, SHAPE_NAME[(uint32_t)(pos + 0.5f) > 4u ? 4u : (uint32_t)(pos + 0.5f)]);   /* (its sub row: the shape, drawn) */
        break;
    }
    case P_SRC * 4 + 0: put_hz(val, alea_hz()); put_s(sub, "MARCHE"); break;
    case P_SRC * 4 + 1: { char *o = put_s(val, "R "); put_f(o, chaos_r(), 2); put_s(sub, chaos_r() < 3.57f ? "CYCLES" : "CHAOS"); break; }
    case P_SRC * 4 + 2: put_s(put_u(val, TIDES[S.tide_i % 6u]), " MES"); put_s(sub, "MAREE"); break;
    case P_SRC * 4 + 3: put_s(val, SYNC_NAME[S.lfo_sync & 3u]); put_s(sub, "LFO"); break;
    }
}

/* ---- messages over the page line ---- */
static char msg[32];
static uint32_t msg_until, msg_seq;
static void say(const char *a, const char *b)
{
    char *o = put_s(msg, a);
    if (b) { *o++ = ' '; put_s(o, b); }
    msg_until = H->ms() + 1500u;
    msg_seq++;
}

/* ---- keys and buttons ---- */
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static uint32_t dirty;                          /* the page's values changed */

static void key(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < 16; i++)
        if (WHITE[i] == k) {                    /* off -> on -> accent -> off */
            uint16_t b = (uint16_t)(1u << i);
            if (!(S.step_on & b)) S.step_on |= b;
            else if (!(S.step_acc & b)) S.step_acc |= b;
            else { S.step_on &= (uint16_t)~b; S.step_acc &= (uint16_t)~b; }
            push();
            return;
        }
    for (i = 0; i < 11; i++)
        if (BLACK[i] == k) {
            if (i < 8) S.bits ^= (uint8_t)(1u << i);
            else { uint32_t o = i - 8u; S.mode[o] = (uint8_t)((S.mode[o] + 1u) % 3u); dirty = 1; }
            push();
            return;
        }
}

static void rot16(int dir)
{
    if (dir > 0) {
        S.step_on = (uint16_t)(S.step_on << 1 | S.step_on >> 15);
        S.step_acc = (uint16_t)(S.step_acc << 1 | S.step_acc >> 15);
    } else {
        S.step_on = (uint16_t)(S.step_on >> 1 | S.step_on << 15);
        S.step_acc = (uint16_t)(S.step_acc >> 1 | S.step_acc << 15);
    }
}

static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: key(id); break;
    case HB_EV_ENC:
        if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) turn(S.page, id - HB_ENC_KNOB1, arg);
        else if (id == HB_ENC_SELECT) S.bpm = (uint8_t)clampi((int32_t)S.bpm + arg, 80, 170);
        else if (id == HB_ENC_ALGORITHM) S.page = (uint8_t)((S.page + NPAGE + (arg > 0 ? 1 : NPAGE - 1)) % NPAGE);
        else if (id == HB_ENC_PRESETS) {
            S.preset = (uint8_t)((S.preset + NPRE + (arg > 0 ? 1 : NPRE - 1)) % NPRE);
            apply_preset(S.preset);
            if (playing) db_reset(&E);
            say("PRESET", PRE_NAME[S.preset]);
        }
        dirty = 1;
        push();
        break;
    case HB_EV_BTN_DOWN:
        switch (id) {
        case HB_BTN_PLAY: if (playing) stop(); else start(); break;
        case HB_BTN_REC: S.vca_on = !S.vca_on; say("SEQUENCE", S.vca_on ? "ON" : "OFF"); break;
        case HB_BTN_ARP:                        /* the KICK page; on it, the kick on / off */
            if (S.page != P_KCK) S.page = P_KCK;
            else { S.kick_on = !S.kick_on; say("KICK 4/4", S.kick_on ? "ON" : "OFF"); }
            break;
        case HB_BTN_OCT_DOWN: if (S.page == P_MTX) S.slot = (uint8_t)((S.slot + DB_SLOTS - 1u) % DB_SLOTS); else rot16(-1); break;
        case HB_BTN_OCT_UP: if (S.page == P_MTX) S.slot = (uint8_t)((S.slot + 1u) % DB_SLOTS); else rot16(1); break;
        case HB_BTN_SEL: {                      /* the panel says SCL */
            uint32_t k;
            for (k = 0; k < 3; k++) S.pot[k] = (float)(H->rand() & 0xFFFFu) * (1.0f / 65535.0f);
            S.bits = (uint8_t)H->rand();
            say("TOUT AU HASARD", 0);
            break;
        }
        case HB_BTN_SAVE: H->save(&S, sizeof S); say("ENREGISTRE", 0); break;
        case HB_BTN_EDIT: S.page = P_OSC; break;
        case HB_BTN_GLO: S.page = P_MIX; break;
        case HB_BTN_SEQ: S.page = P_SEQ; break;
        case HB_BTN_ENV: S.page = P_FLT; break;
        case HB_BTN_LFO:                        /* the modulation pages in turn */
            S.page = S.page == P_MTX ? P_LFO : S.page == P_LFO ? P_SRC : S.page == P_SRC ? P_MOD : P_MTX;
            break;
        case HB_BTN_FX: S.page = P_DLY; break;
        default: return;
        }
        dirty = 1;
        push();
        break;
    default: break;
    }
}

/* ---- the screen ---- */
#define C_BG 0x0000u
#define C_DIM HB_RGB(90, 120, 105)
#define C_SILK HB_RGB(233, 242, 228)
#define C_CU HB_RGB(217, 164, 65)
#define C_ACC HB_RGB(242, 209, 74)
#define C_HOT HB_RGB(255, 90, 61)
#define C_PCB HB_RGB(18, 53, 38)
#define C_LINE HB_RGB(43, 96, 72)
#define C_SCOPE HB_RGB(125, 255, 176)

#define Y_HEAD 26
#define Y_SCOPE 46
#define H_SCOPE 60
#define Y_MUX 110
#define Y_STEPS 132
#define Y_OSC 150
#define Y_PAGE 170
#define Y_LBL 188
#define Y_VAL 206
#define Y_SUB 223

static struct {
    uint32_t preset, bpm, playing, bits, act, step_on, step_acc, step, modes, page, msg_seq, msg_on, vca, kick, drift;
    char val[4][16], sub[4][16];
    uint32_t scope_ms;
    uint8_t led[48];
} drawn;

static void led(uint32_t id, uint32_t on)
{
    if (id < 48u && drawn.led[id] == (uint8_t)(on + 1u)) return;
    if (id < 48u) drawn.led[id] = (uint8_t)(on + 1u);
    H->led(id, on);
}

static void draw_head(void)
{
    char s[24], *o;
    H->text(4, Y_HEAD, 116, 0, PRE_SHORT[S.preset], C_SILK, 0);
    o = put_u(s, S.bpm);
    put_s(o, " BPM");
    H->text(124, Y_HEAD, 80, 0, s, C_CU, 0);
    H->text(204, Y_HEAD, 34, 0, playing ? ">" : "||", playing ? C_HOT : C_DIM, 1);
}

static void draw_mux(uint32_t act)
{
    uint32_t i;
    H->cv_begin(240, 20, C_BG);
    for (i = 0; i < 8; i++) {
        int32_t x = (int32_t)i * 30;
        uint32_t on = S.bits >> i & 1u;
        uint16_t bg = i == act && playing ? C_HOT : on ? C_PCB : C_BG;
        char t[3] = {(char)('0' + on), 0, 0};
        H->cv_rect(x + 1, 0, 28, 20, bg);
        H->cv_line(x + 1, 19, x + 28, 19, on ? C_CU : C_LINE);
        H->cv_text(x + 10, 2, 0, t, on ? C_SILK : C_DIM);
    }
    H->cv_blit(0, Y_MUX);
}

static void draw_steps(int32_t ph)
{
    uint32_t i;
    H->cv_begin(240, 14, C_BG);
    for (i = 0; i < 16; i++) {
        int32_t x = (int32_t)i * 15;
        uint32_t on = S.step_on >> i & 1u, acc = S.step_acc >> i & 1u;
        uint16_t c = on ? (acc ? C_HOT : C_ACC) : (i % 4u == 0u ? C_LINE : C_PCB);
        H->cv_rect(x + 1, 1, 13, 12, c);
        if ((int32_t)i == ph) {
            H->cv_line(x, 0, x + 14, 0, C_SILK); H->cv_line(x, 13, x + 14, 13, C_SILK);
            H->cv_line(x, 0, x, 13, C_SILK); H->cv_line(x + 14, 0, x + 14, 13, C_SILK);
        }
    }
    H->cv_blit(0, Y_STEPS);
}

static void draw_osc(void)
{
    static const char *const MN[3] = {"AUD", "SYN", "LEN"};
    char s[40], *o = s;
    uint32_t k;
    for (k = 0; k < 3; k++) {
        o = put_u(o, k + 1u); *o++ = ':'; o = put_s(o, MN[S.mode[k]]); *o++ = ' ';
    }
    o = put_s(o, S.vca_on ? "SEQ" : "---"); *o++ = ' ';
    put_s(o, S.kick_on ? "KICK" : "----");
    H->text(4, Y_OSC, 236, 0, s, C_DIM, 0);
}

static void draw_page_title(void)
{
    char s[40];
    if (msg_until && (int32_t)(H->ms() - msg_until) < 0) { H->text(0, Y_PAGE, 240, 0, msg, C_ACC, 1); return; }
    put_s(s, PAGE_NAME[S.page]);
    if (S.page == P_FLT) { char *o = put_s(s, "FILTRE "); put_s(o, FM_NAME[S.fmode]); }
    if (S.page == P_KCK) { char *o = put_s(s, "KICK 4/4 "); put_s(o, S.kick_on ? "ON" : "OFF  (ARP: ON)"); }
    if (S.page == P_MTX) { char *o = put_s(s, "MATRICE "); o = put_u(o, S.slot + 1u); put_s(o, "/8  OCT-/+"); }
    H->fill(0, Y_PAGE, 240, 16, C_BG);
    H->text(0, Y_PAGE, 240, 0, s, C_CU, 1);
}

static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static void draw_values(uint32_t full)
{
    uint32_t k;
    for (k = 0; k < 4; k++) {
        char v[16], sb[16];
        int32_t x = (int32_t)k * 60;
        fmt(S.page, k, v, sb);
        if (full || !same(v, drawn.val[k])) { H->text(x, Y_VAL, 60, 0, v, C_SILK, 1); put_s(drawn.val[k], v); }
        if (full || !same(sb, drawn.sub[k])) { H->text(x, Y_SUB, 60, 0, sb, C_ACC, 1); put_s(drawn.sub[k], sb); }
        if (full) H->text(x, Y_LBL, 60, 0, LABEL[S.page][k], C_DIM, 1);
    }
}

static void draw_scope(void)
{
    uint32_t w = E.scope_w, i, start = 0;
    int32_t prev = 0;
    /* a trigger: the last rising zero crossing that leaves 160 points */
    for (i = 0; i < 90u; i++) {
        int8_t a = E.scope[(w - 161u - i) & 255u], b = E.scope[(w - 160u - i) & 255u];
        if (a < 0 && b >= 0) { start = w - 160u - i; break; }
    }
    if (!start) start = w - 160u;
    H->cv_begin(240, H_SCOPE, C_BG);
    H->cv_line(0, H_SCOPE / 2, 239, H_SCOPE / 2, C_PCB);
    for (i = 0; i < 160u; i++) {
        int32_t v = playing ? E.scope[(start + i) & 255u] : 0, y = H_SCOPE / 2 - clampi(v * (H_SCOPE - 4) / 127, -(H_SCOPE / 2 - 2), H_SCOPE / 2 - 2), x = (int32_t)(i * 3u / 2u);
        if (i) H->cv_line(x - 1, prev, x, y, C_SCOPE);
        prev = y;
    }
    H->cv_blit(0, Y_SCOPE);
}

/* the live part of the modulation pages, in the sub row: the matrix's bars, the LFOs' shapes */
static void bar(int32_t x0, int32_t w, float v, int bip, uint16_t c)
{
    int32_t mid = bip ? x0 + w / 2 : x0, len;
    float a = v < 0.0f ? -v : v;
    if (a > 1.0f) a = 1.0f;
    len = (int32_t)(a * (float)(bip ? w / 2 : w));
    H->cv_rect(x0, 6, w, 3, C_PCB);
    if (v >= 0.0f) H->cv_rect(mid, 3, len, 9, c); else H->cv_rect(mid - len, 3, len, 9, c);
    if (bip) H->cv_line(mid, 1, mid, 13, C_LINE);
}

static void draw_live(void)
{
    uint32_t sl = S.slot, s = S.m_src[sl] % DB_NSRC, via = S.m_via[sl] % DB_NSRC;
    if (S.page == P_MTX) {
        float vw = via ? E.src_now[via] : 1.0f;
        if (via && via != DB_S_SEQ && via != DB_S_KICK) vw = (vw + 1.0f) * 0.5f;
        H->cv_begin(240, 15, C_BG);
        if (s) {
            bar(4, 52, E.src_now[s], s != DB_S_SEQ && s != DB_S_KICK, C_ACC);
            bar(64, 52, E.dst_now[S.m_dst[sl] % DB_NDST], 1, C_HOT);
        }
        bar(124, 52, (float)S.m_amt[sl] * 0.01f, 1, C_CU);
        if (via) bar(184, 52, vw, 0, C_SCOPE);
        H->cv_blit(0, Y_SUB);
    } else if (S.page == P_LFO) {
        uint32_t l;
        for (l = 0; l < 2; l++) {               /* the shape over one cycle, and where it is now */
            int32_t i, prev = 0, x0 = 60 + 120 * (int32_t)l;
            float ph = E.lph[l];
            H->cv_begin(56, 15, C_BG);
            for (i = 0; i < 56; i++) {
                float v = db_lfo_shape((float)i / 56.0f, S.lfo_shape[l], 0.6f - 1.2f * (float)((i * 7) % 5) / 4.0f);
                int32_t y = 7 - (int32_t)(v * 6.0f);
                if (i) H->cv_line(i - 1, prev, i, y, C_CU);
                prev = y;
            }
            i = (int32_t)(ph * 56.0f);
            H->cv_rect(i - 1, 0, 3, 15, C_HOT);
            H->cv_blit(x0 + 2, Y_SUB);
        }
    }
}

static void draw(uint32_t full)
{
    uint32_t i, act = 0, best = 0, modes, msg_on;
    int32_t ph = playing && S.vca_on ? E.step_now : -1;
    if (full) {
        H->fill(0, HB_TOP, 240, 240 - HB_TOP, C_BG);
        drawn.page = 0xFFu;
    }
    /* the mux address heard most since last time */
    for (i = 0; i < 8; i++) { uint32_t h = E.hist[i]; if (h > best) { best = h; act = i; } E.hist[i] = 0; }
    if (!best) act = drawn.act;
    if (full || drawn.bpm != S.bpm || drawn.playing != playing || drawn.preset != S.preset) { draw_head(); drawn.bpm = S.bpm; drawn.playing = playing; drawn.preset = S.preset; }
    if (full || drawn.bits != S.bits || drawn.act != act || drawn.playing != playing) { draw_mux(act); drawn.bits = S.bits; drawn.act = act; }
    if (full || drawn.step_on != S.step_on || drawn.step_acc != S.step_acc || drawn.step != (uint32_t)ph) {
        draw_steps(ph); drawn.step_on = S.step_on; drawn.step_acc = S.step_acc; drawn.step = (uint32_t)ph;
    }
    modes = (uint32_t)S.mode[0] | (uint32_t)S.mode[1] << 2 | (uint32_t)S.mode[2] << 4;
    if (full || drawn.modes != modes || drawn.vca != S.vca_on || drawn.kick != S.kick_on) {
        draw_osc(); drawn.modes = modes; drawn.vca = S.vca_on; drawn.kick = S.kick_on;
    }
    msg_on = msg_until && (int32_t)(H->ms() - msg_until) < 0;
    if (full || drawn.page != S.page || drawn.msg_seq != msg_seq || drawn.msg_on != msg_on || (dirty && (S.page == P_FLT || S.page == P_KCK || S.page == P_MTX))) {
        uint32_t pfull = full || drawn.page != S.page;
        draw_page_title();
        draw_values(pfull);
        drawn.page = S.page; drawn.msg_seq = msg_seq; drawn.msg_on = msg_on;
    } else if (dirty) draw_values(0);
    dirty = 0;
    if (full || (int32_t)(H->ms() - drawn.scope_ms) >= 40) { draw_scope(); draw_live(); drawn.scope_ms = H->ms(); }

    /* LEDs: steps (glow on, lit accent, the playhead off), D0..D7, the modes, the buttons */
    for (i = 0; i < 16; i++) {
        uint32_t on = S.step_on >> i & 1u, acc = S.step_acc >> i & 1u, l = on ? (acc ? 1u : 2u) : 0u;
        if ((int32_t)i == ph) l = on ? 0u : 1u;
        led(HB_LED_KEY(WHITE[i]), l);
    }
    for (i = 0; i < 8; i++) led(HB_LED_KEY(BLACK[i]), S.bits >> i & 1u);
    for (i = 0; i < 3; i++) led(HB_LED_KEY(BLACK[8 + i]), S.mode[i] == M_SYNC ? 1u : S.mode[i] == M_SLOW ? 2u : 0u);
    led(HB_BTN_PLAY, playing);
    led(HB_BTN_REC, S.vca_on);
    led(HB_BTN_ARP, S.kick_on);
    led(HB_BTN_EDIT, S.page == P_OSC);
    led(HB_BTN_GLO, S.page == P_MIX);
    led(HB_BTN_SEQ, S.page == P_SEQ);
    led(HB_BTN_ENV, S.page == P_FLT);
    led(HB_BTN_LFO, S.page == P_MOD || S.page == P_MTX || S.page == P_LFO || S.page == P_SRC);
    led(HB_BTN_FX, S.page == P_DLY);
}

/* ---- the module ---- */
static int init(const hb_host_t *h)
{
    uint32_t i;
    H = h;
    db_init(&E, H->rand() | 1u);
    if (H->load(&S, sizeof S) != 0 || S.magic != ST_MAGIC) defaults();
    if (S.page >= NPAGE) S.page = 0;
    if (S.preset >= NPRE) S.preset = 0;
    for (i = 0; i < 48u; i++) drawn.led[i] = 0;
    playing = 0; gate = 0.0f;
    push();
    db_snap(&E);
    H->log("dronebox: ready");
    return 0;
}

static void release(void) { playing = 0; gate = 0.0f; }

static void note(uint32_t ch, uint32_t key_, uint32_t vel) { (void)ch; (void)key_; (void)vel; }

static void cc(uint32_t ch, uint32_t num, uint32_t val)
{
    (void)ch; (void)val;
    if (num == 123u) stop();
}

HB_DESC = {HB_ABI, "DRONEBOX", init, release, note, cc, render, ui, draw, 0, 0, HB_F_PANEL, 0};
