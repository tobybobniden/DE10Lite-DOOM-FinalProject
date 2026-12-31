#!/usr/bin/env bash
# Build a profiling rt_demo (per-phase timers) into build/prof/<name>/.  Run from WSL:
#   bash tools/l5_prof.sh <name> ["extra compiler flags"] [extra make arguments...]
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NAME="$1"; EXTRA="${2:-}"; shift; [ $# -gt 0 ] && shift
export PATH="$HOME/tools/xpack-riscv-none-elf-gcc-15.2.0-1/bin:$PATH"
OBJ="$HOME/build/de10lite_doom/sw_prof"
OUT="$ROOT/build/prof/$NAME"
rm -rf "$OBJ/fw" "$OUT"
make -s -C "$ROOT/sw" -j4 "$OUT/rt_demo.bin" OBJROOT="$OBJ" OUT_L2="$OUT" \
    FW_OPT="-O2 -flto -funroll-loops -DDE10_PROFILE -include $ROOT/sw/port/de10_prof.h $EXTRA" "$@"
ls -l "$OUT/rt_demo.bin"
