# DSQ-32

Martin Brinkmann's Reaktor ensemble **DSQ-32** (Native Instruments, 2000; sounds and sequences by Rob Acid)
as a fm1-dock module:

- seven analog-style drum voices (7Drum);
- a 32-step sequencer with accent, shuffle, start/end and a morph value per step;
- the MIDI clock;
- a mixer with sends;
- a delay timed in steps.

The code is integer only (docs/RULES.md): no float, no 64-bit division, no libc. It takes about 45 KB of flash
and 143 KB of module RAM, 128 KB of it the delay line.

**Status: not yet built for the FM-1.** It was written and tested on a computer, not on the device: the fake
host, the renders and RV32 / Cortex-M0 cross-compiles all pass, but it has not been through `tools/hbmod.py`
(JieLi's toolchain) or played on an FM-1. First steps:

```sh
python3 tools/hbmod.py modules/dsq32
tools/dock.py emu --fwsc build/fm1-dock.fwsc --deploy build/modules/dsq32.dock --ms 6000
uv run --with python-rtmidi tools/dock.py deploy build/modules/dsq32.dock     # then the console's render load
```

## The presets

The list PRESETS steps through, 48 patterns:

1. NI's 30 snapshots (init and Rob Acid's 29), in DSQ32's order (electro 01 is number 5). They are in
   `dsq32_presets.h`, committed here at the repository owner's choice; `tools/ens2presets.py` makes it again
   from a copy of the ensemble (Reaktor 3/4 format, uncompressed). The three instruments of the ensemble keep
   their snapshots in three banks, each in its own order, so the script matches them by name. They keep the
   tempo playing.
2. 15 presets inspired by five artists, three each, with their tempo (`tools/presets_def.py`, made into
   `dsq_presets_artist.h` by `tools/presets.py`; their kits are track sounds, below):
   - Kraftwerk (KW): Roboter 116, Zahlen 112, Trans Europa 112: dry electronic drums, straight, echoes on metal;
   - Einstuerzende Neubauten (EN): Metallarbeit 104, Kollaps 96 (a 13-step loop), Stahlgroove 122: struck metal;
   - Joy Division (JD): Lost Ctrl 138, Atrocity 128, Transmit 150: dry, tight, toms and a short slap echo;
   - Prince (PR): Doves 126, Kiss Me 112, Purple Funk 119: drum machine funk, claps, swing, a pulse bass;
   - The Cure (TC): Forest 142, Pornography 132, Heaven 152: roomy, driving, tribal toms, long washes.
   Loading one sets its tempo (not while a MIDI clock leads).
3. This port's own three (four floor, electro, broken), with the default sounds (`dsq_presets_own.h`).

Without `dsq32_presets.h` (or with `-DDSQ_NO_FACTORY`), the list starts with this port's init instead of NI's.
SAVE keeps up to 36 edited presets in the module's bank (8 KiB), each with the tempo it was saved at.

`tools/params.py` is the one list of the 130 parameters (range, step, default, label). `tools/gen.py` turns it
into `dsq_gen.h`: the parameter table and every integer table the engine uses (pitch, filter, envelope
times, dB, tanh, pan).

## The panel

