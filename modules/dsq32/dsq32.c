/* SPDX-License-Identifier: GPL-3.0-only */
/* DSQ-32 for fm1-dock: the module (the FM-1's panel, screen and LEDs around dsq_engine.c).
 *
 * The panel:
 *   white keys       the 16 steps of the page shown (OCT- / OCT+ : steps 1-16 / 17-32); a tap
 *                    turns the step of the selected row on or off; held, KNOB 1 sets its morph
 *   black keys 1-8   select the row: BD SD CH OH T1 T2 CR ACC (also ALGORITHM)
 *   black key 9      sounds the selected row's voice; black keys 10, 11: step page 1-16 / 17-32
 *   SEQ  EDIT  GLO  FX   the pages (press again for the next page); KNOB 1-4 edit what they show
 *   PLAY play / stop   REC manual morph   SCL mute the row   LFO copy steps 1-16 to 17-32
 *   ENV  random sound for the row's voice (GLO page 2, KNOB 3: how far); black key 9 held + ENV: undo
 *   SAVE keep the pattern in the preset's user slot
 *   SELECT tempo       PRESETS the pattern (NI's, the artists' with their tempo, this port's); on the EDIT page, the row's sound (12 a track: house, techno,
 *                      ambient, industrial; black key 9 held + ENV undoes it too)
 * MIDI: General MIDI drum notes sound the voices; the clock (F8, start, stop) drives the sequencer. */
#include "hb_module.h"
#include "dsq_engine.h"
#include "dsq_presets_own.h"
#include "dsq_sounds.h"
#include "dsq_presets_artist.h"
#if defined(__has_include) && !defined(DSQ_NO_FACTORY)
#if __has_include("dsq32_presets.h")
#include "dsq32_presets.h"
#endif
#endif

static const hb_host_t *H;

/* ---------------------------------------------------------------- small helpers (no libc) */

static void bcopy8(void *d, const void *s, uint32_t n)
{
    uint8_t *a = (uint8_t *)d;
    const uint8_t *b = (const uint8_t *)s;
    while (n--) *a++ = *b++;
}

static void bzero8(void *d, uint32_t n)
{
    uint8_t *a = (uint8_t *)d;
    while (n--) *a++ = 0;
}

static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }

