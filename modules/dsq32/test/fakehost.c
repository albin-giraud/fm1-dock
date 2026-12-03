/* SPDX-License-Identifier: GPL-3.0-only */
/* A fake fm1-dock host around the DSQ-32 module: the hb_host_t calls on a 240 x 240 framebuffer,
 * 41 LEDs and a 256-byte settings store, with the host's own fonts (firmware/gen/felucca_font.h, drawn as
 * firmware/src/gfx.c draws them). Built two ways:
 *   - for WebAssembly, with the fh_* exports the DRONEBOX emulator page drives (emu-core.js);
 *   - natively with -DNATIVE_TEST: a scripted session that writes screenshots and a WAV.
 * It tests the module's code (sound, screen, LEDs, panel), not the JieLi chip (timing, memory). */
#include <stdint.h>
#define HB_DESC const hb_module_t hb_module
#include "hb_module.h"
#include "../dsq_engine.c"
#include "../dsq32.c"
#ifndef NATIVE_TEST
#include "dsq_libc.c"                           /* what modules/lib/hb_lib.c gives a module */
#endif
typedef struct {                                /* firmware/src/gfx.c */
    uint8_t h, pad, first, last;
    const uint8_t *adv, *bw;
    const uint16_t *off;
    const uint8_t *data;
} felucca_font_t;
#include "felucca_font.h"

#ifdef __wasm__
#define EXPORT(n) __attribute__((export_name(#n)))
#else
#define EXPORT(n)
#endif

static uint16_t fb[240 * 240];
static uint8_t leds[64];
static uint8_t store[256];
static uint32_t store_n;
static uint32_t now_ms;
static int32_t audio[512];
static uint8_t bank[HB_BANK_MAX];
static uint32_t bank_n;

static uint32_t h_ms(void) { return now_ms; }
static uint32_t h_ticks(void) { return now_ms * 24000u; }
static void h_log(const char *s) { (void)s; }
static void h_log_u32(const char *s, uint32_t v) { (void)s; (void)v; }

static void put(uint16_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, uint16_t c)
{
    if (x >= 0 && y >= 0 && x < bw && y < bh) buf[y * bw + x] = c;
}

static void rect(uint16_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    for (int32_t j = y; j < y + h; j++)
        for (int32_t i = x; i < x + w; i++) put(buf, bw, bh, i, j, c);
}

static uint32_t glyph(const felucca_font_t *f, uint32_t ch)
{
    if (ch >= 'a' && ch <= 'z' && f->last < 'a') ch -= 32u;
    if (ch < f->first || ch > f->last || (ch >= 127u && ch < 160u)) ch = '?';
    return ch - f->first;
}

static int32_t str_w(const felucca_font_t *f, const char *s)
{
    int32_t w = 0;
    for (; *s; s++) w += f->adv[glyph(f, (uint8_t)*s)];
    return w;
}

static int32_t glyphs(uint16_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t fg)
{
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 7u) / 8u;
        const uint8_t *gd = f->data + f->off[gi];
        for (uint32_t gy = 0; gy < f->h; gy++)
            for (uint32_t gx = 0; gx < w; gx++)
                if (gd[gy * bpr + gx / 8u] >> (7u - (gx & 7u)) & 1u) put(buf, bw, bh, x - f->pad + (int32_t)gx, y + (int32_t)gy, fg);
        x += f->adv[gi];
    }
    return x;
}

static void h_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { rect(fb, 240, 240, x, y, w, h, c); }

static void h_text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t center)
{
    const felucca_font_t *f = big ? &FONT_L : &FONT_S;
    rect(fb, 240, 240, x, y, w, f->h, 0);
    int32_t tw = str_w(f, s), xx = x;
    if (center == 1) xx = x + (w - tw) / 2;
    else if (center == 2) xx = x + w - tw;
    glyphs(fb, 240, 240, xx, y, f, s, fg);
}

