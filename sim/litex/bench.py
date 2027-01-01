#!/usr/bin/env python3
"""Per-frame cycle statistics for one image: L3 (litex_sim log) and L2 (rv32sim) side by side.

  bench.py l3parse <log> <first> <last>                 -> JSON list of per-frame cycles on stdout
  bench.py l2 <rv32sim> <image> <first> <last> [csv]    -> run rv32sim, JSON list of per-frame model cycles
  bench.py merge --tag T --image I --frames A-B --l3-log L --l2-csv C --out J [--fidelity F] [--note N]

Frame n cycles = (cycle of the ctrl_scratch write of n) - (cycle of the write of n-1): the work of game frame n.
L3 log lines:  L3 FRAME <n> cyc=<c> since_start=<s>   (sim/litex/soc_l3.py).
L2: instr*cpi + (imiss+dmiss)*penalty from the rv32sim --frame-csv rows (same formula as rv32sim model_cycles).
fps = sys_clk_hz / mean cycles per frame (sys_clk_hz from config/memmap.json).
merge also reports frames >= GAME_FROM (26: the actual game frames, after the title/demo start-up and the screen melt).
"""
import csv
import hashlib
import json
import math
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CLK = float(json.load(open(os.path.join(ROOT, "config", "memmap.json"), encoding="utf-8"))["sys_clk_hz"])
GAME_FROM = 26
CPI_MILLI, PENALTY = 1300, 20   # rv32sim defaults


def stats(v):
    s = sorted(v)
    n = len(s)
    mean = sum(v) / n
    p95 = s[min(n - 1, math.ceil(0.95 * n) - 1)]
    return {"mean": mean, "p95": p95, "min": s[0], "max": s[-1], "fps": CLK / mean}


def l3_frames(log, first, last):
    cycle_at_frame = {}
    for line in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"L3 FRAME (\d+) cyc=(\d+)", line)
        if m:
            cycle_at_frame.setdefault(int(m.group(1)), int(m.group(2)))
    need = range(first - 1, last + 1)
    miss = [n for n in need if n not in cycle_at_frame]
    if miss:
        raise SystemExit("L3 log lacks frame events %s" % miss[:5])
    return [cycle_at_frame[n] - cycle_at_frame[n - 1] for n in range(first, last + 1)]


def l2_frames(csv_path, first, last):
    rows = {}
    with open(csv_path, newline="") as f:
        for r in csv.DictReader(f):
            rows[int(r["frame"])] = r
    out = []
    for n in range(first, last + 1):
        r = rows[n]
        out.append(int(r["instr"]) * CPI_MILLI // 1000 + (int(r["imiss"]) + int(r["dmiss"])) * PENALTY)
    return out


def sha16(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()[:16]


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    if args[0] == "l3parse":
        print(json.dumps(l3_frames(args[1], int(args[2]), int(args[3]))))
    elif args[0] == "l2":
        sim, img, first, last = args[1], args[2], int(args[3]), int(args[4])
        csv_path = args[5] if len(args) > 5 else "/tmp/bench_l2.csv"
        subprocess.check_call([sim, "--stop-frame", str(last), "--frame-csv", csv_path, "--quiet", img],
                              stdout=subprocess.DEVNULL)
        print(json.dumps(l2_frames(csv_path, first, last)))
    elif args[0] == "merge":
        options = dict(zip(args[1::2], args[2::2]))
        first, last = (int(x) for x in options["--frames"].split("-"))
        l3 = l3_frames(options["--l3-log"], first, last)
        l2 = l2_frames(options["--l2-csv"], first, last)
        res = {
            "tag": options["--tag"],
            "date": time.strftime("%Y-%m-%d %H:%M"),
            "image": options["--image"],
            "image_sha256_16": sha16(options["--image"]),
            "fidelity": options.get("--fidelity", ""),
            "note": options.get("--note", ""),
            "frames": list(range(first, last + 1)),
            "clk_hz": CLK,
            "l3": {"level": "L3", "cycles": l3, **stats(l3)},
            "l2": {"level": "L2", "model": "cpi 1.3, miss penalty 20", "cycles": l2, **stats(l2)},
        }
        g = max(first, GAME_FROM) - first
        if g < len(l3):
            res["game_from"] = first + g
            res["l3_game"] = {"level": "L3", **stats(l3[g:])}
            res["l2_game"] = {"level": "L2", **stats(l2[g:])}
        with open(options["--out"], "w") as f:
            json.dump(res, f, indent=1)
        print("bench %s frames %d-%d: L3 mean %.2f M (p95 %.2f M) = %.2f fps | L2 mean %.2f M (p95 %.2f M) = %.2f fps | %s"
              % (res["tag"], first, last, res["l3"]["mean"] / 1e6, res["l3"]["p95"] / 1e6, res["l3"]["fps"],
                 res["l2"]["mean"] / 1e6, res["l2"]["p95"] / 1e6, res["l2"]["fps"], res["fidelity"]))
        print("  @%.2f MHz" % (CLK / 1e6))
        if "l3_game" in res:
            print("  frames %d-%d (game): L3 mean %.2f M (p95 %.2f M) = %.2f fps | L2 mean %.2f M = %.2f fps"
                  % (res["game_from"], last, res["l3_game"]["mean"] / 1e6, res["l3_game"]["p95"] / 1e6,
                     res["l3_game"]["fps"], res["l2_game"]["mean"] / 1e6, res["l2_game"]["fps"]))
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
