"""U26: where threads block. Over the profile intervals whose game fps is in [lo, hi), per thread: the share of its
samples spent inside a kernel call (blocked), its CPU, the rest (ready but not running, an estimate), and the
symbolised "wait" stacks (the stacks of the samples taken inside a kernel call), weighted by their sample counts.
python prof_waits.py <rex_profile.log> <elf> [lo] [hi] [thread substrings, comma separated]"""
import bisect, re, subprocess, sys
from collections import Counter, defaultdict

prof, elf = sys.argv[1], sys.argv[2]
lo = float(sys.argv[3]) if len(sys.argv) > 3 else 0
hi = float(sys.argv[4]) if len(sys.argv) > 4 else 15.5
want = sys.argv[5].split(',') if len(sys.argv) > 5 else ['Main XThread', 'T4 Render', 'renut render', 'T4 TaskWkr']
nm = r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe'
syms = []
for line in subprocess.run([nm, '-n', '-C', '--defined-only', elf], capture_output=True, text=True).stdout.splitlines():
    p = line.split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW':
        syms.append((int(p[0], 16), p[2]))
syms.sort()
addrs = [a for a, _ in syms]


def name(off):
    i = bisect.bisect_right(addrs, off) - 1
    if i < 0:
        return '?'
    s = syms[i][1]
    m = re.search(r'n_([0-9A-F]{8})::f_sub', s)  # banjo::hot::n_X::f_sub_X<...>: the guest function
    return f'hot {m[1]}' if m else s.split('(')[0][:70]


HEAD = re.compile(r'^==== ([\d.]+) s \| mode: (\w+) \| game ([\d.]+) fps')
THREAD = re.compile(r'^-- thread \d+ "([^"]*)": CPU ([\d.]+)%')
COUNT = re.compile(r'^\s+(\d+) samples, (\d+)% waiting in the kernel')
WAIT = re.compile(r'^\s+([\d.]+)%  stack (.*)$')  # the 10-frame stacks; the blocked ones start in a wait
BLOCKING = ('Wait', 'cond_wait', 'nanosleep', 'WaitForFenceProgress', 'render_thread::')
use, thr, n_thr = False, None, 0
tot = defaultdict(lambda: [0, 0.0, 0.0])  # samples, in kernel, cpu x samples
waits = defaultdict(Counter)
for line in open(prof, encoding='utf-8', errors='replace'):
    m = HEAD.match(line)
    if m:
        use = m[2] != 'startup' and lo <= float(m[3]) < hi
        thr = None
        continue
    if not use:
        continue
    m = THREAD.match(line)
    if m:
        thr = m[1] if any(w in m[1] for w in want) else None
        cpu = float(m[2])
        continue
    if thr is None:
        continue
    m = COUNT.match(line)
    if m:
        n_thr = int(m[1])
        t = tot[thr]
        t[0] += n_thr
        t[1] += n_thr * int(m[2]) / 100.0
        t[2] += cpu * n_thr
        continue
    m = WAIT.match(line)
    if m:
        names = [name(int(x.split('+0x')[1], 16)) for x in m[2].split(' <- ') if '+0x' in x]
        if names and any(b in names[0] for b in BLOCKING):
            waits[thr][' <- '.join(x[:40] for x in names)] += float(m[1]) * n_thr / 100.0

for thr, (n, ker, cpux) in sorted(tot.items(), key=lambda kv: -kv[1][0]):
    cpu = cpux / n
    print(f'\n== {thr}: {n} samples; blocked {100 * ker / n:.1f} %, CPU {cpu:.1f} %, ready but not running ~{100 - 100 * ker / n - cpu:.1f} %')
    for stack, w in waits[thr].most_common(12):
        print(f'  {100 * w / n:5.1f} % of the time  {stack}')
