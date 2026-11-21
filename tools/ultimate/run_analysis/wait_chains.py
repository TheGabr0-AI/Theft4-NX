"""U27: the t4_wait_census's [waits] blocks of a renut log -> per thread id, the mean ms/s, waits/s and ms a wait of each
caller chain over the blocks in [from, to) (HH:MM:SS of the log), merged across blocks; with the frame rate, ms a frame.
python wait_chains.py <renut_001.log> <from HH:MM:SS> <to HH:MM:SS> [fps] [thread ids, comma separated] [top=12]"""
import re, sys
from collections import defaultdict

log, t0, t1 = sys.argv[1], sys.argv[2], sys.argv[3]
fps = float(sys.argv[4]) if len(sys.argv) > 4 else 0
ids = set(sys.argv[5].split(',')) if len(sys.argv) > 5 and sys.argv[5] else None
top = int(sys.argv[6]) if len(sys.argv) > 6 else 12
HEAD = re.compile(r'^\[\S+ (\d\d:\d\d:\d\d)\.\d+\].*\[waits\] ([\d.]+) s: (\d+) chains \((\d+) not kept')
ROW = re.compile(r'^\[\S+ (\d\d:\d\d:\d\d)\.\d+\].*\[waits\]\s+([\d.]+) ms/s\s+([\d.]+)/s\s+id (\d+) entry (\w+) \| ([\w +]+) \| '
                 r'lr (\w+) <- (\w+) <- (\w+) <- (\w+) <- (\w+)')
blocks, dropped = 0, 0
acc = defaultdict(lambda: [0.0, 0.0])  # (id, kind, chain) -> [ms/s sum, waits/s sum]
for line in open(log, encoding='utf-8', errors='replace'):
    m = HEAD.match(line)
    if m and t0 <= m[1] < t1:
        blocks += 1
        dropped += int(m[4])
        continue
    m = ROW.match(line)
    if not m or not (t0 <= m[1] < t1) or (ids and m[4] not in ids):
        continue
    key = (m[4], m[6], ' <- '.join(m.group(7, 8, 9, 10, 11)))
    acc[key][0] += float(m[2])
    acc[key][1] += float(m[3])
if not blocks:
    sys.exit('no [waits] blocks in the window')
print(f'{blocks} blocks in [{t0}, {t1}); {dropped / blocks:.0f} chains a block not kept (table full); '
      f'only the 24 longest chains a block are printed by the census, so the sums below are lower bounds')
by_id = defaultdict(list)
for (tid, kind, chain), (ms, n) in acc.items():
    by_id[tid].append((ms / blocks, n / blocks, kind, chain))
for tid in sorted(by_id, key=lambda t: -sum(r[0] for r in by_id[t])):
    rows = sorted(by_id[tid], reverse=True)
    tot = sum(r[0] for r in rows)
    print(f'\nid {tid}: {tot:.1f} ms/s blocked in the printed chains' + (f' = {tot / fps:.1f} ms a frame' if fps else ''))
    for ms, n, kind, chain in rows[:top]:
        per = ms / n if n else 0
        pf = f'{ms / fps:5.1f} ms/frame ' if fps else ''
        print(f'  {ms:7.1f} ms/s {pf}{n:6.1f}/s {per:6.2f} ms a wait  {kind:11s} {chain}')
