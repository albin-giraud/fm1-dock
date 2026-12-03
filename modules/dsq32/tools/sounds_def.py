# SPDX-License-Identifier: GPL-3.0-only
# The track sounds, read by tools/sounds.py: snd(voice, genre, name, setting=value, ...), in the settings' own
# units (tools/params.py). Pitches are MIDI notes (33 = 55 Hz), times are 10^(x/20) ms time constants
# (Dec 35 ~ 0.4 s to -40 dB on the bass drum), amounts in Hz. A pair (P0/P1, Cut0/Cut1, FD0/FD1, Dec0/Dec1) is
# the sound at morph 0 and at morph 1: the second value is the variation the steps' morph brings in.
# Original sounds written for this port (none taken from Native Instruments' snapshots).

# ---------------------------------------------------------------- bass drum
# P pitch, P-Md / FD the pitch sweep (Hz, time), Wav parabola -> synced saw, Cut / Res / F-Md the filter,
# Dec the decay, Sat the drive, Clip (-1 off)
snd('BD', 'HOUSE', 'Classic', P0=33, P1=31, PMD=1650, FD0=17, FD1=20, WAV=0, CUT0=90, CUT1=80, RES=0.3, FMD=1500,
    DEC=35, SAT=5, CLIP=-1)
snd('BD', 'HOUSE', 'Deep', P0=31, P1=29, PMD=1200, FD0=19, FD1=22, WAV=0, CUT0=70, CUT1=62, RES=0.2, FMD=900,
    DEC=37, SAT=4, CLIP=-1)
snd('BD', 'HOUSE', 'Soft Thump', P0=34, P1=32, PMD=800, FD0=14, FD1=16, WAV=0, CUT0=62, CUT1=56, RES=0.15, FMD=600,
    DEC=33.5, SAT=3.5, CLIP=-1)
snd('BD', 'TECHNO', 'Punch', P0=32, P1=30, PMD=2500, FD0=12, FD1=15, WAV=0, CUT0=100, CUT1=90, RES=0.5, FMD=3000,
    DEC=34, SAT=8, CLIP=-0.4)
snd('BD', 'TECHNO', 'Rumble', P0=30, P1=28, PMD=1500, FD0=18, FD1=22, WAV=0.05, CUT0=60, CUT1=50, RES=0.7,
    FMD=1500, DEC=43, SAT=14, CLIP=-1)
snd('BD', 'TECHNO', 'Hard Click', P0=34, P1=32, PMD=4000, FD0=6, FD1=9, WAV=0, CUT0=120, CUT1=110, RES=0.4,
    FMD=4000, DEC=32, SAT=6, CLIP=0)
snd('BD', 'AMBIENT', 'Sub Bloom', P0=29, P1=27, PMD=300, FD0=20, FD1=24, WAV=0, CUT0=40, CUT1=35, RES=0.1, FMD=300,
    DEC=44, SAT=2.5, CLIP=-1)
snd('BD', 'AMBIENT', 'Felt', P0=36, P1=34, PMD=600, FD0=14, FD1=17, WAV=0, CUT0=50, CUT1=45, RES=0.2, FMD=400,
    DEC=36, SAT=3, CLIP=-1)
snd('BD', 'AMBIENT', 'Distant', P0=33, P1=31, PMD=800, FD0=18, FD1=18, WAV=0, CUT0=34, CUT1=28, RES=0.6, FMD=200,
    DEC=40, SAT=2, CLIP=-1)
snd('BD', 'INDUS', 'Distorted', P0=31, P1=29, PMD=3000, FD0=16, FD1=20, WAV=0.4, CUT0=110, CUT1=90, RES=0.8,
    FMD=4000, DEC=38, SAT=16, CLIP=0.6)
snd('BD', 'INDUS', 'Metal Hit', P0=40, P1=37, PMD=5000, FD0=10, FD1=14, WAV=1, CUT0=127, CUT1=110, RES=0.9,
    FMD=5000, DEC=31, SAT=10, CLIP=0.2)
snd('BD', 'INDUS', 'Crusher', P0=28, P1=26, PMD=2000, FD0=22, FD1=26, WAV=0.7, CUT0=90, CUT1=70, RES=0.95,
    FMD=3000, DEC=42, SAT=16, CLIP=1)

# ---------------------------------------------------------------- snare
# P pitch, PEnv the pitch envelope, Ns noise FM (Hz), Cut / Res / FEnv the filter, Dec, NsBal tone -> noise, Sat
snd('SD', 'HOUSE', 'Classic', P0=62, P1=64, PENV=1.5, NS=0, CUT0=100, CUT1=105, RES=0.2, FENV=2500, DEC0=31,
    DEC1=29, NSBAL=0.45, SAT=6)
snd('SD', 'HOUSE', 'Rimshot', P0=76, P1=78, PENV=0.5, NS=0, CUT0=110, CUT1=115, RES=0.5, FENV=1000, DEC0=22,
    DEC1=20, NSBAL=0.15, SAT=6)
