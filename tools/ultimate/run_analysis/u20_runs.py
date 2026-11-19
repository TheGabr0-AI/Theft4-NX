"""U21: console runs side by side. python u20_runs.py [<folder of the runs>] [run1,run2,...]
(default: the four U20 runs in out/console-runs/u20/COPY_TO_SD/switch/theft4-ultimate/<run>/logs).
Per run: the 10 s ReNut windows (fps, draws a frame, render-thread busy, GPU ms) joined with rex_profile.log's blocks
(CPU total, per-thread CPU) by order; then the windows grouped by load (draws a frame), since the scenes were played
freely: each group's median. Prints a table; no numbers are invented: a missing value is '-'."""
import re, statistics as st, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from prof_blocks import blocks
ROOT = sys.argv[1] if len(sys.argv) > 1 and __name__ == '__main__' else r'C:\dev\Theft4-NX-clean\out\console-runs\u20\COPY_TO_SD\switch\theft4-ultimate'
RUNS = sys.argv[2].split(',') if len(sys.argv) > 2 and __name__ == '__main__' else ['U20', 'CPU', 'CPUaudio', 'Full']
RX = re.compile(r'\[renut\] 10\.0 s: (\d+) game frames \(([\d.]+) fps\), render thread busy ([\d.]+) ms a frame '
                r'\(\d+ frames\), GPU ([\d.]+) ms a frame \(\d+ frames\); (\d+) draws')
PACE = re.compile(r'frame pacing .*?percentiles ([\d.]+) / ([\d.]+) / ([\d.]+) / ([\d.]+) ms')
def windows(run):
    p = os.path.join(ROOT, run, 'logs')
    w = []
    for line in open(os.path.join(p, 'renut_001.log'), encoding='utf-8', errors='replace'):
        m = RX.search(line)
        if m:
            fr = int(m[1]); w.append({'fps': float(m[2]), 'render': float(m[3]), 'gpu': float(m[4]),
                                      'dpf': int(m[5]) / max(fr, 1), 'p99': None})
        m = PACE.search(line)
        if m and w and w[-1]['p99'] is None:
            w[-1]['p99'] = float(m[3])
    b = [x for x in blocks(os.path.join(p, 'rex', 'rex_profile.log')) if x['mode'] == 'normal']
    def thr(bl, pre):
        return sum(c for n, c, *_ in bl['thr'] if n.startswith(pre))
    for i, x in enumerate(w):  # the profile's blocks and ReNut's windows are both 10 s from the start: by order
        bl = b[i] if i < len(b) else None
        x['cpu'] = bl['cpu'] if bl else None
        for k, pre in (('ui', 'main (UI)'), ('mixer', 'T4 Mixer'), ('rnr', 'renut render'), ('main', 'Main XThread'),
                       ('rt', 'T4 Render'), ('rage', 'T4 RageAudio'), ('strm', 'T4 Streamer'), ('task', 'T4 TaskWkr')):
            x[k] = thr(bl, pre) if bl else None
    return w
def med(v):
    v = [x for x in v if x is not None]
    return f'{st.median(v):6.1f}' if v else '     -'
GROUPS = [('menu/loading (<300 draws/frame)', 0, 300), ('interior/light (300-2500)', 300, 2500),
          ('street (>=2500 draws/frame)', 2500, 10**9)]
if __name__ == '__main__':
    cols = ['fps', 'p99', 'dpf', 'render', 'gpu', 'cpu', 'ui', 'mixer', 'rnr', 'main', 'rt', 'rage', 'strm', 'task']
    print('run       group                              n  ' + ' '.join(f'{c:>6}' for c in cols))
    for run in RUNS:
        w = windows(run)
        for g, lo, hi in GROUPS:
            s = [x for x in w if lo <= x['dpf'] < hi]
            if not s: continue
            print(f'{run:9} {g:33} {len(s):3}  ' + ' '.join(med([x[c] for x in s]) for c in cols))
