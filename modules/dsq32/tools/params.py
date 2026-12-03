# SPDX-License-Identifier: GPL-3.0-only
# DSQ-32 for fm1-dock: the one list of parameters.
# Every parameter is stored as a uint8 step index: value = lo + idx * step (all in hundredths).
# gen.py turns this list into dsq_gen.h; ens2presets.py maps the Reaktor knobs onto it.
#
# fields: id, label (<= 5 chars, shown on the FM-1), lo, hi, step, fmt, default, group
#   fmt: 'i' integer, 'd1' one decimal, 'd2' two decimals, 'db' decibels, 'pan', 'oo' on/off

V = []  # (id, label, lo, hi, step, fmt, default, group)

def p(i, label, lo, hi, step, fmt, default, group):
    n = round((hi - lo) / step)
    assert n <= 255, (i, n)
    V.append((i, label, lo, hi, step, fmt, default, group))

# ---- BassDrum (Reaktor: 'Analog bassdrum')
p('BD_P0',   'P0',    0, 127, 1, 'i', 40, 'BD')
p('BD_P1',   'P1',    0, 127, 1, 'i', 34, 'BD')
p('BD_PMD',  'P-Md',  0, 5000, 50, 'i', 1650, 'BD')     # frequency envelope amount (Hz)
p('BD_FD0',  'FD 0', -30, 30, 0.5, 'd1', -7, 'BD')     # frequency decay time (log ms), morph 0
p('BD_FD1',  'FD 1', -30, 30, 0.5, 'd1', 4, 'BD')
p('BD_WAV',  'Wav',   0, 1, 0.01, 'd2', 0, 'BD')        # parabola -> saw sync
p('BD_CUT0', 'Cut0',  0, 127, 1, 'i', 96, 'BD')
p('BD_CUT1', 'Cut1',  0, 127, 1, 'i', 39, 'BD')
p('BD_RES',  'Res',   0, 0.98, 0.01, 'd2', 0.8, 'BD')
p('BD_FMD',  'F-Md',  0, 5000, 50, 'i', 4300, 'BD')     # filter envelope amount (Hz)
p('BD_DEC',  'Dec',   0, 50, 0.5, 'd1', 28.5, 'BD')     # amplitude decay (log ms)
p('BD_SAT',  'Sat',   1, 16, 0.1, 'd1', 16, 'BD')
p('BD_CLIP', 'Clip', -1, 1, 0.01, 'd2', -1, 'BD')

# ---- Snare ('Analog snare')
p('SD_P0',   'P0',    0, 127, 1, 'i', 57, 'SD')
p('SD_P1',   'P1',    0, 127, 1, 'i', 57, 'SD')
p('SD_PENV', 'PEnv',  0, 5, 0.05, 'd2', 2.5, 'SD')
p('SD_NS',   'Ns',    0, 5000, 50, 'i', 4300, 'SD')     # oscillator FM by noise (Hz)
p('SD_CUT0', 'Cut0',  0, 127, 1, 'i', 103, 'SD')
p('SD_CUT1', 'Cut1',  0, 127, 1, 'i', 127, 'SD')
p('SD_RES',  'Res',   0, 0.98, 0.01, 'd2', 0.4, 'SD')
p('SD_FENV', 'FEnv',  0, 5000, 50, 'i', 2500, 'SD')
p('SD_DEC0', 'Dec0',  0, 60, 0.5, 'd1', 42, 'SD')
p('SD_DEC1', 'Dec1',  0, 60, 0.5, 'd1', 20, 'SD')
p('SD_NSBAL','NsBal', 0, 1, 0.01, 'd2', 0.17, 'SD')
p('SD_SAT',  'Sat',   1, 16, 0.1, 'd1', 16, 'SD')

# ---- Closed hihat, open hihat ('Analog closed hihat' / 'Open hihat')
for v, P, D in (('CH', 75, 18.5), ('OH', 98, 32.5)):
    p(v + '_P',    'P',     0, 127, 1, 'i', P, v)
    p(v + '_INV',  'Inv', -31, 32.5, 0.5, 'd1', 23 if v == 'CH' else 6, v)   # mod osc interval
    p(v + '_FINE', 'Fine', -0.63, 0.64, 0.01, 'd2', 0, v)
    p(v + '_NOISE','Noise', 0, 1, 0.01, 'd2', 0.5, v)
    p(v + '_CUT',  'Cut', -20, 43.5, 0.5, 'd1', 34, v)
    p(v + '_RES',  'Res',   0, 0.99, 0.01, 'd2', 0.5, v)
    p(v + '_FMR',  'FMR', -37, 90, 1, 'i', -7, v)       # filter FM rate (pitch)
    p(v + '_FMD',  'FMD',   0, 500, 5, 'i', 255, v)     # filter FM depth (Hz)
    p(v + '_A',    'A',     0, 63.5, 0.5, 'd1', 0, v)
    p(v + '_D',    'D',     0, 63.5, 0.5, 'd1', D, v)

# ---- Toms ('Analog tom')
for v in ('T1', 'T2'):
    p(v + '_P0',   'P0',    0, 127, 1, 'i', 60 if v == 'T1' else 48, v)
    p(v + '_P1',   'P1',    0, 127, 1, 'i', 60 if v == 'T1' else 48, v)
    p(v + '_PENV', 'PEnv',  0, 5, 0.05, 'd2', 4, v)
    p(v + '_WAV',  'Wav',   0, 1, 0.01, 'd2', 0, v)     # T1: tri -> saw, T2: tri -> pulse
    if v == 'T2':
        p('T2_PW', 'PW', -1, 1, 0.01, 'd2', 0, v)
    p(v + '_CUT0', 'Cut0',  0, 127, 1, 'i', 12, v)
    p(v + '_CUT1', 'Cut1',  0, 127, 1, 'i', 15, v)
    p(v + '_RES',  'Res',   0, 0.98, 0.01, 'd2', 0.45, v)
    p(v + '_FENV', 'FEnv',  0, 5000, 50, 'i', 2350, v)
    p(v + '_DEC',  'Dec',   0, 60, 0.5, 'd1', 29.5, v)
    p(v + '_SAT',  'Sat',   1, 16, 0.1, 'd1', 8, v)