static char *put_u(char *p, uint32_t v)
{
    char t[12];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

/* a value in hundredths with d decimals (d 0..2) */
static char *put_fix(char *p, int32_t v100, int d)
{
    if (v100 < 0) { *p++ = '-'; v100 = -v100; }
    if (d == 0) return put_u(p, (uint32_t)(v100 + 50) / 100u);
    if (d == 1) v100 = (v100 + 5) / 10 * 10;
    p = put_u(p, (uint32_t)v100 / 100u);
    *p++ = '.';
    uint32_t f = (uint32_t)v100 % 100u;
    *p++ = (char)('0' + f / 10u);
    if (d == 2) *p++ = (char)('0' + f % 10u);
    *p = 0;
    return p;
}

static void fmt_val(char *b, uint32_t id)
{
    int32_t v = dsq_v100(id);
    switch (PDESC[id].fmt) {
    case F_INT: put_fix(b, v, 0); break;
    case F_D1: put_fix(b, v, 1); break;
    case F_D2: put_fix(b, v, 2); break;
    case F_DB: if (v <= -6000) put_s(b, "OFF"); else put_fix(b, v, 1); break;
    case F_PAN:
        if (v > -2 && v < 2) put_s(b, "C");
        else { b[0] = v < 0 ? 'L' : 'R'; put_u(b + 1, (uint32_t)(v < 0 ? -v : v)); }
        break;
    default: put_s(b, v ? "ON" : "OFF"); break;
    }
}

/* ---------------------------------------------------------------- presets */

/* the list: NI's snapshots (init + Rob Acid's 29; without them, this port's init), the artists' presets, then
 * this port's own three */
#ifdef DSQ_HAVE_FACTORY
#define N_NI DSQ_NFACTORY
#else
#define N_NI 1u
#endif
#define NPRESET (N_NI + DSQ_NARTIST + DSQ_NOWN - 1u)
#define K_START (N_NI > 4u ? 4u : N_NI + DSQ_NARTIST + 1u)   /* electro 01, or this port's electro */

/* the user bank: the edited presets, up to UB_N of them, each with the list's index it replaces */
#define UB_N 36u
#define USER_MAGIC (0x44535134u ^ ((uint32_t)NPARAM << 20) ^ ((uint32_t)sizeof(dsq_preset_t) << 8))
typedef struct { uint32_t magic, n; uint8_t idx[UB_N]; dsq_preset_t slot[UB_N]; } user_bank_t;
typedef char ub_fits_a_bank[sizeof(user_bank_t) <= HB_BANK_MAX ? 1 : -1];
static user_bank_t ub;

static int ub_find(uint32_t k)
{
    if (ub.magic != USER_MAGIC) return -1;
    for (uint32_t i = 0; i < ub.n && i < UB_N; i++) if (ub.idx[i] == k) return (int)i;
    return -1;
}

typedef struct { uint32_t magic; uint8_t preset, bpm, page, row, out_db, rnd_pct, pad[2]; } settings_t;
#define SET_MAGIC 0x44535132u

static void preset_factory(uint32_t k, dsq_preset_t *o)
{
    uint32_t own;
#ifdef DSQ_HAVE_FACTORY
    if (k < N_NI) { bcopy8(o, &DSQ_FACTORY[k], sizeof *o); return; }
#endif
    if (k < N_NI) own = 0;                                  /* this port's init (without NI's snapshots) */
    else if (k < N_NI + DSQ_NARTIST) { bcopy8(o, &DSQ_ARTIST[k - N_NI], sizeof *o); return; }
    else own = k - N_NI - DSQ_NARTIST + 1u;                 /* this port's own, after its init */
    const dsq_own_t *s = &DSQ_OWN[own];
    bzero8(o, sizeof *o);
    for (uint32_t i = 0; i < NPARAM; i++) o->p[i] = PDESC[i].def;
    o->p[P_S_END] = (uint8_t)(s->end - 1u);
    for (uint32_t i = 0; i < 8; i++) o->grid[i] = s->grid[i];
    for (uint32_t i = 0; i < NSTEP; i++) o->morph[i] = s->morph[i];
    for (uint32_t i = 0; i < 15 && s->name[i]; i++) o->name[i] = s->name[i];
}

static int bank_ok(void) { return H->size >= __builtin_offsetof(hb_host_t, bank_save) + sizeof(void *) && H->bank_load; }

/* ---------------------------------------------------------------- UI state */

enum { PG_SEQ, PG_SEQ2, PG_EDIT, PG_MIX, PG_MIX2, PG_FX, PG_FX2 };
enum { D_TOP = 1, D_GRID = 2, D_KNOBS = 4, D_MSG = 8, D_ALL = 15 };
#define MORPH_HELD (-2)
#define K_OUT (-3)                     /* the output gain (a setting, not in the pattern) */
#define K_RND (-4)                     /* how far ENV's random goes, 10..100 % */

static uint32_t page, edit_sub, row, voice, spage, preset_i, bpm = 128;
static uint32_t held, pending, dirty, last_ticks, save_at, msg_until, last_top;
static uint32_t out_db = DSQ_OUT_DEF, rnd_pct = 50, aud_held, rnd_seed = 0x2545F491u;
static uint8_t undo_p[24], undo_n, undo_v = 0xFF;
static uint8_t snd_sel[NVOICE] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, snd_mod[NVOICE];
static char msg[40];
static uint8_t led_st[41];

static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static const char *const ROW_L[8] = {"BASSDRUM", "SNARE", "CLOSED HH", "OPEN HH", "TOM 1", "TOM 2", "CRASH", "ACCENT"};
static const uint16_t ROW_C[8] = {HB_RGB(255, 70, 50), HB_RGB(255, 150, 40), HB_RGB(250, 225, 60), HB_RGB(180, 230, 70),
                                  HB_RGB(60, 210, 220), HB_RGB(80, 130, 255), HB_RGB(190, 110, 255), HB_RGB(255, 255, 255)};
#define C_BG HB_RGB(0, 0, 0)
#define C_DIM HB_RGB(40, 40, 44)
#define C_DIM2 HB_RGB(62, 62, 70)
#define C_TXT HB_RGB(235, 235, 235)
#define C_SUB HB_RGB(150, 150, 160)
#define C_ACC HB_RGB(242, 209, 74)

static int white_of(uint32_t k) { for (int i = 0; i < 16; i++) if (WHITE[i] == k) return i; return -1; }
static int black_of(uint32_t k) { for (int i = 0; i < 11; i++) if (BLACK[i] == k) return i; return -1; }

static void set_msg(const char *s, uint32_t ms)
{
    char *p = msg;
    while (*s && p < msg + sizeof msg - 1) *p++ = *s++;
    *p = 0;
    msg_until = H->ms() + ms;
    dirty |= D_MSG;
}

static void later_save(void) { save_at = H->ms() + 2000u; }

static void load_preset(uint32_t k)
{
    dsq_preset_t tmp;
    int u = ub_find(k);
    if (u >= 0) bcopy8(&tmp, &ub.slot[u], sizeof tmp);
    else preset_factory(k, &tmp);
    if (tmp.bpm >= 40 && !dsq_ext()) { bpm = tmp.bpm; dsq_tempo(bpm); }   /* a preset with its tempo */
    dsq_preset(&tmp);
    for (uint32_t v = 0; v < NVOICE; v++) snd_sel[v] = 0xFF;
    preset_i = k;
    dirty = D_ALL;
    later_save();
}

static void save_user(void)
{
    if (!bank_ok()) { set_msg("NO BANK", 1500); return; }
    if (ub.magic != USER_MAGIC) { bzero8(&ub, sizeof ub); ub.magic = USER_MAGIC; }
    int u = ub_find(preset_i);
    if (u < 0) {
        if (ub.n >= UB_N) { set_msg("BANK FULL (36 EDITED)", 1500); return; }
        u = (int)ub.n++;
        ub.idx[u] = (uint8_t)preset_i;
    }
    dsq_cur.bpm = (uint8_t)bpm;                 /* kept with its tempo */
    bcopy8(&ub.slot[u], &dsq_cur, sizeof dsq_cur);
    set_msg(H->bank_save(&ub, sizeof ub) == 0 ? "SAVED" : "SAVE FAILED", 1500);
    dirty |= D_TOP;
}

/* what KNOB k edits on this page: a parameter, -1 nothing, MORPH_HELD the held steps' morph */
static int32_t knob_param(uint32_t k)
{
    switch (page) {
    case PG_SEQ: {
        static const uint8_t S[4] = {P_S_ST, P_S_END, P_S_SHFL, P_S_MRPH};
        if (held) return k == 0 ? MORPH_HELD : -1;
        return S[k];
    }
    case PG_SEQ2:
        if (k == 0) return P_S_LO;
        if (k == 1) return P_S_HI;
        if (k == 2) return P_S_MAN;
        return row < NVOICE ? (int32_t)(P_S_ON_BD + row) : -1;
    case PG_EDIT: {
        uint32_t i = edit_sub * 4u + k;
        return i < GRP_N[voice] ? GRP[voice][i] : -1;
    }
    case PG_MIX:
        if (k == 0) return (int32_t)(P_LV_BD + voice);
        if (k == 1) return (int32_t)(P_PAN_BD + voice);
        if (k == 2) return (int32_t)(P_FX_BD + voice);
        return P_MSTR;
    case PG_MIX2: return k == 0 ? P_TUNE : (k == 1 ? K_OUT : (k == 2 ? K_RND : -1));
    case PG_FX: { static const uint8_t F[4] = {P_D_IN, P_D_FB, P_D_STEPS, P_D_EFF}; return F[k]; }
    default: { static const uint8_t F[4] = {P_D_PAN, P_D_OUT, P_D_43, P_D_ON}; return F[k]; }
    }
}

static void select_row(uint32_t r)
{
    row = r & 7u;
    if (row < NVOICE) voice = row;
    if (page == PG_EDIT && edit_sub * 4u >= GRP_N[voice]) edit_sub = 0;
    dirty = D_ALL;
}

static void step_info(void)
{
    char b[40], *p = b;
    for (int i = 0; i < 16; i++)
        if ((held >> i) & 1u) {
            uint32_t s = spage * 16u + (uint32_t)i;
            p = put_s(p, "STEP ");
            p = put_u(p, s + 1u);
            p = put_s(p, "  MORPH ");
            put_fix(p, dsq_cur.morph[s], 2);
            break;
        }
    set_msg(b, 1200);
}

static void audition(uint32_t vel)
{
    if (row < NVOICE) dsq_hit(row, vel ? vel : 100u);
    else dsq_hit(voice, 127);
}

/* ---------------------------------------------------------------- random sounds */

static void keep_undo(uint32_t v)
{
    undo_n = GRP_N[v];
    undo_v = (uint8_t)v;
    for (uint32_t i = 0; i < undo_n; i++) undo_p[i] = dsq_cur.p[GRP[v][i]];
}

/* the track sounds: PRESETS on the EDIT page steps through the row's 12 */
static void sound_step(uint32_t v, int32_t d)
{
    int32_t n = SND_N[v], k = snd_sel[v] == 0xFF ? (d > 0 ? -1 : 0) : snd_sel[v];
    k = ((k + d) % n + n) % n;
    keep_undo(v);
    const dsq_sound_t *s = &SND[v][k];
    for (uint32_t i = 0; i < GRP_N[v]; i++) dsq_cur.p[GRP[v][i]] = s->p[i];
    snd_sel[v] = (uint8_t)k;
    snd_mod[v] = 0;
    char b[40], *p = put_s(b, SND_GENRE[s->genre]);
    p = put_s(p, " ");
    p = put_s(p, s->name);
    p = put_s(p, "  ");
    p = put_u(p, (uint32_t)k + 1u);
    p = put_s(p, "/");
    put_u(p, (uint32_t)n);
    set_msg(b, 1500);
    dsq_hit(v, 110);
    dirty |= D_KNOBS;
}

static uint32_t rnd_next(void)
{
    uint32_t x = rnd_seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return rnd_seed = x;
}

/* a value in 0..n: each parameter of the voice moves at most rnd_pct % of its range from where it is (100 %: anywhere);
 * an on/off one flips with a chance of rnd_pct / 2 % */
static void randomize(uint32_t v)
{
    const uint8_t *g = GRP[v];
    rnd_seed ^= H->ms() * 0x9E3779B9u;          /* when it is pressed matters too */
    if (!rnd_seed) rnd_seed = 0x2545F491u;
    keep_undo(v);
    snd_mod[v] = 1;
    for (uint32_t i = 0; i < undo_n; i++) {
        uint32_t id = g[i], n = PDESC[id].n, r = rnd_next() >> 8;            /* r: 24 bits */
        int32_t x = dsq_cur.p[id];
        if (n == 1) { if ((r % 200u) < rnd_pct) x ^= 1; }
        else if (rnd_pct >= 100u) x = (int32_t)(r % (n + 1u));
        else {
            int32_t span = (int32_t)((n * rnd_pct + 50u) / 100u);
            x += (int32_t)(r % (uint32_t)(2 * span + 1)) - span;
            x = x < 0 ? 0 : (x > (int32_t)n ? (int32_t)n : x);
        }
        dsq_cur.p[id] = (uint8_t)x;
    }
    char b[40], *p = put_s(b, "RANDOM ");
    p = put_s(p, ROW_L[v]);
    p = put_s(p, " ");
    p = put_u(p, rnd_pct);
    put_s(p, "%");
    set_msg(b, 1500);
    dirty |= D_KNOBS;
}

static void undo_random(void)
{
    if (undo_v >= NVOICE) { set_msg("NOTHING TO UNDO", 1000); return; }
    for (uint32_t i = 0; i < undo_n; i++) dsq_cur.p[GRP[undo_v][i]] = undo_p[i];
    char b[40];
    put_s(put_s(b, "UNDO "), ROW_L[undo_v]);
    set_msg(b, 1200);
    voice = undo_v;
    snd_mod[undo_v] = 1;
    undo_v = 0xFF;
    dirty |= D_KNOBS;
}

/* ---------------------------------------------------------------- module entry points */

static int init(const hb_host_t *h)
{
    H = h;
    if (h->abi < HB_ABI) return 1;
    dsq_init();
    bzero8(&ub, sizeof ub);
    if (bank_ok() && (H->bank_load(&ub, sizeof ub) != 0 || ub.magic != USER_MAGIC)) bzero8(&ub, sizeof ub);
    settings_t st;
    uint32_t k = K_START, sbpm = 0;
    if (H->load(&st, sizeof st) == 0 && st.magic == SET_MAGIC) {
        if (st.preset < NPRESET) k = st.preset;
        if (st.bpm >= 40) sbpm = st.bpm;
        page = st.page <= PG_FX2 ? st.page : PG_SEQ;
        row = st.row & 7u;
        if (st.out_db <= 24) out_db = st.out_db;
        if (st.rnd_pct >= 10 && st.rnd_pct <= 100) rnd_pct = st.rnd_pct;
    }
    dsq_out_gain(out_db);
    rnd_seed ^= H->ms() * 0x9E3779B9u;
    dsq_tempo(bpm);
    load_preset(k);
    if (sbpm) { bpm = sbpm; dsq_tempo(bpm); }   /* the tempo it was left at */
    select_row(row);
    save_at = 0;
    for (uint32_t i = 0; i < sizeof led_st; i++) led_st[i] = 0xFF;
    return 0;
}

static void release(void) { dsq_play(0); }

static void render(int32_t *out, uint32_t n) { dsq_render(out, n); }

/* General MIDI drum notes, any channel */
static void note(uint32_t ch, uint32_t key, uint32_t vel)
{
    (void)ch;
    if (!vel) return;
    int v = -1;
    switch (key) {
    case 35: case 36: v = V_BD; break;
    case 37: case 38: case 39: case 40: v = V_SD; break;
    case 42: case 44: v = V_CH; break;
    case 46: v = V_OH; break;
    case 47: case 48: case 50: v = V_T1; break;
    case 41: case 43: case 45: v = V_T2; break;
    case 49: case 51: case 52: case 55: case 57: v = V_CR; break;
    }
    if (v >= 0) dsq_hit((uint32_t)v, vel);
}

static void cc(uint32_t ch, uint32_t num, uint32_t val) { (void)ch; (void)num; (void)val; }

/* every channel message, and (HB_F_MIDI_RT) the clock in the audio interrupt: queued for the engine */
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st >= 0xF8u) { dsq_midi_rt(st); return; }
    if ((st & 0xF0u) == 0x90u) note(st & 15u, d1, d2);
}

