"""Small changing spots inside still bursts (full resolution): 16x16 cells with >= N pixels changing by > T.
python burst_spots.py <capturas dir> <burst numbers comma-separated> [T=60] [N=24]"""
import os, re, sys
from PIL import Image, ImageChops

d, nums = sys.argv[1], {int(x) for x in sys.argv[2].split(',')}
T = int(sys.argv[3]) if len(sys.argv) > 3 else 60
N = int(sys.argv[4]) if len(sys.argv) > 4 else 24
frames = {}
for n in os.listdir(d):
    m = re.fullmatch(r'captura_(\d+)_(\d+)s_(\d+)\.png', n)
    if m and int(m[1]) in nums:
        frames.setdefault(int(m[1]), {})[int(m[3])] = (int(m[2]), os.path.join(d, n))
total = 0
for b in sorted(frames):
    fr = frames[b]
    ims = [Image.open(fr[k][1]).convert('L') for k in sorted(fr)]
    W, H = ims[0].size
    cells = {}
    for i in range(len(ims)):
        for j in range(i + 1, len(ims)):
            m = ImageChops.difference(ims[i], ims[j]).point(lambda v: 255 if v > T else 0)
            px = m.load()
            for y in range(0, H, 2):
                for x in range(0, W, 2):
                    if px[x, y]:
                        c = (x // 16, y // 16)
                        cells[c] = cells.get(c, 0) + 4
    hot = sorted(((v, c) for c, v in cells.items() if v >= N), reverse=True)
    total += len(hot)
    t = fr[min(fr)][0]
    print(f'#{b:03d} {t}s hot cells {len(hot)}: ' + ' '.join(f'({c[0]*16},{c[1]*16})x{v}' for v, c in hot[:10]))
print('total hot cells', total)
