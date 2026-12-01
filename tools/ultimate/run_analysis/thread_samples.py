"""thread_samples.py ELF LOG THREADREGEX [min_fps max_fps [top_pcs]] (U44, doc 22 section 31): per-function self (pc) and inclusive (stack) samples of a thread
across the 10 s reports of rex_profile.log (normal intervals only; the 'during the hitches' blocks are skipped)."""
import bisect, re, subprocess, sys, collections
elf, log, tpat = sys.argv[1], sys.argv[2], re.compile(sys.argv[3])
lo, hi = (float(sys.argv[4]), float(sys.argv[5])) if len(sys.argv) > 5 else (0, 1e9)
nm = subprocess.run([r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe', '-C', '--defined-only', elf],
                    capture_output=True, text=True, errors='replace').stdout
syms = []
for l in nm.splitlines():
    p = l.split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW':
        syms.append((int(p[0], 16), p[2]))
syms.sort()
addrs = [a for a, _ in syms]


def fn(off):
    i = bisect.bisect_right(addrs, off) - 1
    return syms[i][1][:110] if i >= 0 else hex(off)


selfc = collections.Counter(); incl = collections.Counter(); waitc = collections.Counter(); pcs = collections.Counter()
tot = run = 0; ivals = 0
inint = False; inthr = False; samples = 0; running = 0
for line in open(log, encoding='utf-8', errors='replace'):
    if line.startswith('==== '):
        m = re.search(r'game ([\d.]+) fps', line)
        fps = float(m.group(1)) if m else 0
        inint = 'mode: normal' in line and lo <= fps <= hi
        ivals += inint
        inthr = False
        continue
    if line.startswith('== during'):
        inthr = False; continue
    if not inint:
        continue
    if line.startswith('-- thread'):
        m = re.match(r'-- thread \d+ "([^"]*)"', line)
        inthr = bool(m and tpat.search(m.group(1)))
        samples = running = 0
        continue
    if not inthr:
        continue
    m = re.match(r'\s+(\d+) samples, (\d+)% waiting', line)
    if m:
        samples = int(m.group(1)); running = samples * (100 - int(m.group(2))) / 100
        tot += samples; run += running
        continue
    m = re.match(r'\s+([\d.]+)%\s+(pc|lr|stack|wait) (.*)$', line)
    if not m:
        continue
    pct, kind, rest = float(m.group(1)), m.group(2), m.group(3)
    if kind == 'pc':
        mm = re.match(r'image\+(0x[0-9a-f]+)(?: x(\d+))?', rest)
        if not mm:
            continue
        n = int(mm.group(2)) if mm.group(2) else pct * running / 100
        off = int(mm.group(1), 16)
        selfc[fn(off)] += n; pcs[off] += n
    elif kind in ('stack', 'wait'):
        n = pct * samples / 100
        seen = set()
        for t in rest.split(' <- '):
            t = t.strip()
            if not t.startswith('image+'):
                continue
            f = fn(int(t[6:], 16))
            if f not in seen:
                seen.add(f)
                (incl if kind == 'stack' else waitc)[f] += n
print(f'intervals {ivals}, samples {tot}, running {run:.0f}')
print('--- self (pc) ---')
for f, n in selfc.most_common(45):
    print(f'{n:8.0f} {100 * n / max(run, 1):5.1f}%  {f}')
print('--- inclusive (stack, top-10 stacks only) ---')
for f, n in incl.most_common(40):
    print(f'{n:8.0f} {100 * n / max(tot, 1):5.1f}%  {f}')
print('--- waits ---')
for f, n in waitc.most_common(15):
    print(f'{n:8.0f} {100 * n / max(tot, 1):5.1f}%  {f}')
if len(sys.argv) > 6:
    print('--- hot pcs ---')
    for off, n in pcs.most_common(int(sys.argv[6])):
        print(f'{n:8.0f} {off:#x} {fn(off)}')

