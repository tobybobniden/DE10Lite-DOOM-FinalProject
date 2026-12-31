"""Analysis of a play recording (tools/l5_record.ps1): board frame rate, mirror refresh rate and inputs.

usage: python tools/l5_record.py record.txt
"""
import re
import sys

WORDS = 8
RING = 60000
KEYPAD = ("y", "map", "enter", "esc", "run", "3", "2", "1",
          "fire", "right", "down", "left", "use", "strafe R", "forward", "strafe L")
BITS = ("KEY0", "KEY1") + tuple(f"SW{i}" for i in range(10)) + KEYPAD


def pct(values, q):
    s = sorted(values)
    return s[int(q * (len(s) - 1))]


def main():
    text = open(sys.argv[1]).read()
    words = [int(x, 16) for x in re.findall(r"^0x[0-9a-f]{8}: 0x([0-9a-f]{8})", text, re.M)]
    khz = int(re.search(r"^clk_hz (\d+)", text, re.M).group(1)) / 1000.0
    count = words[0]
    if count <= RING:       # the game keeps running while the dump is read: keep only the entries read
        count = min(count, (len(words) - 1) // WORDS)
    rows = []
    for n in range(max(1, count - RING + 1), count):
        a = words[1 + WORDS * ((n - 1) % RING):][:WORDS]
        b = words[1 + WORDS * (n % RING):][:WORDS]
        rows.append(dict(t=((b[0] - a[0]) & 0xFFFFFFFF) / khz, tics=b[1] - a[1], logic=b[2] / khz,
                         view=b[3] / khz, bits=b[4], tilt=b[6] & 0xFF, snap=b[7] / khz))
    # A level load or menu pause is not a frame: report it separately.
    stalls = [r["t"] for r in rows if r["t"] > 500]
    rows = [r for r in rows if r["t"] <= 500]
    total = sum(r["t"] for r in rows) / 1000.0
    t = [r["t"] for r in rows]
    print(f"frames {len(rows)}, {total:.0f} s recorded, {len(stalls)} pauses over 0.5 s")
    print(f"board: {len(rows) / total:.1f} fps; frame ms p50 {pct(t, .5):.1f}  p95 {pct(t, .95):.1f}  "
          f"p99 {pct(t, .99):.1f}  max {max(t):.1f}")
    for limit in (10, 20, 30):
        slow = sum(1 for v in t if v > 1000 / limit)
        print(f"  frames slower than {limit} fps: {100 * slow / len(t):.1f}%")
    snaps = [r["snap"] for r in rows if r["snap"] > 0]
    if snaps:
        print(f"mirror window: {len(snaps) / total:.2f} pictures/s ({len(rows) / len(snaps):.0f} board frames per "
              f"picture); each snapshot costs the board {sum(snaps) / len(snaps):.1f} ms")
    for name, key in (("game logic", "logic"), ("3D view", "view")):
        v = [r[key] for r in rows]
        print(f"{name}: mean {sum(v) / len(v):.1f} ms, p95 {pct(v, .95):.1f} ms")
    tics = [r["tics"] for r in rows]
    print("game tics per frame:", {k: tics.count(k) for k in sorted(set(tics))})
    print("tilt: left/right active {:.0f}% of frames, forward/back active {:.0f}%".format(
        100 * sum(1 for r in rows if r["tilt"] & 0xF != 1) / len(rows),
        100 * sum(1 for r in rows if r["tilt"] >> 4 != 1) / len(rows)))
    presses = {}
    for i, name in enumerate(BITS):
        lengths, run = [], 0.0
        for r in rows:
            if r["bits"] >> i & 1:
                run += r["t"]
            elif run:
                lengths.append(run)
                run = 0.0
        if run:
            lengths.append(run)
        if lengths:
            presses[name] = lengths
    print("inputs (presses, total s, median ms, one-frame presses):")
    for name, v in sorted(presses.items(), key=lambda kv: -sum(kv[1])):
        short = sum(1 for x in v if x < 40)
        print(f"  {name:9s} {len(v):4d} {sum(v) / 1000:7.1f} {pct(v, .5):7.0f} {short:4d}")


if __name__ == "__main__":
    main()