static void knob(uint32_t k, int32_t clicks)
{
    int32_t id = knob_param(k);
    if (id == MORPH_HELD) {
        for (int i = 0; i < 16; i++)
            if ((held >> i) & 1u) {
                uint32_t s = spage * 16u + (uint32_t)i;
                int32_t m = (int32_t)dsq_cur.morph[s] + clicks;
                dsq_cur.morph[s] = (uint8_t)(m < 0 ? 0 : (m > 100 ? 100 : m));
            }
        pending = 0;                 /* a step held to edit is not toggled on release */
        step_info();
        dirty |= D_GRID;
        return;
    }
    if (id == K_OUT) {
        int32_t v = (int32_t)out_db + clicks;
        out_db = (uint32_t)(v < 0 ? 0 : (v > 24 ? 24 : v));
        dsq_out_gain(out_db);
        dirty |= D_KNOBS | D_MSG; later_save();
        return;
    }
    if (id == K_RND) {
        int32_t v = (int32_t)rnd_pct + 10 * (clicks > 0 ? 1 : -1);
        rnd_pct = (uint32_t)(v < 10 ? 10 : (v > 100 ? 100 : v));
        dirty |= D_KNOBS | D_MSG; later_save();
        return;
    }
    if (id < 0) return;
    int32_t n = PDESC[id].n;
    if (n > 60 && (clicks > 1 || clicks < -1)) clicks *= 3;   /* faster on long ranges */
    int32_t v = (int32_t)dsq_cur.p[id] + clicks;
    dsq_cur.p[id] = (uint8_t)(v < 0 ? 0 : (v > n ? n : v));
    if (PDESC[id].group < NVOICE) { snd_mod[PDESC[id].group] = 1; dirty |= D_MSG; }
    dirty |= D_KNOBS;
    if (id == P_S_ST || id == P_S_END || id == P_S_MAN || (id >= P_S_ON_BD && id <= P_S_ON_CR)) dirty |= D_GRID;
}

