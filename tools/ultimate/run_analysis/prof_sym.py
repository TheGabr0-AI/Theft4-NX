"""Symbolised CPU profile (U21: and each function's estimated ms a frame) per thread over the intervals whose game fps is in [lo, hi) (street: 0-12).
python prof_sym.py <rex_profile.log> <elf> [lo] [hi] [threads=6] [funcs=12]"""
import bisect, re, subprocess, sys
from collections import Counter, defaultdict

prof, elf = sys.argv[1], sys.argv[2]
lo = float(sys.argv[3]) if len(sys.argv) > 3 else 0
hi = float(sys.argv[4]) if len(sys.argv) > 4 else 12
NT = int(sys.argv[5]) if len(sys.argv) > 5 else 6
NF = int(sys.argv[6]) if len(sys.argv) > 6 else 12
nm = r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe'
syms = []
for line in subprocess.run([nm, '-n', '-C', '--defined-only', elf], capture_output=True, text=True).stdout.splitlines():
    p = line.split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW':
        syms.append((int(p[0], 16), p[2]))
syms.sort()
addrs = [a for a, _ in syms]


def name(pc):
    i = bisect.bisect_right(addrs, pc) - 1
    return syms[i][1][:110] if i >= 0 else '?'


HEAD = re.compile(r'^==== ([\d.]+) s \| mode: (\w+) \| game ([\d.]+) fps')
THREAD = re.compile(r'^-- thread (\d+) "([^"]*)": CPU ([\d.]+)%')
PC = re.compile(r'^\s+([\d.]+)%\s+pc image\+0x([0-9a-f]+) x(\d+)')
use = False
thr = None
cpu = defaultdict(list)
funcs = defaultdict(Counter)
intervals = 0
fps = []
for line in open(prof, encoding='utf-8', errors='replace'):
    m = HEAD.match(line)
    if m:
        use = m[2] != 'startup' and lo <= float(m[3]) < hi
        intervals += use
        if use:
            fps.append(float(m[3]))
        thr = None
        continue
    if not use:
        continue
    m = THREAD.match(line)
    if m:
        thr = f'{m[2]}#{m[1]}'
        cpu[thr].append(float(m[3]))
        continue
    m = PC.match(line)
    if m and thr:
        funcs[thr][name(int(m[2], 16))] += int(m[3])
mean_fps = sum(fps) / len(fps) if fps else 0
frame_ms = 1000.0 / mean_fps if mean_fps else 0
print(f'{intervals} intervals with game fps in [{lo}, {hi}); mean {mean_fps:.2f} fps ({frame_ms:.1f} ms a frame)')
print('per function: % of the thread samples, then ms a frame = thread CPU x share x frame time (an estimate)')
for t in sorted(cpu, key=lambda t: -sum(cpu[t]) / intervals)[:NT]:
    tot = sum(funcs[t].values())
    print(f'\n== {t}: CPU {sum(cpu[t]) / intervals:.1f}% of a core (mean over the intervals), {tot} samples')
    core = sum(cpu[t]) / intervals / 100.0
    for f, n in funcs[t].most_common(NF):
        share = n / max(1, tot)
        print(f'  {100 * share:5.1f}%  {core * share * frame_ms:6.2f} ms  {f}')
