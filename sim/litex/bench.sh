#!/bin/bash
# Game-frame benchmark: per-frame cycles of frames FIRST..LAST (default 11-40) on L3 (litex_sim) and L2 (rv32sim).
#
# Usage: sim/litex/bench.sh <tag> [--image <bin>] [--frames A-B] [--legacy] [--timeout <sec>] [--note <text>]
#   <tag>      output build/bench/<tag>.json (per-frame cycles, mean, P95, fps = sys_clk_hz / mean (config/memmap.json)) + log build/bench/<tag>.l3.log
#   --image    flash image (default build/l2/image.bin = deterministic clock + "-timedemo demo1")
#   --frames   frame range, default 11-40 (use 11-30 if the run exceeds ~15 minutes)
#   --legacy   old L3 fidelity (pixel clock = sys_clk, SDRAM timings at 100 MHz) instead of the board-like default
#              (pixel clock = sys_clk/2, SDRAM timings at sys_clk; sim/litex/soc_sim.py)
# Env: RV32SIM (default build/l2/rv32sim).  Run from WSL (or: wsl -d Ubuntu-22.04 -- bash sim/litex/bench.sh ...).
# L3 build dir: ~/build/de10lite_doom/bench_{new,legacy} (so the shared litex_sim dir is untouched).
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
TAG="${1:?usage: bench.sh <tag> [--image bin] [--frames A-B] [--legacy] [--timeout s] [--note text]}"; shift
IMAGE="$ROOT/build/l2/image.bin"; FRAMES=11-40; LEGACY=0; TIMEOUT=1500; NOTE=""
while [ $# -gt 0 ]; do
  case "$1" in
    --image) IMAGE="$(realpath "$2")"; shift 2;;
    --frames) FRAMES="$2"; shift 2;;
    --legacy) LEGACY=1; shift;;
    --timeout) TIMEOUT="$2"; shift 2;;
    --note) NOTE="$2"; shift 2;;
    *) echo "unknown option $1" >&2; exit 2;;
  esac
done
FIRST="${FRAMES%-*}"; LAST="${FRAMES#*-}"
OUT="$ROOT/build/bench"; mkdir -p "$OUT"
SIM="${RV32SIM:-$ROOT/build/l2/rv32sim}"
CLKHZ="$(python3 -c "import json,sys; print(int(json.load(open(sys.argv[1]))['sys_clk_hz']))" "$ROOT/config/memmap.json")"
if [ "$LEGACY" = 1 ]; then FID="legacy (pixel clk = sys_clk, SDRAM timings 100 MHz)"; BD="$HOME/build/de10lite_doom/bench_legacy"; XTRA=(-- --legacy-fidelity)
else FID="board-like (pixel clk = 2.5 sys periods (sim only; board 25.2 MHz), SDRAM timings at sys_clk_hz)"; BD="$HOME/build/de10lite_doom/bench_new"; XTRA=(); fi
T0=$(date +%s)
echo "[bench] $TAG: L2 rv32sim frames $FIRST-$LAST"
"$SIM" --clk-hz "$CLKHZ" --stop-frame "$LAST" --frame-csv "$OUT/$TAG.l2.csv" --quiet "$IMAGE" > /dev/null || { echo "[bench] rv32sim failed" >&2; exit 3; }
echo "[bench] $TAG: L3 litex_sim ($FID), stop after frame event $LAST"
# The sim stops itself with $finish at frame event $LAST (L3_STOP_FRAME/L3_STOP_AFTER are baked into the generated Verilog,
# so a changed LAST costs a Verilator rebuild); $finish also flushes the block-buffered $display lines of the log.
L3_STOP_FRAME="$LAST" L3_STOP_AFTER=2 bash "$HERE/run_sim.sh" --l3 --build "$BD" --ram-init "$IMAGE" --until "L3 STOP" --grace 1 \
  --timeout "$TIMEOUT" --log "$OUT/$TAG.l3.log" "${XTRA[@]}"
RC=$?
[ $RC -eq 0 ] || { echo "[bench] L3 run failed/timeout (rc=$RC), see $OUT/$TAG.l3.log" >&2; exit 4; }
python3 "$HERE/bench.py" merge --tag "$TAG" --image "$IMAGE" --frames "$FRAMES" --l3-log "$OUT/$TAG.l3.log" \
  --l2-csv "$OUT/$TAG.l2.csv" --out "$OUT/$TAG.json" --fidelity "$FID" --note "$NOTE" || exit 5
echo "[bench] done in $(( $(date +%s) - T0 )) s -> $OUT/$TAG.json"