static void button(uint32_t b)
{
    switch (b) {
    case HB_BTN_PLAY: dsq_play(!dsq_playing()); dirty |= D_TOP | D_GRID; break;
    case HB_BTN_SEQ: page = page == PG_SEQ ? PG_SEQ2 : PG_SEQ; dirty |= D_KNOBS | D_MSG; later_save(); break;
    case HB_BTN_EDIT:
        if (page == PG_EDIT) edit_sub = (edit_sub + 1u) * 4u < GRP_N[voice] ? edit_sub + 1u : 0u;
        else { page = PG_EDIT; edit_sub = 0; }
        dirty |= D_KNOBS | D_MSG; later_save();
        break;
    case HB_BTN_GLO: page = page == PG_MIX ? PG_MIX2 : PG_MIX; dirty |= D_KNOBS | D_MSG; later_save(); break;
    case HB_BTN_FX: page = page == PG_FX ? PG_FX2 : PG_FX; dirty |= D_KNOBS | D_MSG; later_save(); break;
    case HB_BTN_REC:
        dsq_cur.p[P_S_MAN] ^= 1u;
        set_msg(dsq_cur.p[P_S_MAN] ? "MANUAL MORPH" : "MORPH FROM STEPS", 1200);
        dirty |= D_KNOBS | D_GRID;
        break;
    case HB_BTN_SEL:
        if (row < NVOICE) {
            dsq_cur.p[P_S_ON_BD + row] ^= 1u;
            set_msg(dsq_cur.p[P_S_ON_BD + row] ? "ROW ON" : "ROW MUTED", 1000);
            dirty |= D_GRID | D_KNOBS;
        }
        break;
    case HB_BTN_LFO: {
        uint32_t g = dsq_cur.grid[row] & 0xFFFFu;
        dsq_cur.grid[row] = g | (g << 16);
        set_msg("COPIED 1-16 TO 17-32", 1200);
        dirty |= D_GRID;
        break;
    }
    case HB_BTN_ENV:
        if (aud_held) undo_random();
        else randomize(row < NVOICE ? row : voice);
        audition(0);
        break;
    case HB_BTN_SAVE: save_user(); break;
    case HB_BTN_OCT_DOWN: spage = 0; dirty |= D_GRID; break;
    case HB_BTN_OCT_UP: spage = 1; dirty |= D_GRID; break;
    case HB_BTN_ARP: spage ^= 1u; dirty |= D_GRID; break;
    default: break;
    }
}

