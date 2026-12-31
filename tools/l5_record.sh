#!/usr/bin/env bash
# Build a normal game that records every frame (time, game tics, inputs) into build/prof/play/.  Run from WSL.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PATH="$HOME/tools/xpack-riscv-none-elf-gcc-15.2.0-1/bin:$PATH"
OBJ="$HOME/build/de10lite_doom/sw_prof"
OUT="$ROOT/build/prof/play"
rm -rf "$OBJ/fw" "$OUT"
make -s -C "$ROOT/sw" -j4 "$OUT/rt_game.bin" OBJROOT="$OBJ" OUT_L2="$OUT" \
    FW_OPT="-O2 -flto -funroll-loops -DDE10_PROFILE -DDE10_RECORD -include $ROOT/sw/port/de10_prof.h"
ls -l "$OUT/rt_game.bin"
