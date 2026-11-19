"""U21: python thread_table.py <folder of the runs> <run>. Per-thread CPU (median over the street windows: >= 2500 draws a frame) of one console run, with the priority,
preferred core and mask the profiler read back from the kernel. Markdown rows."""
import os, re, statistics as st, sys
from collections import defaultdict
sys.path.insert(0, os.path.dirname(__file__))
import u20_runs
root, run = sys.argv[1], sys.argv[2]
u20_runs.ROOT = root
w = u20_runs.windows(run)
from prof_blocks import blocks
b = [x for x in blocks(os.path.join(root, run, 'logs', 'rex', 'rex_profile.log')) if x['mode'] == 'normal']
street = [i for i, x in enumerate(w) if x['dpf'] >= 2500 and i < len(b)]
cpu = defaultdict(list); place = {}
for i in street:
    agg = defaultdict(float)
    for n, c, prio, pref, mask in b[i]['thr']:
        agg[n] += c; place[n] = (prio, pref, mask)
    for n, c in agg.items(): cpu[n].append(c)
fps = st.median(w[i]['fps'] for i in street)
print(f'{run}: {len(street)} street windows, median {fps:.1f} fps; CPU total median {st.median(b[i]["cpu"] for i in street)}% of 400%')
print('| thread | CPU % of a core (median) | priority | preferred core | mask (kernel) | ms a frame (CPU x frame time) |')
print('|---|---:|---|---|---|---:|')
for n in sorted(cpu, key=lambda n: -st.median(cpu[n] + [0] * (len(street) - len(cpu[n]))))[:22]:
    m = st.median(cpu[n] + [0] * (len(street) - len(cpu[n])))
    if m < 0.5: continue
    p = place[n]
    print(f'| {n} | {m:.1f} | {p[0]} | {p[1]} | {p[2]} | {m / 100 * 1000 / fps:.1f} |')