static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    switch (HB_EV_KIND(ev)) {
    case HB_EV_BTN_DOWN: button(id); break;
    case HB_EV_ENC:
        if (id == HB_ENC_SELECT) {
            int32_t b = (int32_t)bpm + arg;
            bpm = (uint32_t)(b < 40 ? 40 : (b > 250 ? 250 : b));
            dsq_tempo(bpm);
            dirty |= D_TOP;
            later_save();
        } else if (id == HB_ENC_PRESETS && page == PG_EDIT) {
            sound_step(voice, arg > 0 ? 1 : -1);
        } else if (id == HB_ENC_PRESETS) {
            int32_t k = ((int32_t)preset_i + arg) % (int32_t)NPRESET;
            load_preset((uint32_t)(k < 0 ? k + (int32_t)NPRESET : k));
        } else if (id == HB_ENC_ALGORITHM) {
            select_row((uint32_t)((int32_t)row + arg + 8));
        } else if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) {
            knob(id - HB_ENC_KNOB1, arg);
        }
        break;
    case HB_EV_KEY_DOWN: {
        int w = white_of(id), b = black_of(id);
        if (w >= 0) { held |= 1u << w; pending |= 1u << w; step_info(); }
        else if (b >= 0 && b < 8) select_row((uint32_t)b);
        else if (b == 8) { aud_held = 1; audition((uint32_t)arg); }
        else if (b == 9 || b == 10) { spage = (uint32_t)(b - 9); dirty |= D_GRID; }
        if (held) dirty |= D_KNOBS;
        break;
    }
    case HB_EV_KEY_UP: {
        int w = white_of(id);
        if (black_of(id) == 8) aud_held = 0;
        if (w >= 0) {
            uint32_t bit = 1u << w;
            if (pending & bit) dsq_cur.grid[row] ^= 1u << (spage * 16u + (uint32_t)w);
            pending &= ~bit;
            held &= ~bit;
            dirty |= D_GRID | (held ? 0u : D_KNOBS);
        }
        break;
    }
    default: break;
    }
}

