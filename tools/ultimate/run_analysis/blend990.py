"""Theft4-NX (U19, docs/switch-port/20 section 2.29): the colour blend (RB_BLENDCONTROL of target 0) of the pipelines that
carry the 7e3 clamp (constant 990) in a console run's deko3d_variants.txt.

    python blend990.py <deko3d_variants.txt>
"""
import collections
import re
import sys

count = collections.Counter()
shaders = collections.defaultdict(set)
for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
    if ' 990=' not in line:
        continue
    m = re.search(r'blend0 ([0-9A-F]{8})', line)
    v = int(m[1], 16) if m else 0
    src, fn, dst = v & 31, (v >> 5) & 7, (v >> 8) & 31
    kind = ('additive ONE/ONE' if (src, dst, fn) == (1, 1, 0) else 'opaque ONE/ZERO' if (src, dst) == (1, 0)
            else f'src {src} dst {dst} function {fn}')
    count[kind] += 1
    shaders[kind].add(line.split()[3])
for kind, n in count.most_common():
    print(f'{n:4d} pipelines, {len(shaders[kind]):3d} pixel shaders  {kind}')