snd('SD', 'HOUSE', 'Disco Snap', P0=60, P1=58, PENV=2, NS=800, CUT0=115, CUT1=120, RES=0.3, FENV=4000, DEC0=29,
    DEC1=27, NSBAL=0.65, SAT=3)
snd('SD', 'TECHNO', 'Tight', P0=58, P1=60, PENV=2.5, NS=300, CUT0=105, CUT1=110, RES=0.4, FENV=3000, DEC0=27,
    DEC1=25, NSBAL=0.5, SAT=8)
snd('SD', 'TECHNO', 'Noise Burst', P0=50, P1=52, PENV=1, NS=2000, CUT0=120, CUT1=127, RES=0.1, FENV=5000, DEC0=30,
    DEC1=33, NSBAL=0.85, SAT=5)
snd('SD', 'TECHNO', 'Body', P0=52, P1=50, PENV=3, NS=0, CUT0=90, CUT1=95, RES=0.6, FENV=2000, DEC0=30, DEC1=28,
    NSBAL=0.3, SAT=10)
snd('SD', 'AMBIENT', 'Brush', P0=55, P1=57, PENV=0.3, NS=500, CUT0=105, CUT1=100, RES=0.1, FENV=800, DEC0=34,
    DEC1=37, NSBAL=0.9, SAT=4)
snd('SD', 'AMBIENT', 'Wood', P0=70, P1=72, PENV=0.5, NS=0, CUT0=85, CUT1=80, RES=0.7, FENV=600, DEC0=24, DEC1=22,
    NSBAL=0.05, SAT=1.2)
snd('SD', 'AMBIENT', 'Soft Tail', P0=57, P1=55, PENV=1, NS=300, CUT0=90, CUT1=85, RES=0.3, FENV=1000, DEC0=38,
    DEC1=41, NSBAL=0.6, SAT=3)
snd('SD', 'INDUS', 'Blast', P0=48, P1=50, PENV=4, NS=4000, CUT0=127, CUT1=120, RES=0.5, FENV=5000, DEC0=32,
    DEC1=30, NSBAL=0.7, SAT=16)
snd('SD', 'INDUS', 'Clank', P0=80, P1=84, PENV=2, NS=1500, CUT0=110, CUT1=120, RES=0.9, FENV=3000, DEC0=26,
    DEC1=24, NSBAL=0.3, SAT=14)
snd('SD', 'INDUS', 'Gravel', P0=40, P1=38, PENV=5, NS=5000, CUT0=100, CUT1=110, RES=0.7, FENV=4500, DEC0=35,
    DEC1=32, NSBAL=0.5, SAT=16)

# ---------------------------------------------------------------- closed and open hihats
# P the square's pitch, Inv the second square (semitones), Noise, Cut above P (semitones), Res,
# FMR / FMD the filter's sweep (rate as a note, depth in Hz), A, D
snd('CH', 'HOUSE', 'Crisp', P=98, INV=7, NOISE=0.5, CUT=20, RES=0.3, FMR=-20, FMD=100, A=0, D=18)
snd('CH', 'HOUSE', 'Shaker', P=100, INV=7, NOISE=0.9, CUT=24, RES=0.2, FMD=0, A=14, D=20)
snd('CH', 'HOUSE', 'Tick', P=105, INV=5, NOISE=0.3, CUT=15, RES=0.4, FMD=0, A=0, D=12)
snd('CH', 'TECHNO', 'Metal Tick', P=90, INV=13, NOISE=0.2, CUT=24, RES=0.5, FMR=30, FMD=300, A=0, D=15)
snd('CH', 'TECHNO', 'Hiss', P=108, INV=7, NOISE=1, CUT=15, RES=0.1, FMD=0, A=0, D=16)
snd('CH', 'TECHNO', 'Ring', P=85, INV=23, NOISE=0.1, CUT=26, RES=0.45, FMR=40, FMD=400, A=0, D=19)
snd('CH', 'AMBIENT', 'Dust', P=100, INV=7, NOISE=0.95, CUT=18, RES=0, FMD=0, A=10, D=22)
snd('CH', 'AMBIENT', 'Glass', P=110, INV=19, NOISE=0.1, CUT=6, RES=0.4, FMD=0, A=0, D=23)
snd('CH', 'AMBIENT', 'Soft', P=85, INV=7, NOISE=0.6, CUT=22, RES=0.3, FMD=0, A=4, D=17)
snd('CH', 'INDUS', 'Rust', P=70, INV=6.5, FINE=0.3, NOISE=0.4, CUT=30, RES=0.7, FMR=60, FMD=500, A=0, D=18)
snd('CH', 'INDUS', 'Spark', P=115, INV=-13, NOISE=0.5, CUT=10, RES=0.55, FMR=85, FMD=500, A=0, D=11)
snd('CH', 'INDUS', 'Chain', P=78, INV=11, NOISE=0.3, CUT=35, RES=0.6, FMR=-10, FMD=450, A=4, D=24)