/* ---------------------------------------------------------------- the screen and the LEDs */

static void text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t center)
{
    H->text(x, y, w, big, s, fg, center);       /* the host clears the box */
}

static void draw_top(void)
{
    char b[40], *p = b;
    p = put_u(p, preset_i + 1u);
    p = put_s(p, " ");
    p = put_s(p, dsq_cur.name);
    if (ub_find(preset_i) >= 0) put_s(p, "*");
    text(4, 4, 160, 0, b, C_TXT, 0);
    if (dsq_ext()) { p = put_s(b, "EXT "); p = put_u(p, dsq_ext_bpm()); }
    else p = put_u(b, bpm);
    put_s(p, dsq_playing() ? " BPM >" : " BPM");
    text(164, 4, 72, 0, b, dsq_playing() ? C_ACC : C_SUB, 2);
}

static void draw_grid(void)
{
    uint32_t st = (uint32_t)dsq_v100(P_S_ST) / 100u, end = (uint32_t)dsq_v100(P_S_END) / 100u;
    uint32_t cur = dsq_step;
    H->cv_begin(240, 96, C_BG);
    H->cv_rect(16 + (int32_t)spage * 112, 88, 112, 1, C_DIM2);          /* the page the keys edit */
    if (dsq_playing()) H->cv_rect(15 + (int32_t)cur * 7, 0, 7, 88, HB_RGB(70, 70, 80));
    for (uint32_t r = 0; r < 8; r++) {
        int32_t y = (int32_t)r * 11;
        int muted = r < NVOICE && !dsq_cur.p[P_S_ON_BD + r];
        H->cv_rect(r == row ? 0 : 3, y + 2, r == row ? 12 : 6, r == row ? 7 : 5, muted ? C_DIM2 : ROW_C[r]);
        for (uint32_t s = 0; s < NSTEP; s++) {
            int32_t x = 16 + (int32_t)s * 7;
            int on = (dsq_cur.grid[r] >> s) & 1u;
            int in = s >= st && (s < end || st >= end);
            uint16_t c = on ? (muted ? C_SUB : ROW_C[r]) : (in ? C_DIM2 : C_DIM);
            if (on && !in) c = C_SUB;
            H->cv_rect(x, y + 1, 6, 9, c);
        }
    }
    for (uint32_t s = 0; s < NSTEP; s++) {             /* the morph lane */
        int32_t hgt = (int32_t)dsq_cur.morph[s] * 6 / 100;
        if (hgt) H->cv_rect(16 + (int32_t)s * 7, 95 - hgt, 6, hgt, dsq_cur.p[P_S_MAN] ? C_DIM2 : HB_RGB(80, 220, 255));
    }
    H->cv_blit(0, 28);
}

