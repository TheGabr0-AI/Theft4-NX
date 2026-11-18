"""Per burst (3 captures 120 ms apart): how much of the frame changes and where.
python burst_diff.py <capturas dir> [first_s] [last_s] [box x0,y0,x1,y1 in 1280x720 for a mean luma]"""
import os, re, sys
from collections import defaultdict
from PIL import Image, ImageChops, ImageStat

d = sys.argv[1]
lo = float(sys.argv[2]) if len(sys.argv) > 2 else 0
hi = float(sys.argv[3]) if len(sys.argv) > 3 else 1e9
box = tuple(int(v) for v in sys.argv[4].split(',')) if len(sys.argv) > 4 else None
W, H, S = 320, 180, 4  # 1280x720 / 4
GX, GY = 16, 9  # cells of 80x80 px in the full frame
bursts = defaultdict(dict)
for n in os.listdir(d):
    m = re.fullmatch(r'captura_(\d+)_(\d+)s_(\d+)\.png', n)
    if m:
        bursts[int(m[1])][int(m[3])] = (int(m[2]), os.path.join(d, n))


def load(p):
    return Image.open(p).convert('L').resize((W, H), Image.BOX)


for b in sorted(bursts):
    fr = bursts[b]
    t = fr[min(fr)][0]
    if not (lo <= t <= hi) or len(fr) < 2:
        continue
    imgs = [load(fr[k][1]) for k in sorted(fr)]
    worst = None
    for i in range(len(imgs)):
        for j in range(i + 1, len(imgs)):
            df = ImageChops.difference(imgs[i], imgs[j])
            changed = sum(df.point(lambda v: 255 if v > 12 else 0).histogram()[255:]) / (W * H)
            cells = []
            for gy in range(GY):
                for gx in range(GX):
                    c = df.crop((gx * W // GX, gy * H // GY, (gx + 1) * W // GX, (gy + 1) * H // GY))
                    cells.append((ImageStat.Stat(c).mean[0], gx * 80, gy * 80))
            cells.sort(reverse=True)
            if worst is None or changed > worst[0]:
                worst = (changed, (i, j), cells[:3])
    lum = ''
    if box:
        lum = ' box ' + '/'.join(f'{ImageStat.Stat(im.crop(tuple(v // S for v in box))).mean[0]:.1f}' for im in imgs)
    ch, pair, top = worst
    print(f'#{b:03d} {t:4d}s changed {100 * ch:5.1f}% (frames {pair}) top cells ' +
          ' '.join(f'({x},{y})={m:.0f}' for m, x, y in top) + lum)