snd('OH', 'HOUSE', 'Classic', P=98, INV=7, NOISE=0.55, CUT=20, RES=0.3, FMD=0, A=0, D=33)
snd('OH', 'HOUSE', 'Long Sizzle', P=102, INV=7, NOISE=0.8, CUT=18, RES=0.2, FMD=0, A=0, D=38)
snd('OH', 'HOUSE', 'Disco', P=95, INV=5, NOISE=0.5, CUT=22, RES=0.4, FMR=10, FMD=150, A=0, D=35)
snd('OH', 'TECHNO', 'Metallic', P=88, INV=13, NOISE=0.3, CUT=26, RES=0.55, FMR=35, FMD=350, A=0, D=31)
snd('OH', 'TECHNO', 'Open Hiss', P=108, INV=7, NOISE=1, CUT=15, RES=0.1, FMD=0, A=0, D=34)
snd('OH', 'TECHNO', 'Bell Ride', P=92, INV=19, NOISE=0.15, CUT=20, RES=0.5, FMD=0, A=0, D=42)
snd('OH', 'AMBIENT', 'Wash', P=100, INV=7, NOISE=0.95, CUT=14, RES=0.1, FMD=0, A=30, D=45)
snd('OH', 'AMBIENT', 'Breeze', P=90, INV=7, NOISE=1, CUT=16, RES=0.4, FMR=-25, FMD=250, A=40, D=48)
snd('OH', 'AMBIENT', 'Chime', P=112, INV=7, NOISE=0.05, CUT=6, RES=0.45, FMD=0, A=0, D=44)
snd('OH', 'INDUS', 'Steam', P=105, INV=7, NOISE=1, CUT=15, RES=0.5, FMR=70, FMD=500, A=20, D=36)
snd('OH', 'INDUS', 'Scrape', P=72, INV=6.5, FINE=0.4, NOISE=0.45, CUT=32, RES=0.75, FMR=50, FMD=500, A=0, D=37)
snd('OH', 'INDUS', 'Grind', P=66, INV=1, FINE=0.5, NOISE=0.35, CUT=36, RES=0.7, FMR=75, FMD=400, A=0, D=33)

# ---------------------------------------------------------------- toms and percussion
# P pitch, PEnv the pitch envelope, Wav tri -> saw (T1) or pulse (T2, PW its width), Cut / Res / FEnv, Dec, Sat
snd('T1', 'HOUSE', 'Tom Hi', P0=64, P1=67, PENV=1.2, WAV=0, CUT0=60, CUT1=60, RES=0.2, FENV=1500, DEC=32, SAT=2)
snd('T1', 'HOUSE', 'Conga', P0=69, P1=72, PENV=0.4, WAV=0.1, CUT0=70, CUT1=75, RES=0.4, FENV=1000, DEC=28, SAT=2)
snd('T1', 'HOUSE', 'Bongo', P0=76, P1=79, PENV=0.3, WAV=0, CUT0=80, CUT1=80, RES=0.3, FENV=800, DEC=25, SAT=1.5)
snd('T1', 'TECHNO', 'Zap Tom', P0=55, P1=58, PENV=4, WAV=0.3, CUT0=40, CUT1=45, RES=0.6, FENV=3000, DEC=31, SAT=8)
snd('T1', 'TECHNO', 'Blip', P0=84, P1=86, PENV=2, WAV=0.6, CUT0=70, CUT1=70, RES=0.7, FENV=2500, DEC=23, SAT=6)
snd('T1', 'TECHNO', 'Acid Perc', P0=60, P1=63, PENV=0.5, WAV=1, CUT0=30, CUT1=40, RES=0.9, FENV=4000, DEC=30,
    SAT=10)
snd('T1', 'AMBIENT', 'Log Drum', P0=62, P1=65, PENV=0.2, WAV=0, CUT0=55, CUT1=55, RES=0.5, FENV=300, DEC=36, SAT=1)
snd('T1', 'AMBIENT', 'Water Drop', P0=79, P1=76, PENV=3, WAV=0, CUT0=90, CUT1=90, RES=0.5, FENV=500, DEC=27, SAT=3)
snd('T1', 'AMBIENT', 'Mallet', P0=72, P1=74, PENV=0.1, WAV=0.2, CUT0=60, CUT1=60, RES=0.6, FENV=700, DEC=38,
    SAT=1.2)
snd('T1', 'INDUS', 'Pipe', P0=70, P1=73, PENV=0.2, WAV=1, CUT0=80, CUT1=80, RES=0.95, FENV=2000, DEC=34, SAT=12)
snd('T1', 'INDUS', 'Hammer', P0=50, P1=53, PENV=5, WAV=0.8, CUT0=60, CUT1=60, RES=0.8, FENV=5000, DEC=29, SAT=16)
snd('T1', 'INDUS', 'Laser', P0=88, P1=92, PENV=5, WAV=1, CUT0=50, CUT1=50, RES=0.9, FENV=5000, DEC=32, SAT=10)

