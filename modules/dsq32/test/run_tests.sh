#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# DSQ-32's host tests: an integer-only build, a render of each preset (peaks, clipping), the module on a fake
# host (screenshots, the MIDI clock), and a 32-bit cross-compile that must call nothing outside the module.
#   sh modules/dsq32/test/run_tests.sh        (outputs in modules/dsq32/test/out/)
set -e
cd "$(dirname "$0")"
mkdir -p out
ROOT=../../..
INC="-I. -I.. -I$ROOT/firmware/dock -I$ROOT/firmware/gen"
cc -O2 -Wall -Wextra -Wno-unused-function -mgeneral-regs-only $INC render.c -o out/render     # no float anywhere
n=$(cc -E -dM $INC -include presets_any.h -x c /dev/null 2>/dev/null | grep -c DSQ_HAVE_FACTORY || true)
cnt=4; [ "$n" -gt 0 ] && cnt=30
i=1; while [ "$i" -lt "$cnt" ]; do out/render "$i" 6 128 "out/preset$i.wav"; i=$((i + 1)); done
na=$(grep -o 'DSQ_NARTIST [0-9]*' ../dsq_presets_artist.h | cut -d' ' -f2)
i=0; while [ "$i" -lt "$na" ]; do out/render "a$i" 8 0 "out/artist$i.wav"; i=$((i + 1)); done
cc -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -DNATIVE_TEST $INC fakehost.c -o out/fakehost
(cd out && ./fakehost)
cc -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter $INC kits.c -o out/kits && out/kits out/kits.wav 2>/dev/null
cc -O2 -Wno-unused-function $INC voicelab.c -o out/voicelab -lm
python3 -I ../tools/sounds.py lab | sed 's/#.*//' | out/voicelab | awk '{ if ($3+0 > 2 || $3+0 < -8) bad++ } END { print NR " track sounds measured, " bad+0 " outside -8..+2 dB"; exit bad > 0 }'
for f in dsq_engine dsq32; do
  clang --target=riscv32 -march=rv32im -mabi=ilp32 -O2 -ffreestanding -fno-builtin $INC -c ../$f.c -o out/$f.rv32.o
done
ext=$(llvm-nm -u out/dsq_engine.rv32.o out/dsq32.rv32.o | grep ' U ' | grep -v ' dsq_' || true)
[ -z "$ext" ] && echo "rv32: no external calls (no float, no 64-bit division, no libc)" || { echo "external calls: $ext"; exit 1; }