static void draw_knobs(void)
{
    static const char *const PG[7] = {"SEQUENCE", "ACCENT / ROW", "EDIT", "MIXER", "MIXER 2", "DELAY", "DELAY 2"};
    char b[40], *p = b;
    p = put_s(p, PG[page]);
    if (page == PG_EDIT) {
        p = put_s(p, " ");
        p = put_u(p, edit_sub + 1u);
        p = put_s(p, "/");
        put_u(p, (GRP_N[voice] + 3u) / 4u);
    }
    text(4, 132, 140, 0, b, C_ACC, 0);
    const char *who = (page == PG_EDIT || page == PG_MIX) ? ROW_L[voice] : ROW_L[row];
    text(144, 132, 92, 0, who, (page == PG_EDIT || page == PG_MIX) ? ROW_C[voice] : ROW_C[row], 2);
    for (uint32_t k = 0; k < 4; k++) {
        int32_t id = knob_param(k), x = (int32_t)k * 60;
        if (id == MORPH_HELD) { text(x, 158, 60, 0, "Morph", C_SUB, 1); text(x, 178, 60, 0, "step", C_TXT, 1); continue; }
        if (id == K_OUT || id == K_RND) {
            p = id == K_OUT ? put_s(b, "+") : b;
            p = put_u(p, id == K_OUT ? out_db : rnd_pct);
            put_s(p, id == K_OUT ? " dB" : " %");
            text(x, 158, 60, 0, id == K_OUT ? "Out" : "Random", C_SUB, 1);
            text(x, 178, 60, 0, b, C_TXT, 1);
            continue;
        }
        if (id < 0) { text(x, 158, 60, 0, "", C_SUB, 1); text(x, 178, 60, 0, "", C_TXT, 1); continue; }
        fmt_val(b, (uint32_t)id);
        text(x, 158, 60, 0, PDESC[id].label, C_SUB, 1);
        text(x, 178, 60, 0, b, C_TXT, 1);
    }
}