snd('T2', 'HOUSE', 'Tom Lo', P0=55, P1=52, PENV=1.2, WAV=0, CUT0=55, CUT1=55, RES=0.2, FENV=1500, DEC=34, SAT=2)
snd('T2', 'HOUSE', 'Conga Lo', P0=62, P1=60, PENV=0.4, WAV=0.1, CUT0=65, CUT1=65, RES=0.4, FENV=1000, DEC=30,
    SAT=2)
snd('T2', 'HOUSE', 'Floor Tom', P0=47, P1=45, PENV=1.5, WAV=0, CUT0=45, CUT1=45, RES=0.3, FENV=1200, DEC=37, SAT=3)
snd('T2', 'TECHNO', 'Sub Tom', P0=43, P1=40, PENV=2.5, WAV=0, CUT0=35, CUT1=35, RES=0.5, FENV=2000, DEC=36, SAT=8)
snd('T2', 'TECHNO', 'Pulse Stab', P0=60, P1=63, PENV=0.3, WAV=1, PW=0.3, CUT0=50, CUT1=60, RES=0.8, FENV=3500,
    DEC=27, SAT=6)
snd('T2', 'TECHNO', 'Square Perc', P0=67, P1=70, PENV=1, WAV=1, PW=-0.5, CUT0=70, CUT1=70, RES=0.6, FENV=2500,
    DEC=24, SAT=8)
snd('T2', 'AMBIENT', 'Deep Hand', P0=50, P1=48, PENV=0.3, WAV=0, CUT0=40, CUT1=40, RES=0.4, FENV=400, DEC=39,
    SAT=1)
snd('T2', 'AMBIENT', 'Hollow', P0=58, P1=61, PENV=0.1, WAV=0.5, PW=0.6, CUT0=50, CUT1=50, RES=0.7, FENV=500,
    DEC=40, SAT=1)
snd('T2', 'AMBIENT', 'Thud', P0=45, P1=45, PENV=0.8, WAV=0, CUT0=30, CUT1=30, RES=0.2, FENV=300, DEC=35, SAT=1.5)
snd('T2', 'INDUS', 'Tank', P0=38, P1=36, PENV=4, WAV=1, PW=0.7, CUT0=50, CUT1=50, RES=0.9, FENV=5000, DEC=37,
    SAT=16)
snd('T2', 'INDUS', 'Buzz', P0=52, P1=55, PENV=1, WAV=1, PW=-0.8, CUT0=90, CUT1=90, RES=0.7, FENV=4000, DEC=31,
    SAT=14)
snd('T2', 'INDUS', 'Anvil', P0=74, P1=71, PENV=3, WAV=0.7, PW=0.2, CUT0=85, CUT1=85, RES=0.95, FENV=3000, DEC=30,
    SAT=12)

# ---------------------------------------------------------------- crash / cymbal
# P0 / P1 pitch, Inv / Fine the second square, AM (Aa, Da) the ring's fade, Noise, Cut / Res / FMR / FMD, A, D;
# O/N the high-passed noise layer's share, CutN / ResN its filter, An / Dn its envelope
snd('CR', 'HOUSE', 'Crash', P0=80, P1=76, INV=11.5, FINE=-0.28, AM=1, AA=0, DA=40, NOISE=0.3, CUT=20, RES=0.4,
    FMR=24, FMD=60, A=0, D=46, ON=0.6, CUTN=100, RESN=0.3, AN=0, DN=48)
snd('CR', 'HOUSE', 'Ride', P0=88, P1=86, INV=19, FINE=0.2, AM=0.3, AA=0, DA=45, NOISE=0.1, CUT=20, RES=0.7,
    FMR=24, FMD=60, A=0, D=47, ON=0.25, CUTN=110, RESN=0.3, AN=0, DN=40)
snd('CR', 'HOUSE', 'Splash', P0=92, P1=90, INV=11.5, FINE=-0.28, AM=1, AA=0, DA=34, NOISE=0.4, CUT=18, RES=0.3,
    FMR=24, FMD=60, A=0, D=38, ON=0.7, CUTN=105, RESN=0.3, AN=0, DN=39)
snd('CR', 'TECHNO', 'Noise Crash', P0=85, P1=82, INV=11.5, AM=1, AA=0, DA=36, NOISE=0.5, CUT=20, RES=0.3, FMR=24,
    FMD=60, A=0, D=40, ON=0.9, CUTN=95, RESN=0.2, AN=0, DN=48)
snd('CR', 'TECHNO', 'Metal Ride', P0=84, P1=82, INV=13, FINE=0, AM=0.6, AA=0, DA=50, NOISE=0.05, CUT=24, RES=0.65,
    FMR=30, FMD=200, A=0, D=48, ON=0.15, CUTN=110, RESN=0.3, AN=0, DN=40)
snd('CR', 'TECHNO', 'Swell', P0=80, P1=78, INV=11.5, AM=1, AA=20, DA=46, NOISE=0.3, CUT=20, RES=0.4, FMR=24,
    FMD=60, A=45, D=45, ON=0.7, CUTN=90, RESN=0.4, AN=50, DN=45)
