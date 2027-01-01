"""Per-function cost from `rv32sim --pc-hist` output and `riscv-none-elf-nm -n` of the same firmware.

usage: python tools/pc_hist.py hist.txt symbols.txt [rows]
cycles = instructions * 1.3 + misses * 20 + stores * 14
"""
import bisect
import sys


def main():
    syms = []
    for line in open(sys.argv[2]):
        p = line.split()
        if len(p) == 3 and p[1] in "tT" and not p[2].startswith(".L"):
            syms.append((int(p[0], 16), p[2]))
    syms.sort()
    starts = [a for a, _ in syms]
    total = {}
    for line in open(sys.argv[1]):
        addr, *n = line.split()
        name = syms[bisect.bisect_right(starts, int(addr, 16)) - 1][1]
        t = total.setdefault(name, [0, 0, 0, 0])
        for i, v in enumerate(n):
            t[i] += int(v)

    def cyc(t):
        return t[0] * 1.3 + (t[1] + t[2]) * 20 + t[3] * 14

    everything = sum(map(cyc, total.values()))
    print(f"{'function':34s} {'share':>6s} {'instr%':>7s} {'imiss':>6s} {'dmiss':>6s} {'store':>6s}  (last three: % of this function's cycles)")
    rows = int(sys.argv[3]) if len(sys.argv) > 3 else 20
    for name, t in sorted(total.items(), key=lambda kv: -cyc(kv[1]))[:rows]:
        c = cyc(t)
        print(f"{name[:34]:34s} {100 * c / everything:5.1f}% {100 * t[0] * 1.3 / c:6.0f}% {100 * t[1] * 20 / c:5.0f}% "
              f"{100 * t[2] * 20 / c:5.0f}% {100 * t[3] * 14 / c:5.0f}%")


if __name__ == "__main__":
    main()
