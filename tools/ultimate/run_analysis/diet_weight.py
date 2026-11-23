"""U29: a static forecast of a codegen change from two ELFs and a console profile.

For each thread of a console rex_profile.log (the stack sampler's pc samples, named with the ELF of that run), every
sampled function's machine-code size in ELF A and in ELF B (aarch64 nm -S; the same symbol names: sub_XXXXXXXX, the
host functions). The forecast per thread is the sample-weighted size ratio B/A over the functions present in both
(code size stands in for instructions run: a proxy, not a measurement). Functions whose size is the same in both
(host code, untouched by the generator) count as 1.0.

  python diet_weight.py <rex_profile.log> <profile_elf> <elf_A> <elf_B> [lo_fps] [hi_fps]
"""
import bisect
import re
import subprocess
import sys
from collections import Counter, defaultdict

NM = r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe'


def symbols(elf, sized):
    out = subprocess.run([NM, '-n', '-S' if sized else '-n', '--defined-only', elf], capture_output=True,
                         text=True).stdout
    rows = []
    for line in out.splitlines():
        p = line.split()
        if sized and len(p) == 4 and p[2] in 'tTwW':
            rows.append((int(p[0], 16), int(p[1], 16), p[3]))
        elif not sized and len(p) == 3 and p[1] in 'tTwW':
            rows.append((int(p[0], 16), 0, p[2]))
    return rows


def main():
    prof, pelf, ea, eb = sys.argv[1:5]
    lo = float(sys.argv[5]) if len(sys.argv) > 5 else 0
    hi = float(sys.argv[6]) if len(sys.argv) > 6 else 1e9
    ps = sorted(symbols(pelf, False))
    addrs = [a for a, _, _ in ps]
    size_a = {n: s for _, s, n in symbols(ea, True)}
    size_b = {n: s for _, s, n in symbols(eb, True)}
    head = re.compile(r'^==== ([\d.]+) s \| mode: (\w+) \| game ([\d.]+) fps')
    thread = re.compile(r'^-- thread (\d+) "([^"]*)": CPU ([\d.]+)%')
    pc = re.compile(r'^\s+([\d.]+)%\s+pc image\+0x([0-9a-f]+) x(\d+)')
    use, thr = False, None
    funcs, cpu, n_int = defaultdict(Counter), defaultdict(float), 0
    for line in open(prof, encoding='utf-8', errors='replace'):
        m = head.match(line)
        if m:
            use = m[2] != 'startup' and lo <= float(m[3]) < hi
            n_int += use
            thr = None
            continue
        if not use:
            continue
        m = thread.match(line)
        if m:
            thr = m[2]
            cpu[thr] += float(m[3])
            continue
        m = pc.match(line)
        if m and thr:
            i = bisect.bisect_right(addrs, int(m[2], 16)) - 1
            if i >= 0:
                funcs[thr][ps[i][2]] += int(m[3])
    print(f'{n_int} intervals; per thread: samples, share of them in functions found in both ELFs, weighted B/A size')
    total_w, total_r = 0.0, 0.0
    for t in sorted(funcs, key=lambda t: -cpu[t])[:12]:
        c = funcs[t]
        n = sum(c.values())
        # A ratio outside 0.5-1.5 is not the same function measured twice (a stub in one ELF, a whole body in the
        # other: U29 had 64-byte A symbols for multi-KB B ones): left out like an unmatched name, and counted.
        found = {f: k for f, k in c.items() if size_a.get(f) and size_b.get(f) and 0.5 <= size_b[f] / size_a[f] <= 1.5}
        k = sum(found.values())
        if not k:
            continue
        ratio = sum(v * size_b[f] / size_a[f] for f, v in found.items()) / k
        core = cpu[t] / max(1, n_int)
        total_w += core
        total_r += core * ratio
        top = sorted(found.items(), key=lambda x: -x[1])[:5]
        print(f'{t[:24]:24} {core:5.1f} % of a core, {n:6} samples, {100 * k / n:5.1f} % matched, B/A {ratio:.3f}  '
              + ', '.join(f'{f[:14]} {size_a[f]}->{size_b[f]}' for f, _ in top))
    if total_w:
        print(f'CPU-weighted over these threads: B/A {total_r / total_w:.3f} (1.000 = no change)')


if __name__ == '__main__':
    main()