snd('CR', 'AMBIENT', 'Gong', P0=60, P1=58, INV=6.5, FINE=0.2, AM=1, AA=20, DA=58, NOISE=0, CUT=15, RES=0.45,
    FMR=-20, FMD=100, A=10, D=58, ON=0.1, CUTN=90, RESN=0.3, AN=0, DN=50)
snd('CR', 'AMBIENT', 'Wind', P0=80, P1=78, INV=11.5, AM=0, NOISE=1, CUT=10, RES=0.5, FMR=-30, FMD=300, A=40, D=55,
    ON=1, CUTN=80, RESN=0.4, AN=52, DN=55)
snd('CR', 'AMBIENT', 'Bell', P0=96, P1=94, INV=19, FINE=0.1, AM=0.8, AA=0, DA=52, NOISE=0, CUT=6, RES=0.5,
    FMR=24, FMD=0, A=0, D=54, ON=0, CUTN=100, RESN=0.3, AN=0, DN=40)
snd('CR', 'INDUS', 'Sheet Metal', P0=70, P1=66, INV=6.5, FINE=0.5, AM=1, AA=0, DA=50, NOISE=0.2, CUT=30, RES=0.65,
    FMR=70, FMD=500, A=0, D=50, ON=0.3, CUTN=90, RESN=0.5, AN=0, DN=45)
snd('CR', 'INDUS', 'Hiss Blast', P0=75, P1=72, INV=11.5, AM=1, AA=0, DA=40, NOISE=0.6, CUT=25, RES=0.6, FMR=80,
    FMD=400, A=0, D=45, ON=0.95, CUTN=70, RESN=0.6, AN=0, DN=50)
snd('CR', 'INDUS', 'Clang', P0=64, P1=68, INV=13.5, FINE=0.6, AM=1, AA=0, DA=44, NOISE=0.1, CUT=34, RES=0.6,
    FMR=40, FMD=400, A=0, D=44, ON=0.1, CUTN=100, RESN=0.3, AN=0, DN=40)

# ================================================================ artists' kits (two sounds a track each)
# Inspired by the drum sounds of their records, rebuilt with this engine's voices: nothing sampled or copied.

# ---- Kraftwerk: clean, dry electronic drums; noise snares, ticking hats, pitched synth toms, metal clangs
snd('BD', 'KRAFTWERK', 'Robot Kick', P0=33, P1=33, PMD=900, FD0=15, FD1=18, WAV=0, CUT0=70, CUT1=60, RES=0.2,
    FMD=600, DEC=33, SAT=2.5, CLIP=-1)
snd('BD', 'KRAFTWERK', 'Boom', P0=30, P1=29, PMD=1400, FD0=20, FD1=22, WAV=0, CUT0=60, CUT1=55, RES=0.3, FMD=800,
    DEC=37, SAT=3, CLIP=-1)
snd('SD', 'KRAFTWERK', 'Noise Snare', P0=60, P1=62, PENV=1, NS=0, CUT0=120, CUT1=124, RES=0.1, FENV=3000, DEC0=27,
    DEC1=25, NSBAL=0.85, SAT=3)
snd('SD', 'KRAFTWERK', 'Zap Snare', P0=67, P1=70, PENV=4, NS=200, CUT0=105, CUT1=110, RES=0.5, FENV=2500, DEC0=28,
    DEC1=27, NSBAL=0.4, SAT=3)
snd('CH', 'KRAFTWERK', 'Tick', P=104, INV=7, NOISE=0.95, CUT=18, RES=0.2, FMD=0, A=0, D=11)
snd('CH', 'KRAFTWERK', 'Chirp', P=108, INV=12, NOISE=0.3, CUT=10, RES=0.5, FMR=70, FMD=300, A=0, D=14)
snd('OH', 'KRAFTWERK', 'Hiss', P=102, INV=7, NOISE=1, CUT=16, RES=0.2, FMD=0, A=6, D=29)
snd('OH', 'KRAFTWERK', 'Breath', P=80, INV=7, NOISE=1, CUT=17, RES=0.5, FMR=-30, FMD=300, A=42, D=40)
snd('T1', 'KRAFTWERK', 'Synth Tom', P0=69, P1=72, PENV=2.5, WAV=0, CUT0=75, CUT1=75, RES=0.3, FENV=1500, DEC=31,
    SAT=2)
snd('T1', 'KRAFTWERK', 'Pew', P0=84, P1=88, PENV=5, WAV=0.2, CUT0=90, CUT1=90, RES=0.2, FENV=1000, DEC=29, SAT=2)
snd('T2', 'KRAFTWERK', 'Low Tom', P0=57, P1=54, PENV=2.5, WAV=0, CUT0=60, CUT1=60, RES=0.3, FENV=1200, DEC=33,
    SAT=2)
snd('T2', 'KRAFTWERK', 'Bleep', P0=79, P1=83, PENV=0.05, WAV=1, PW=0, CUT0=80, CUT1=80, RES=0.4, FENV=500, DEC=25,
    SAT=1.5)