static void draw_msg(void)
{
    if (msg_until && (int32_t)(H->ms() - msg_until) < 0) { text(0, 214, 240, 0, msg, C_ACC, 1); return; }
    msg_until = 0;
    if (held) { text(0, 214, 240, 0, "KNOB 1: MORPH OF HELD STEPS", C_SUB, 1); return; }
    if (page != PG_EDIT) { text(0, 214, 240, 0, "", C_SUB, 1); return; }
    char b[40], *p = b;
    if (snd_sel[voice] == 0xFF) put_s(b, "PRESETS: TRACK SOUNDS");
    else {
        const dsq_sound_t *s = &SND[voice][snd_sel[voice]];
        p = put_s(p, SND_GENRE[s->genre]);
        p = put_s(p, " ");
        p = put_s(p, s->name);
        if (snd_mod[voice]) put_s(p, " *");
    }
    text(0, 214, 240, 0, b, C_SUB, 1);
}

static void led(uint32_t id, uint32_t v)
{
    if (led_st[id] != v) { led_st[id] = (uint8_t)v; H->led(id, v); }
}

static void draw_leds(void)
{
    uint32_t g = dsq_cur.grid[row] >> (spage * 16u), cur = dsq_step, play = (uint32_t)dsq_playing();
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t on = (g >> i) & 1u, v = on ? 1u : 0u;
        if (play && cur == spage * 16u + i) v = on ? 0u : 1u;          /* the playhead blinks it */
        led(HB_LED_KEY(WHITE[i]), v);
    }
    for (uint32_t i = 0; i < 11; i++) {
        uint32_t v = 2;
        if (i < 8) v = i == row ? 1u : ((i < NVOICE && !dsq_cur.p[P_S_ON_BD + i]) ? 0u : 2u);
        if (i == 9 || i == 10) v = spage == i - 9u ? 1u : 2u;
        led(HB_LED_KEY(BLACK[i]), v);
    }
    led(HB_BTN_PLAY, play);
    led(HB_BTN_SEQ, page <= PG_SEQ2 ? 1u : 2u);
    led(HB_BTN_EDIT, page == PG_EDIT ? 1u : 2u);
    led(HB_BTN_GLO, page == PG_MIX || page == PG_MIX2 ? 1u : 2u);
    led(HB_BTN_FX, page >= PG_FX ? 1u : 2u);
    led(HB_BTN_REC, dsq_cur.p[P_S_MAN] ? 1u : 2u);
    led(HB_BTN_SEL, row < NVOICE && !dsq_cur.p[P_S_ON_BD + row] ? 1u : 2u);
    led(HB_BTN_OCT_DOWN, spage == 0 ? 1u : 2u);
    led(HB_BTN_OCT_UP, spage == 1 ? 1u : 2u);
    led(HB_BTN_SAVE, 2);
    led(HB_BTN_ENV, 2);
    led(HB_BTN_LFO, 2);
    led(HB_BTN_ARP, 2);
}

static void draw(uint32_t full)
{
    if (full) { H->fill(0, 0, 240, 240, C_BG); dirty = D_ALL; for (uint32_t i = 0; i < sizeof led_st; i++) led_st[i] = 0xFF; }
    if (dsq_ticks != last_ticks) { last_ticks = dsq_ticks; dirty |= D_GRID; }
    uint32_t top = (uint32_t)dsq_ext() << 31 | (uint32_t)dsq_playing() << 30 | (dsq_ext() ? dsq_ext_bpm() : bpm);
    if (top != last_top) { last_top = top; dirty |= D_TOP | D_GRID; }
    if (msg_until && (int32_t)(H->ms() - msg_until) >= 0) dirty |= D_MSG;
    if (dirty & D_TOP) draw_top();
    if (dirty & D_GRID) draw_grid();
    if (dirty & D_KNOBS) draw_knobs();
    if (dirty & D_MSG) draw_msg();
    dirty = 0;
    draw_leds();
    if (save_at && (int32_t)(H->ms() - save_at) >= 0) {
        settings_t st = {SET_MAGIC, (uint8_t)preset_i, (uint8_t)bpm, (uint8_t)page, (uint8_t)row, (uint8_t)out_db,
                         (uint8_t)rnd_pct, {0, 0}};
        H->save(&st, sizeof st);
        save_at = 0;
    }
}

HB_DESC = {
    .abi = HB_ABI, .name = "DSQ-32", .init = init, .release = release, .note = note, .cc = cc, .render = render,
    .ui = ui, .draw = draw, .params = 0, .n_params = 0, .flags = HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT, .midi = midi,
};
