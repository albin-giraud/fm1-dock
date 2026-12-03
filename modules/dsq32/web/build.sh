#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The emulator page's dsq32.wasm: the module on the fake host (test/fakehost.c), for WebAssembly.
# With dsq32_presets.h present it carries NI's snapshots: keep that page to yourself, or add -DDSQ_NO_FACTORY.
set -e
cd "$(dirname "$0")"
ROOT=../../..
clang --target=wasm32 -O2 -nostdlib -ffreestanding -Wall -Wno-unused-function -Wno-unused-parameter "$@" \
  -I../test -I.. -I$ROOT/firmware/dock -I$ROOT/firmware/gen \
  -Wl,--no-entry -Wl,-z,stack-size=131072 -Wl,--initial-memory=4194304 ../test/fakehost.c -o dsq32.wasm
ls -l dsq32.wasm
