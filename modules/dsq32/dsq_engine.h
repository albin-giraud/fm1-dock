/* SPDX-License-Identifier: GPL-3.0-only */
/* DSQ-32 for fm1-dock: the sound engine and the sequencer, after Martin Brinkmann's Reaktor
 * ensemble (NI, 2000). Integers only, no 64-bit division: the FM-1's rules.
 *
 * Threads: dsq_render() runs in the audio interrupt; everything else in the main loop. The main
 * loop writes the pattern (dsq_cur) a byte or a word at a time, the interrupt only reads it. */
#ifndef DSQ_ENGINE_H
#define DSQ_ENGINE_H
#include <stdint.h>
#include "dsq_gen.h"

enum { V_BD, V_SD, V_CH, V_OH, V_T1, V_T2, V_CR, NVOICE };
#define ROW_ACC 7
#define NSTEP 32

/* one pattern: the parameters as step indexes (value = lo + idx * step, see PDESC), the grid
 * (rows BD SD CH OH T1 T2 CR ACC, bit s = step s), the morph lane (0..100 per step) */
typedef struct {
    char name[16];
    uint8_t p[NPARAM];
    uint32_t grid[8];
    uint8_t morph[NSTEP];
    uint8_t bpm;                    /* the preset's tempo, 0: it keeps the one playing */
} dsq_preset_t;

extern dsq_preset_t dsq_cur;            /* what plays: the main loop edits it */
extern volatile uint32_t dsq_step;      /* the step that played last (for the screen and LEDs) */
extern volatile uint32_t dsq_ticks;     /* counts steps played: the screen redraws when it moves */
extern volatile uint32_t dsq_hits;      /* bit v: voice v sounded since the main loop cleared it */

void dsq_init(void);
void dsq_render(int32_t *out, uint32_t n);   /* audio interrupt: adds n stereo frames, Q15 */

void dsq_play(int on);                       /* from the start step */
int dsq_playing(void);
void dsq_tempo(uint32_t bpm);                /* 40..250 */
#define DSQ_OUT_DEF 12u
void dsq_out_gain(uint32_t db);              /* the output gain before the limiter, 0..24 dB */
extern uint32_t dsq_lim_q8;                  /* the limiter's reduction in the last block, dB x 8 */
void dsq_hit(uint32_t v, uint32_t vel);      /* sound voice v now (a key, MIDI), vel 1..127 */
void dsq_preset(const dsq_preset_t *p);      /* copy a pattern into dsq_cur */

/* MIDI clock: F8 clock, FA start, FB continue, FC stop, from whichever context midi() runs in (queued,
 * taken by the next render). While clocks come the sequencer follows them, 6 clocks a step. */
void dsq_midi_rt(uint32_t st);
int dsq_ext(void);                           /* clocks came in the last half second */
uint32_t dsq_ext_bpm(void);                  /* the tempo they give */

/* a parameter's value in hundredths (as the Reaktor panel shows it) */
static inline int32_t dsq_v100(uint32_t id) { return PDESC[id].lo + (int32_t)dsq_cur.p[id] * PDESC[id].step; }

#endif
