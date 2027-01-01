"""Statistics of the per-frame phase timings dumped by tools/l5_prof.ps1.

usage: python tools/l5_prof.py perf.txt [other_perf.txt ...]
Frames are matched by gametic (rt_demo draws one frame per tic), so several runs compare the same scenes.
"""
import re
import sys

WORDS = 8
RING = 6000
CLK_KHZ = 65000.0       # for dumps without a "clk_hz" line
FIRST_TIC = 40          # skip the screen wipe at the start of the demo
NAMES = ("logic", "view", "walls", "floors", "sprites", "wait")


def load(path):
    words = [int(x, 16) for x in re.findall(r"^0x[0-9a-f]{8}: 0x([0-9a-f]{8})", open(path).read(), re.M)]
    count = words[0]
    m = re.search(r"^clk_hz (\d+)", open(path).read(), re.M)
    clk_khz = int(m.group(1)) / 1000.0 if m else CLK_KHZ
    frames = {}
    for n in range(max(1, count - RING + 1), count):
        a = words[1 + WORDS * ((n - 1) % RING):][:WORDS]
        b = words[1 + WORDS * (n % RING):][:WORDS]
        if b[1] >= FIRST_TIC:
            frames[b[1]] = [((b[0] - a[0]) & 0xFFFFFFFF) / clk_khz] + [v / clk_khz for v in b[2:8]]
    return frames


def pct(values, q):
    s = sorted(values)
    return s[int(q * (len(s) - 1))]


def report(path, rows):
    total = [r[0] for r in rows]
    mean = sum(total) / len(total)
    print(f"{path}: {len(rows)} frames, {1000 / mean:.2f} fps")
    slow = [r for r in rows if r[0] >= pct(total, 0.95)]
    print(f"  {'ms':8s} {'mean':>7s} {'p50':>7s} {'p95':>7s} {'max':>7s} {'slowest 5% mean':>16s}")
    columns = [("frame", 0)] + [(n, i + 1) for i, n in enumerate(NAMES)]
    for name, i in columns:
        v = [r[i] for r in rows]
        print(f"  {name:8s} {sum(v) / len(v):7.1f} {pct(v, .5):7.1f} {pct(v, .95):7.1f} {max(v):7.1f} "
              f"{sum(r[i] for r in slow) / len(slow):16.1f}")
    other = [r[0] - r[1] - r[2] - r[6] for r in rows]
    print(f"  {'other':8s} {sum(other) / len(other):7.1f} {pct(other, .5):7.1f} {pct(other, .95):7.1f} "
          f"{max(other):7.1f}   (frame - logic - view - wait)")


def main():
    runs = [load(p) for p in sys.argv[1:]]
    common = set(runs[0])
    for r in runs[1:]:
        common &= set(r)
    for path, run in zip(sys.argv[1:], runs):
        report(path, [run[t] for t in sorted(common)])


if __name__ == "__main__":
    main()