snd('CR', 'KRAFTWERK', 'Clang', P0=66, P1=70, INV=6, FINE=0.1, AM=1, AA=0, DA=46, NOISE=0.05, CUT=25, RES=0.5,
    FMR=24, FMD=60, A=0, D=44, ON=0.15, CUTN=100, RESN=0.3, AN=0, DN=38)
snd('CR', 'KRAFTWERK', 'Anvil', P0=76, P1=73, INV=13, FINE=0, AM=1, AA=0, DA=38, NOISE=0, CUT=20, RES=0.5,
    FMR=24, FMD=60, A=0, D=36, ON=0.05, CUTN=100, RESN=0.3, AN=0, DN=30)

# ---- Einstuerzende Neubauten: struck metal, springs, drills and grinders, oil drums, sheets of steel
snd('BD', 'NEUBAUTEN', 'Steel Kick', P0=30, P1=27, PMD=3500, FD0=14, FD1=18, WAV=1, CUT0=115, CUT1=100, RES=0.9,
    FMD=4500, DEC=36, SAT=16, CLIP=0.5)
snd('BD', 'NEUBAUTEN', 'Barrel', P0=26, P1=24, PMD=1500, FD0=22, FD1=25, WAV=0.5, CUT0=70, CUT1=60, RES=0.95,
    FMD=2500, DEC=40, SAT=12, CLIP=0.8)
snd('SD', 'NEUBAUTEN', 'Spring', P0=82, P1=86, PENV=3, NS=3500, CUT0=115, CUT1=125, RES=0.92, FENV=3500, DEC0=29,
    DEC1=27, NSBAL=0.45, SAT=14)
snd('SD', 'NEUBAUTEN', 'Scrap', P0=45, P1=47, PENV=5, NS=5000, CUT0=110, CUT1=127, RES=0.8, FENV=5000, DEC0=31,
    DEC1=33, NSBAL=0.6, SAT=16)
snd('CH', 'NEUBAUTEN', 'Drill', P=60, INV=1, FINE=0.5, NOISE=0.3, CUT=40, RES=0.6, FMR=88, FMD=500, A=2, D=26)
snd('CH', 'NEUBAUTEN', 'Chain', P=80, INV=11, FINE=0.3, NOISE=0.5, CUT=30, RES=0.6, FMR=20, FMD=450, A=8, D=22)
snd('OH', 'NEUBAUTEN', 'Grinder', P=70, INV=6.5, FINE=0.5, NOISE=0.7, CUT=35, RES=0.6, FMR=90, FMD=500, A=18, D=42)
snd('OH', 'NEUBAUTEN', 'Steam', P=104, INV=7, NOISE=1, CUT=12, RES=0.5, FMR=60, FMD=500, A=30, D=40)
snd('T1', 'NEUBAUTEN', 'Pipe', P0=66, P1=71, PENV=0.3, WAV=1, CUT0=85, CUT1=85, RES=0.95, FENV=2500, DEC=35, SAT=12)
snd('T1', 'NEUBAUTEN', 'Girder', P0=54, P1=58, PENV=1.5, WAV=0.9, CUT0=70, CUT1=70, RES=0.97, FENV=4000, DEC=37,
    SAT=16)
snd('T2', 'NEUBAUTEN', 'Oil Drum', P0=41, P1=39, PENV=2, WAV=0.6, PW=0.5, CUT0=55, CUT1=55, RES=0.9, FENV=3500,
    DEC=38, SAT=14)
snd('T2', 'NEUBAUTEN', 'Tank Hit', P0=48, P1=45, PENV=4, WAV=1, PW=-0.6, CUT0=70, CUT1=70, RES=0.92, FENV=5000,
    DEC=34, SAT=16)
snd('CR', 'NEUBAUTEN', 'Sheet', P0=62, P1=58, INV=6.5, FINE=0.55, AM=1, AA=0, DA=52, NOISE=0.25, CUT=32, RES=0.6,
    FMR=75, FMD=500, A=0, D=52, ON=0.35, CUTN=85, RESN=0.5, AN=0, DN=46)
snd('CR', 'NEUBAUTEN', 'Collapse', P0=55, P1=52, INV=1, FINE=0.6, AM=1, AA=10, DA=55, NOISE=0.6, CUT=25, RES=0.5,
    FMR=85, FMD=500, A=0, D=56, ON=0.6, CUTN=70, RESN=0.5, AN=0, DN=54)

# ---- Joy Division: dry, tight, gated drums; a hissing spray for a hat, Syndrum sweeps, deep floor toms
snd('BD', 'JOY DIV', 'Dry Kick', P0=37, P1=35, PMD=1800, FD0=11, FD1=13, WAV=0, CUT0=85, CUT1=80, RES=0.3,
    FMD=2000, DEC=31.5, SAT=5, CLIP=-0.5)