| Control | What it does |
|---|---|
| White keys | The 16 steps of the page shown. A tap turns the selected row's step on or off; held, KNOB 1 sets its morph |
| Black keys 1-8, ALGORITHM | Select the row: BD SD CH OH T1 T2 CR ACC (accent) |
| Black key 9 | Sound the row's voice |
| ENV | Random sound for the row's voice: each of its EDIT settings moves up to Random % of its range (100 %: anywhere; on/off settings flip with a chance of Random / 2), then the voice sounds. Black key 9 held + ENV: undo the last one. SAVE keeps it |
| Black keys 10-11, OCT- / OCT+, ARP | Steps 1-16 / 17-32 |
| SEQ | St, End, Shfl, Mrph; press again: Lo, Hi (levels without / with accent), man, the row's On |
| EDIT | The voice's settings, four a page (each press: the next page) |
| GLO | The voice's level, pan and send, and Mstr; press again: Tune, Out (output gain 0..+24 dB, default +12), Random (10..100 %) |
| FX | Delay In, FB, Steps, Eff; press again: Pan, Out, 4/3, on |
| PLAY, REC | Play / stop; manual morph (Mrph instead of the steps' values) |
| SCL, LFO | Mute the row; copy its steps 1-16 to 17-32 |
| SAVE | Keep the pattern and the tempo in the module's bank, in place of the preset (36 at most; the sound stalls ~100 ms) |
| SELECT, PRESETS | Tempo 40-250 BPM; the pattern. On the EDIT page, PRESETS steps through the row's track sounds instead (below) |
| MIDI | General MIDI drum notes (36 BD, 38 SD, 42 CH, 46 OH, 48 T1, 45 T2, 49 CR); the clock (F8, FA, FB, FC; `HB_F_MIDI_RT`) drives the sequencer, 6 clocks a step, and the top line shows EXT |

The screen shows the 8 x 32 grid (playhead, the St-End loop, muted rows), the morph lane, then the page and
its four settings. The record (`load` / `save`) keeps the preset, tempo, page, row, Out and Random; the bank keeps the
edited patterns (30 slots, 6.4 KB).

## Track sounds

Each track has 22 sounds of its own: three for each of house, techno, ambient and industrial, then two from each artist's kit (`tools/sounds_def.py`,
written for this port in the settings' own units; `tools/sounds.py` turns them into `dsq_sounds.h`). On the EDIT
page, PRESETS sets the selected row's voice to the next or previous one and sounds it; only that voice's EDIT
settings change (not its level, pan or send, nor the pattern). The bottom line names the sound, with a `*` once
edited; black key 9 held + ENV goes back to what was there before; SAVE keeps it with the pattern. Their peaks sit
within about -7..+1.5 dB of each other at the same level (`test/voicelab.c` measures pitch, decay, brightness and
peak of each; `test/kits.c` renders every genre's kits on this port's patterns).

## The output stage

Reaktor's patterns peak around -6 to -15 dBFS with a drum machine's crest factor, which sounds weak next to the
other modules. After the mix and the delay, the output goes through a gain (Out, 0..+24 dB, a setting rather than
part of the pattern) and a stereo-linked peak limiter holding it under 31000 (about -0.5 dBFS; instant attack,
~90 ms release). At +12 dB the rendered presets come out 5 to 12 dB louder (RMS); lower Out if a busy pattern
pumps.

## Tests on a computer

```sh
sh modules/dsq32/test/run_tests.sh     # float-free build, every preset rendered, the fake host, rv32 check
python3 modules/dsq32/tools/sounds.py lab SD | sed 's/#.*//' | ./voicelab   # measure the snare's sounds (build
                                       # test/voicelab.c like run_tests.sh builds render.c)
sh modules/dsq32/web/build.sh          # web/dsq32.wasm for web/index.html (add -DDSQ_NO_FACTORY to share it)
```

`test/fakehost.c` puts the module on a fake host: the `hb_host_t` calls on a 240 x 240 framebuffer, with the
host's own fonts. It writes screenshots, plays a scripted session and follows a MIDI clock. Compiled to
WebAssembly, it is also what the emulator page runs, with the same `fh_*` exports as other module emulators.

Measured on a computer:

- every preset plays without clipping, at -1.7 dBFS at most;
- seven voices sounding all the time take about 20 us a block on a 2.3 GHz Xeon. On the FM-1 that should
  be 15 to 40 % of the 5.8 ms budget. The console's render load will tell.

## What comes from the ensemble, what is reconstructed

Read from `DSQ-32.ens` and checked against a screenshot of the panel:

- the labels, help texts, ranges and steps of its 152 knobs and 265 buttons;
- the 30 snapshots (kept in `dsq32_presets.h`);
- the sequencer's logic as its macros describe it: AddAccent, Swinger, the position shifter.

The wiring inside the macros was not decoded. These are the assumptions, and where to change them:

| # | Assumption | Where |
|---|---|---|
| 1 | Envelope times (0..63.5): t = 10^(x/20) ms, an exponential time constant | `tools/gen.py` (DECAY_Q31, ATTACK_INC) |
| 2 | P-Md, F-Md, FEnv, Ns, FMD in Hz added to the frequency (Reaktor's linear F inputs) | `hz_inc` |
| 3 | PEnv (0..5): f = f0 (1 + PEnv env) | `run_sd`, `run_tom` |
| 4 | **The hihats' and crash's cutoff is P + Cut** (it follows the pitch): the most doubtful; with it the open hihat of electro 01 is low and long | `trig_metal` |
| 5 | Low-pass filters everywhere, but for the crash's high-passed noise | `svf_run` |
| 6 | Hihats: two squares ring-modulated; crash: the ring fades with the AM envelope (Aa, Da) | `run_metal` |
| 7 | BD: the synced saw is swept by the envelope, its master stays at the pitch; F-Md follows the pitch envelope | `run_bd` |
| 8 | Saturation after the amplifier; the accent sets the envelope's level, so it drives the saturation too | `run_*` |
| 9 | Shfl (0..0.15): a fraction of a beat, on the even steps (2, 4, ...) | `swing_q8` |
| 10 | The delay is mono, kept at 22.05 kHz (2.97 s); Eff mixes its input and the echo; FB in dB; 4/3 = steps of 3/64 | `dsq_render` |
| 11 | Tune: +-1 semitone | `tools/params.py` |
| 12 | The morph is taken when a voice starts, not continuously | `trigger` |
| 13 | No choke between the hihats | |

Screenshots of the BassDrum, ClosedHihat, Crash, Swinger and Delay macros in Reaktor's structure view would
settle most of them.
