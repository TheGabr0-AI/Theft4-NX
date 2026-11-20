#!/usr/bin/env python3
"""Rank the functions of a Switch rex_profile.log (switch_profile_stacks = true) by their samples.

The log's 10 s reports list, per thread, "pc image+0x<offset> x<count>" lines (where the thread was running when sampled)
and "stack image+0x.. <- image+0x.." lines (leaf first). This names each offset with the ELF of the same build (nm -C)
and adds the counts up, per thread and for all threads together, over the reports whose game fps is within --fps
(default 1-40: in game, not the 60 fps menus and loading screens).

    python tools/ultimate/rex_profile_rank.py rex_profile.log --elf theft4-ultimate.elf [--top 30] [--fps 1,40]
           [--threads Mixer,RageAudio] [--csv out.csv]

The counts are samples, not time: each sampled thread costs the sampler a pause, so the fps of a sampled run are not a
measurement (docs/switch-port/run-protocol.md). A function's share of its thread's samples is the measurement.
"""
import argparse
import bisect
import collections
import re
import subprocess
import sys

REPORT_RE = re.compile(r'^==== ([0-9.]+) s \| mode: (\w+) \| game ([0-9.]+) fps')
THREAD_RE = re.compile(r'^-- thread (\d+) "([^"]*)": CPU ([0-9.]+)%')
SAMPLES_RE = re.compile(r'^\s+(\d+) samples, (\d+)% waiting')
PC_RE = re.compile(r'^\s+[0-9.]+%\s+pc image\+0x([0-9a-fA-F]+) x(\d+)')
NM = r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe'


def load_symbols(elf):
    out = subprocess.run([NM, '-C', '-n', '--defined-only', elf], capture_output=True, text=True, errors='replace').stdout
    addrs, names = [], []
    for line in out.splitlines():
        parts = line.split(' ', 2)
        if len(parts) == 3 and parts[1] in 'tTwW':
            addrs.append(int(parts[0], 16))
            names.append(parts[2])
    return addrs, names


def name_of(addrs, names, off):
    i = bisect.bisect_right(addrs, off) - 1
    return names[i] if i >= 0 else f'?{off:x}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('--elf', required=True)
    ap.add_argument('--top', type=int, default=30)
    ap.add_argument('--fps', default='1,40')
    ap.add_argument('--threads', default='')
    ap.add_argument('--csv', default='')
    a = ap.parse_args()
    lo, hi = (float(x) for x in a.fps.split(','))
    want = [t.strip().lower() for t in a.threads.split(',') if t.strip()]
    addrs, names = load_symbols(a.elf)
    per_thread = collections.defaultdict(collections.Counter)  # thread name -> function -> samples
    thread_samples = collections.Counter()  # samples while running
    thread_cpu = collections.defaultdict(list)
    reports = 0
    use = False
    thread = None
    with open(a.log, encoding='utf-8', errors='replace') as f:
        for line in f:
            m = REPORT_RE.match(line)
            if m:
                use = m.group(2) == 'normal' and lo <= float(m.group(3)) <= hi
                reports += use
                thread = None
                continue
            if not use:
                continue
            m = THREAD_RE.match(line)
            if m:
                thread = m.group(2).strip() or f'#{m.group(1)}'
                thread_cpu[thread].append(float(m.group(3)))
                continue
            if thread is None:
                continue
            m = PC_RE.match(line)
            if m:
                n = int(m.group(2))
                fn = name_of(addrs, names, int(m.group(1), 16))
                per_thread[thread][fn] += n
                thread_samples[thread] += n
    if not reports:
        sys.exit('no report in the fps range')
    total = collections.Counter()
    for t, c in per_thread.items():
        total.update(c)
    all_n = sum(total.values())
    print(f'{reports} reports used (game fps {lo}-{hi}); {all_n} running samples')
    print(f'\n== all threads together (share of all running samples)')
    for fn, n in total.most_common(a.top):
        print(f'{100.0 * n / all_n:6.2f}%  {n:6d}  {fn[:150]}')
    for t in sorted(per_thread, key=lambda t: -thread_samples[t]):
        if want and not any(w in t.lower() for w in want):
            continue
        cpu = thread_cpu[t]
        print(f'\n== {t}: {thread_samples[t]} running samples, CPU {sum(cpu) / len(cpu):.1f}% of a core (mean of '
              f'{len(cpu)} reports)')
        for fn, n in per_thread[t].most_common(a.top if want else 12):
            print(f'{100.0 * n / thread_samples[t]:6.2f}%  {n:6d}  {fn[:150]}')
    if a.csv:
        with open(a.csv, 'w', encoding='utf-8') as o:
            o.write('thread,function,samples,share_of_thread\n')
            for t, c in per_thread.items():
                for fn, n in c.most_common():
                    o.write(f'"{t}","{fn}",{n},{n / thread_samples[t]:.5f}\n')


if __name__ == '__main__':
    main()