snd('BD', 'JOY DIV', 'Room Kick', P0=34, P1=32, PMD=1200, FD0=14, FD1=16, WAV=0, CUT0=70, CUT1=65, RES=0.4,
    FMD=1200, DEC=34.5, SAT=4, CLIP=-1)
snd('SD', 'JOY DIV', 'Gated Snare', P0=63, P1=65, PENV=1.2, NS=300, CUT0=108, CUT1=112, RES=0.35, FENV=3000,
    DEC0=27.5, DEC1=26, NSBAL=0.55, SAT=9)
snd('SD', 'JOY DIV', 'Hannett Snr', P0=58, P1=60, PENV=2, NS=0, CUT0=100, CUT1=105, RES=0.5, FENV=2500, DEC0=29,
    DEC1=31, NSBAL=0.45, SAT=6)
snd('CH', 'JOY DIV', 'Spray', P=106, INV=7, NOISE=1, CUT=14, RES=0.15, FMD=0, A=12, D=19)
snd('CH', 'JOY DIV', 'Tight Hat', P=96, INV=7, NOISE=0.6, CUT=22, RES=0.35, FMD=0, A=0, D=14)
snd('OH', 'JOY DIV', 'Wash Hat', P=98, INV=7, NOISE=0.7, CUT=18, RES=0.3, FMD=0, A=0, D=34)
snd('OH', 'JOY DIV', 'Long Spray', P=106, INV=7, NOISE=1, CUT=12, RES=0.2, FMD=0, A=22, D=33)
snd('T1', 'JOY DIV', 'Syndrum', P0=74, P1=77, PENV=5, WAV=0, CUT0=95, CUT1=95, RES=0.2, FENV=800, DEC=33, SAT=2)
snd('T1', 'JOY DIV', 'Rack Tom', P0=62, P1=65, PENV=1.3, WAV=0.1, CUT0=60, CUT1=60, RES=0.35, FENV=1800, DEC=32.5,
    SAT=4)
snd('T2', 'JOY DIV', 'Floor Tom', P0=48, P1=46, PENV=1.6, WAV=0.1, CUT0=50, CUT1=50, RES=0.4, FENV=1800, DEC=35,
    SAT=5)
snd('T2', 'JOY DIV', 'Syn Low', P0=60, P1=57, PENV=5, WAV=0, CUT0=80, CUT1=80, RES=0.2, FENV=700, DEC=34, SAT=2)
snd('CR', 'JOY DIV', 'Crash', P0=82, P1=79, INV=11.5, FINE=-0.28, AM=1, AA=0, DA=40, NOISE=0.35, CUT=18, RES=0.35,
    FMR=24, FMD=60, A=0, D=44, ON=0.65, CUTN=100, RESN=0.3, AN=0, DN=45)
snd('CR', 'JOY DIV', 'Ride', P0=86, P1=85, INV=19, FINE=0.2, AM=0.4, AA=0, DA=44, NOISE=0.15, CUT=18, RES=0.5,
    FMR=24, FMD=60, A=0, D=46, ON=0.3, CUTN=105, RESN=0.3, AN=0, DN=40)

# ---- Prince: a punchy drum machine kick, a tuned-up snare, tight hats, cowbell, claps, a pulse bass for the toms
snd('BD', 'PRINCE', 'Linn Kick', P0=35, P1=34, PMD=2200, FD0=11, FD1=12, WAV=0, CUT0=95, CUT1=90, RES=0.25,
    FMD=2500, DEC=32.5, SAT=4, CLIP=-0.6)
snd('BD', 'PRINCE', 'Deep Linn', P0=32, P1=31, PMD=1600, FD0=14, FD1=15, WAV=0, CUT0=80, CUT1=75, RES=0.3,
    FMD=1500, DEC=35, SAT=4, CLIP=-1)
snd('SD', 'PRINCE', 'Linn Snare', P0=69, P1=72, PENV=1.4, NS=400, CUT0=115, CUT1=118, RES=0.3, FENV=3500, DEC0=30,
    DEC1=28, NSBAL=0.55, SAT=7)
snd('SD', 'PRINCE', 'Big Snare', P0=62, P1=64, PENV=2, NS=600, CUT0=112, CUT1=116, RES=0.35, FENV=4000, DEC0=33,
    DEC1=31, NSBAL=0.6, SAT=6)
snd('CH', 'PRINCE', 'Linn Hat', P=100, INV=7, NOISE=0.75, CUT=20, RES=0.3, FMD=0, A=0, D=14.5)
snd('CH', 'PRINCE', 'Shaker', P=103, INV=7, NOISE=0.9, CUT=20, RES=0.2, FMD=0, A=16, D=19)
snd('OH', 'PRINCE', 'Cowbell', P=73, INV=7, FINE=-0.2, NOISE=0, CUT=12, RES=0.4, FMD=0, A=0, D=27)
snd('OH', 'PRINCE', 'Open Hat', P=100, INV=7, NOISE=0.65, CUT=20, RES=0.3, FMD=0, A=0, D=32)
snd('T1', 'PRINCE', 'Linn Tom', P0=69, P1=72, PENV=0.9, WAV=0, CUT0=70, CUT1=70, RES=0.3, FENV=1500, DEC=31, SAT=3)
snd('T1', 'PRINCE', 'Conga', P0=71, P1=74, PENV=0.3, WAV=0.1, CUT0=72, CUT1=72, RES=0.45, FENV=1000, DEC=28,
    SAT=2.5)