static uint16_t cv[240 * 96];
static int32_t cv_w, cv_h;
static void h_cv_begin(int32_t w, int32_t h, uint16_t bg) { cv_w = w; cv_h = h; rect(cv, w, h, 0, 0, w, h, bg); }
static void h_cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { rect(cv, cv_w, cv_h, x, y, w, h, c); }
static void h_cv_pixel(int32_t x, int32_t y, uint16_t c) { put(cv, cv_w, cv_h, x, y, c); }
static void h_cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int32_t sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        put(cv, cv_w, cv_h, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void h_cv_text(int32_t x, int32_t y, uint32_t big, const char *s, uint16_t fg) { glyphs(cv, cv_w, cv_h, x, y, big ? &FONT_L : &FONT_S, s, fg); }
static void h_cv_blit(int32_t x, int32_t y)
{
    for (int32_t j = 0; j < cv_h; j++)
        for (int32_t i = 0; i < cv_w; i++) put(fb, 240, 240, x + i, y + j, cv[j * cv_w + i]);
}
static void h_led(uint32_t id, uint32_t on) { if (id < 64) leds[id] = (uint8_t)on; }
static uint32_t rnd = 0x1234567u;
static uint32_t h_rand(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return rnd; }
static int h_load(void *p, uint32_t n)
{
    if (store_n != n || n > sizeof store) return -1;
    for (uint32_t i = 0; i < n; i++) ((uint8_t *)p)[i] = store[i];
    return 0;
}
static void h_save(const void *p, uint32_t n)
{
    if (n > sizeof store) return;
    for (uint32_t i = 0; i < n; i++) store[i] = ((const uint8_t *)p)[i];
    store_n = n;
}
static void h_midi_send(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }
static uint32_t h_master(void) { return 4096; }
static void h_blit(int32_t x, int32_t y, int32_t w, int32_t h, const uint16_t *px)
{
    for (int32_t j = 0; j < h; j++)
        for (int32_t i = 0; i < w; i++) {
            uint16_t c = px[j * w + i];
            put(fb, 240, 240, x + i, y + j, (uint16_t)((c >> 8) | (c << 8)));
        }
}
static int32_t h_text_w(uint32_t big, const char *s) { return str_w(big ? &FONT_L : &FONT_S, s); }
static int h_bank_load(void *p, uint32_t n)
{
    if (!bank_n || n < bank_n) return -1;
    for (uint32_t i = 0; i < bank_n; i++) ((uint8_t *)p)[i] = bank[i];
    return 0;
}
static int h_bank_save(const void *p, uint32_t n)
{
    if (n > HB_BANK_MAX) return -1;
    for (uint32_t i = 0; i < n; i++) bank[i] = ((const uint8_t *)p)[i];
    bank_n = n;
    return 0;
}

static const hb_host_t HOST = {
    .abi = HB_ABI, .size = (uint32_t)__builtin_offsetof(hb_host_t, sense_keys), .ms = h_ms, .ticks = h_ticks,
    .log = h_log, .log_u32 = h_log_u32, .fill = h_fill, .text = h_text, .cv_begin = h_cv_begin, .cv_rect = h_cv_rect,
    .cv_line = h_cv_line, .cv_pixel = h_cv_pixel, .cv_text = h_cv_text, .cv_blit = h_cv_blit, .led = h_led,
    .rand = h_rand, .load = h_load, .save = h_save, .midi_send = h_midi_send, .master = h_master, .blit = h_blit,
    .text_w = h_text_w, .bank_load = h_bank_load, .bank_save = h_bank_save,
};

EXPORT(fh_init) int fh_init(void) { return hb_module.init(&HOST); }
EXPORT(fh_tick) void fh_tick(uint32_t ms) { now_ms = ms; }
EXPORT(fh_ui) void fh_ui(uint32_t ev, int32_t arg)
{
    /* the host keeps HOME for its picker; OCT- / OCT+ reach a HB_F_PANEL module as events */
    if (HB_EV_ID(ev) == HB_BTN_HOME && HB_EV_KIND(ev) <= HB_EV_BTN_UP) return;
    hb_module.ui(ev, arg);
}
EXPORT(fh_render) void fh_render(uint32_t n)
{
    if (n > 256) n = 256;
    for (uint32_t i = 0; i < 2 * n; i++) audio[i] = 0;
    hb_module.render(audio, n);
    for (uint32_t i = 0; i < 2 * n; i++) audio[i] = audio[i] > 32767 ? 32767 : (audio[i] < -32767 ? -32767 : audio[i]);
}
EXPORT(fh_midi) void fh_midi(uint32_t st, uint32_t d1, uint32_t d2) { hb_module.midi(st, d1, d2); }
EXPORT(fh_audio) int32_t *fh_audio(void) { return audio; }
EXPORT(fh_draw) void fh_draw(uint32_t full) { hb_module.draw(full); }
EXPORT(fh_fb) uint16_t *fh_fb(void) { return fb; }
EXPORT(fh_leds) uint8_t *fh_leds(void) { return leds; }
EXPORT(fh_store) uint8_t *fh_store(void) { return store; }
EXPORT(fh_store_n) uint32_t *fh_store_n(void) { return &store_n; }

#ifdef NATIVE_TEST
#include <stdio.h>
static void shot(const char *fn)
{
    FILE *f = fopen(fn, "wb");
    fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("%s  LEDs:", fn);
    for (int i = 0; i < 41; i++) printf("%d", leds[i]);
    printf("\n");
}
static void run_ms(uint32_t ms, FILE *wav)
{
    uint32_t blocks = ms * 44100u / 1000u / 256u;
    for (uint32_t b = 0; b < blocks; b++) {
        now_ms += 6;
        fh_render(256);
        if (wav) for (int i = 0; i < 512; i++) { int16_t s = (int16_t)audio[i]; fwrite(&s, 2, 1, wav); }
    }
    fh_draw(0);
}
static void ev(uint32_t e, int32_t a) { fh_ui(e, a); fh_draw(0); }
int main(void)
{
    int r = fh_init();
    printf("init -> %d\n", r);
    fh_draw(1);
    shot("shot0_boot.ppm");
    FILE *wav = fopen("session.raw", "wb");
    ev(HB_EV_BTN_DOWN | HB_BTN_PLAY, 0);
    run_ms(1500, wav);
    shot("shot1_play.ppm");
    ev(HB_EV_KEY_DOWN | 3, 100);                 /* black key 2: the snare row */
    ev(HB_EV_KEY_DOWN | 4, 100);                 /* hold white key 3 (step 3) */
    ev(HB_EV_ENC | HB_ENC_KNOB1, 40);            /* its morph */
    shot("shot2_hold.ppm");
    ev(HB_EV_KEY_UP | 4, 0);
    ev(HB_EV_KEY_DOWN | 2, 100); ev(HB_EV_KEY_UP | 2, 0);   /* tap white key 2: step 2 on */
    ev(HB_EV_BTN_DOWN | HB_BTN_EDIT, 0);
    run_ms(500, wav);
    shot("shot3_edit.ppm");
    ev(HB_EV_BTN_DOWN | HB_BTN_GLO, 0);
    shot("shot4_mix.ppm");
    ev(HB_EV_BTN_DOWN | HB_BTN_FX, 0);
    ev(HB_EV_ENC | HB_ENC_SELECT, -8);
    run_ms(1500, wav);
    shot("shot5_fx.ppm");
    ev(HB_EV_ENC | HB_ENC_PRESETS, 2);
    run_ms(2000, wav);
    shot("shot6_preset.ppm");
    {   /* ENV: a random sound for the bass drum, then black key 9 held + ENV: undo */
        uint8_t before[NPARAM], after[NPARAM];
        uint32_t moved = 0, back = 1;
        ev(HB_EV_KEY_DOWN | 1, 100); ev(HB_EV_KEY_UP | 1, 0);          /* black key 1: the bass drum row */
        for (uint32_t i = 0; i < NPARAM; i++) before[i] = dsq_cur.p[i];
        ev(HB_EV_BTN_DOWN | HB_BTN_ENV, 0);
        for (uint32_t i = 0; i < NPARAM; i++) { after[i] = dsq_cur.p[i]; moved += after[i] != before[i]; }
        int other = 0;
        for (uint32_t i = 0; i < NPARAM; i++) if (after[i] != before[i] && PDESC[i].group != 0) other = 1;
        ev(HB_EV_BTN_DOWN | HB_BTN_GLO, 0); ev(HB_EV_BTN_DOWN | HB_BTN_GLO, 0);   /* MIXER 2: Out, Random */
        shot("shot6b_random.ppm");
        ev(HB_EV_KEY_DOWN | 20, 100);                                   /* hold black key 9 */
        ev(HB_EV_BTN_DOWN | HB_BTN_ENV, 0);
        ev(HB_EV_KEY_UP | 20, 0);
        for (uint32_t i = 0; i < NPARAM; i++) if (dsq_cur.p[i] != before[i]) back = 0;
        printf("random: %u bass drum parameters moved, others untouched %s, undo restores %s\n",
               moved, other ? "NO" : "yes", back ? "yes" : "NO");
        if (!moved || other || !back) return 1;
    }
    {   /* EDIT page, PRESETS: the row's sounds (snare: 3 turns -> the fourth, TECHNO Tight; back one -> Disco Snap) */
        ev(HB_EV_KEY_DOWN | 3, 100); ev(HB_EV_KEY_UP | 3, 0);          /* black key 2: the snare row */
        ev(HB_EV_BTN_DOWN | HB_BTN_EDIT, 0);
        for (int i = 0; i < 4; i++) ev(HB_EV_ENC | HB_ENC_PRESETS, 1);
        ev(HB_EV_ENC | HB_ENC_PRESETS, -1);
        uint32_t ok = 1, k = preset_i;
        for (uint32_t i = 0; i < GRP_N[V_SD]; i++) if (dsq_cur.p[GRP[V_SD][i]] != SND_SD[2].p[i]) ok = 0;
        shot("shot6c_sound.ppm");
        ev(HB_EV_KEY_DOWN | 20, 100); ev(HB_EV_BTN_DOWN | HB_BTN_ENV, 0); ev(HB_EV_KEY_UP | 20, 0);   /* undo */
        uint32_t und = 1;
        for (uint32_t i = 0; i < GRP_N[V_SD]; i++) if (dsq_cur.p[GRP[V_SD][i]] != SND_SD[3].p[i]) und = 0;
        printf("track sounds: snare set to %s %s %s, pattern kept %s, undo back to the previous sound %s\n",
               SND_GENRE[SND_SD[2].genre], SND_SD[2].name, ok ? "yes" : "NO", k == preset_i ? "yes" : "NO", und ? "yes" : "NO");
        if (!ok || !und || k != preset_i) return 1;
    }
    {   /* the artists' presets: the first one sets its tempo; SAVE keeps it in the bank with the tempo */
        ev(HB_EV_BTN_DOWN | HB_BTN_SEQ, 0);                            /* off the EDIT page */
        int32_t d = (int32_t)N_NI - (int32_t)preset_i;
        ev(HB_EV_ENC | HB_ENC_PRESETS, d);
        uint32_t t0 = bpm, k = preset_i;
        ev(HB_EV_BTN_DOWN | HB_BTN_SAVE, 0);
        shot("shot6d_artist.ppm");
        printf("artist preset %u '%s': tempo %u (expect %u), saved in the bank as entry %d of %u (bank %u of %u bytes), "
               "%u presets in the list\n", k, dsq_cur.name, t0, DSQ_ARTIST[0].bpm, ub_find(k), ub.n,
               (unsigned)sizeof(user_bank_t), HB_BANK_MAX, (unsigned)NPRESET);
        if (t0 != DSQ_ARTIST[0].bpm || ub_find(k) != 0) return 1;
    }
    /* a MIDI clock at 100 BPM (24 a beat: 1102.5 frames apart), sent before each block as the host does */
    ev(HB_EV_BTN_DOWN | HB_BTN_PLAY, 0);        /* stop the internal clock */
    fh_midi(0xFA, 0, 0);
    uint32_t t = 0, next = 0, steps0 = dsq_ticks;
    for (uint32_t b = 0; b < 3u * 44100u / 256u; b++) {
        while (next <= t) { fh_midi(0xF8, 0, 0); next += 1102u + (b & 1u); }
        now_ms += 6;
        fh_render(256);
        t += 256;
    }
    fh_draw(0);
    printf("MIDI clock 100 BPM for 3 s: %u steps played (expect ~20), tempo read %u BPM, ext %d\n",
           dsq_ticks - steps0, dsq_ext_bpm(), dsq_ext());
    shot("shot7_clock.ppm");
    fh_midi(0xFC, 0, 0);
    fh_render(256);
    printf("after stop: playing %d\n", dsq_playing());
    fclose(wav);
    printf("settings stored: %u bytes\n", store_n);
    return 0;
}
#endif
