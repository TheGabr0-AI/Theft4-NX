"""A grid of thumbnails (a crop of each capture) between two capture times, to compare runs by eye.
python thumbs.py <capturas dir> <first_s> <last_s> <out.png> [x0,y0,x1,y1] [cols=6] [only_first_of_burst=1]"""
import os, re, sys
from PIL import Image, ImageDraw

d, lo, hi, out = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]), sys.argv[4]
box = tuple(int(v) for v in sys.argv[5].split(',')) if len(sys.argv) > 5 else (0, 0, 1280, 720)
cols = int(sys.argv[6]) if len(sys.argv) > 6 else 6
first_only = (sys.argv[7] if len(sys.argv) > 7 else '1') == '1'
fs = []
for n in sorted(os.listdir(d)):
    m = re.fullmatch(r'captura_(\d+)_(\d+)s(?:_(\d+))?\.png', n)
    if m and lo <= int(m[2]) <= hi and (not first_only or not m[3] or m[3] == '00'):
        fs.append((n, int(m[2])))
tw, th = 256, int(256 * (box[3] - box[1]) / (box[2] - box[0]))
rows = (len(fs) + cols - 1) // cols
g = Image.new('RGB', (tw * cols, (th + 14) * max(1, rows)), (40, 0, 40))
dr = ImageDraw.Draw(g)
for i, (n, t) in enumerate(fs):
    im = Image.open(os.path.join(d, n)).convert('RGB').crop(box).resize((tw, th))
    x, y = (i % cols) * tw, (i // cols) * (th + 14)
    g.paste(im, (x, y + 14))
    dr.text((x + 2, y), n.replace('captura_', '').replace('.png', ''), fill=(255, 255, 0))
g.save(out)
print(out, len(fs), 'captures')