# ---- Crash ('Analog crash')
p('CR_P0',   'P0',    0, 127, 1, 'i', 76, 'CR')
p('CR_P1',   'P1',    0, 127, 1, 'i', 48, 'CR')
p('CR_INV',  'Inv', -31, 32.5, 0.5, 'd1', 11.5, 'CR')
p('CR_FINE', 'Fine', -0.63, 0.64, 0.01, 'd2', -0.28, 'CR')
p('CR_AM',   'AM',    0, 1, 0.01, 'd2', 1, 'CR')
p('CR_AA',   'Aa',    0, 63.5, 0.5, 'd1', 0, 'CR')
p('CR_DA',   'Da',    0, 63.5, 0.5, 'd1', 42.5, 'CR')
p('CR_NOISE','Noise', 0, 1, 0.01, 'd2', 0.26, 'CR')
p('CR_CUT',  'Cut', -20, 43.5, 0.5, 'd1', 28.5, 'CR')
p('CR_RES',  'Res',   0, 0.99, 0.01, 'd2', 0.5, 'CR')
p('CR_FMR',  'FMR', -37, 90, 1, 'i', 24, 'CR')
p('CR_FMD',  'FMD',   0, 500, 5, 'i', 60, 'CR')
p('CR_A',    'A',     0, 63.5, 0.5, 'd1', 0, 'CR')
p('CR_D',    'D',     0, 63.5, 0.5, 'd1', 42.5, 'CR')
p('CR_ON',   'O/N',   0, 1, 0.01, 'd2', 0.2, 'CR')
p('CR_CUTN', 'CutN',  1, 127, 1, 'i', 97, 'CR')
p('CR_RESN', 'ResN',  0, 0.99, 0.01, 'd2', 0.5, 'CR')
p('CR_AN',   'An',    0, 63.5, 0.5, 'd1', 0, 'CR')
p('CR_DN',   'Dn',    0, 63.5, 0.5, 'd1', 42.5, 'CR')

# ---- Mixer
VOICES = ['BD', 'SD', 'CH', 'OH', 'T1', 'T2', 'CR']
LV = {'BD': -6, 'SD': -7, 'CH': -6, 'OH': -7.5, 'T1': -9, 'T2': -9, 'CR': -3.5}
for v in VOICES:
    p('LV_' + v, 'Lev', -60, 3.5, 0.5, 'db', LV[v], 'MIX')
for v in VOICES:
    p('PAN_' + v, 'Pan', -1, 1, 0.02, 'pan', 0, 'MIX')
for v in VOICES:
    p('FX_' + v, 'Fx', -60, 3.5, 0.5, 'db', -60, 'MIX')
p('MSTR', 'Mstr', -60, 0, 0.5, 'db', -6.5, 'MIX')
p('TUNE', 'Tune', -1, 1, 0.02, 'd2', 0, 'MIX')        # semitones (assumed)

# ---- Delay ('Simple Delay')
p('D_IN',    'In',  -63.5, 0, 0.5, 'db', -12, 'DLY')
p('D_FB',    'FB',  -20, 0, 0.1, 'db', -6, 'DLY')      # feedback gain in dB
p('D_STEPS', 'Steps', 1, 16, 1, 'i', 4, 'DLY')
p('D_43',    '4/3',  0, 1, 1, 'oo', 0, 'DLY')          # step size 1/16 or 3/64
p('D_PAN',   'Pan',  -1, 1, 0.02, 'pan', 0, 'DLY')
p('D_OUT',   'Out', -60, 0, 0.5, 'db', -4.5, 'DLY')
p('D_EFF',   'Eff',   0, 1, 0.01, 'd2', 0, 'DLY')
p('D_ON',    'On',    0, 1, 1, 'oo', 1, 'DLY')

# ---- Sequencer
p('S_LO',   'Lo',   0.01, 1, 0.01, 'd2', 0.33, 'SEQ')    # no-accent level
p('S_HI',   'Hi',   0.01, 1, 0.01, 'd2', 0.71, 'SEQ')    # accent level
p('S_ST',   'St',   0, 31, 1, 'i', 0, 'SEQ')
p('S_END',  'End',  1, 32, 1, 'i', 16, 'SEQ')
p('S_SHFL', 'Shfl', 0, 0.15, 0.01, 'd2', 0, 'SEQ')       # fraction of a beat (assumed)
p('S_MRPH', 'Mrph', 0, 1, 0.01, 'd2', 0, 'SEQ')
p('S_MAN',  'man',  0, 1, 1, 'oo', 0, 'SEQ')
for v in VOICES:
    p('S_ON_' + v, 'On', 0, 1, 1, 'oo', 1, 'SEQ')

GROUPS = ['BD', 'SD', 'CH', 'OH', 'T1', 'T2', 'CR', 'MIX', 'DLY', 'SEQ']


def index_of(spec, value, floor=False):
    i, label, lo, hi, step, fmt, default, group = spec
    x = (min(max(value, lo), hi) - lo) / step
    import math
    k = math.floor(x + 1e-6) if floor else round(x)
    return max(0, min(round((hi - lo) / step), k))