snd('T2', 'PRINCE', 'Low Tom', P0=60, P1=57, PENV=1, WAV=0, CUT0=60, CUT1=60, RES=0.3, FENV=1300, DEC=33, SAT=3)
snd('T2', 'PRINCE', 'Pulse Bass', P0=40, P1=43, PENV=0.05, WAV=1, PW=-0.3, CUT0=45, CUT1=55, RES=0.7, FENV=2500,
    DEC=33, SAT=5)
snd('CR', 'PRINCE', 'Clap', P0=80, P1=80, INV=11.5, AM=0, AA=0, DA=30, NOISE=0.5, CUT=20, RES=0.3, FMR=24, FMD=60,
    A=0, D=30, ON=1, CUTN=98, RESN=0.55, AN=3, DN=31.5)
snd('CR', 'PRINCE', 'Crash', P0=84, P1=81, INV=11.5, FINE=-0.28, AM=1, AA=0, DA=40, NOISE=0.35, CUT=20, RES=0.35,
    FMR=24, FMD=60, A=0, D=45, ON=0.7, CUTN=104, RESN=0.3, AN=0, DN=46)

# ---- The Cure: roomy kick and snare, flanged hats, tribal floor toms, long washes
snd('BD', 'THE CURE', 'Boom', P0=31, P1=30, PMD=1200, FD0=16, FD1=18, WAV=0, CUT0=65, CUT1=60, RES=0.35, FMD=900,
    DEC=37, SAT=4, CLIP=-1)
snd('BD', 'THE CURE', 'Tight Kick', P0=36, P1=34, PMD=1800, FD0=12, FD1=13, WAV=0, CUT0=85, CUT1=85, RES=0.3,
    FMD=1800, DEC=32, SAT=5, CLIP=-1)
snd('SD', 'THE CURE', 'Room Snare', P0=61, P1=63, PENV=1.5, NS=300, CUT0=104, CUT1=108, RES=0.3, FENV=3000,
    DEC0=32, DEC1=30, NSBAL=0.55, SAT=6)
snd('SD', 'THE CURE', 'Flange Snr', P0=66, P1=69, PENV=2.5, NS=0, CUT0=95, CUT1=105, RES=0.6, FENV=2000, DEC0=30,
    DEC1=32, NSBAL=0.5, SAT=4)
snd('CH', 'THE CURE', 'Flange Hat', P=99, INV=7, NOISE=0.65, CUT=20, RES=0.4, FMR=5, FMD=200, A=0, D=16)
snd('CH', 'THE CURE', 'Shimmer', P=104, INV=7, NOISE=0.5, CUT=15, RES=0.5, FMR=10, FMD=350, A=0, D=20)
snd('OH', 'THE CURE', 'Open Hat', P=98, INV=7, NOISE=0.6, CUT=20, RES=0.4, FMR=0, FMD=250, A=0, D=36)
snd('OH', 'THE CURE', 'Swirl', P=95, INV=7, NOISE=0.8, CUT=16, RES=0.5, FMR=-15, FMD=400, A=10, D=42)
snd('T1', 'THE CURE', 'Tribal Hi', P0=58, P1=61, PENV=1.2, WAV=0, CUT0=55, CUT1=55, RES=0.4, FENV=1800, DEC=35,
    SAT=5)
snd('T1', 'THE CURE', 'Synth Tom', P0=66, P1=69, PENV=3, WAV=0, CUT0=70, CUT1=70, RES=0.3, FENV=1200, DEC=33, SAT=2)
snd('T2', 'THE CURE', 'Tribal Lo', P0=44, P1=42, PENV=1.4, WAV=0.1, CUT0=45, CUT1=45, RES=0.45, FENV=2000, DEC=38,
    SAT=6)
snd('T2', 'THE CURE', 'Mid Tom', P0=52, P1=50, PENV=1.2, WAV=0, CUT0=50, CUT1=50, RES=0.35, FENV=1500, DEC=35,
    SAT=4)
snd('CR', 'THE CURE', 'Wash', P0=78, P1=75, INV=11.5, FINE=-0.28, AM=1, AA=0, DA=46, NOISE=0.3, CUT=18, RES=0.4,
    FMR=-10, FMD=200, A=0, D=52, ON=0.55, CUTN=95, RESN=0.35, AN=0, DN=52)
snd('CR', 'THE CURE', 'Ride', P0=88, P1=86, INV=19, FINE=0.15, AM=0.3, AA=0, DA=46, NOISE=0.1, CUT=20, RES=0.5,
    FMR=24, FMD=60, A=0, D=47, ON=0.2, CUTN=110, RESN=0.3, AN=0, DN=40)
