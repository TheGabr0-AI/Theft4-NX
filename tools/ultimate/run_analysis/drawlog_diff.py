#!/usr/bin/env python3
"""Theft4-NX (U22, the glitch hunt): the frames of a [drawlog] (banjo_renut_diag_draw_log_s, gta4_drawlog_every_s) as
passes, and where two frames first differ.

    python drawlog_diff.py LOG                 every frame in the log: its passes (target, depth, draws)
    python drawlog_diff.py LOG A B             frames A and B side by side: the first pass whose draws differ, and the
                                               draws that differ in it (shaders, pipeline key, target, blend, depth)
    python drawlog_diff.py LOG A --other LOG2 B   frame A of one log (the PC) against frame B of another (the Switch)

A pass is a run of draws to the same colour target (size, format, count) and depth (format, address). Two frames of a
scene seen standing still should have the same passes and draws; a flicker that comes and goes shows as a pass or a
draw whose pipeline key (pk: its variant, the 7e3 clamp among them), shader or state is not the same in both. Draws are
compared by their order in the pass, so a missing or extra draw shows as the first difference.
"""
import argparse
import collections
import re

DRAW = re.compile(r'\[drawlog\] frame (\d+) draw (\d+): vs (\w+) ps (\w+) prim (\d+) count (\d+) -> (\w+) (\d+) inst (\d+)'
                  r'(?: tess)? target (\d+)x(\d+) fmt (-?\d+) x(\d+) depth (-?\d+) ?(?:at )?(\w+) dc (\w+) sref (\w+)/(\w+) '
                  r'blend (\w+) mask (\w+) a2c (\d+) vfetch (\d+) bytes, exports (\d+)(?: pk (\w+))?')
FIELDS = ('vs', 'ps', 'prim', 'count', 'kind', 'n', 'inst', 'w', 'h', 'fmt', 'ntargets', 'dfmt', 'daddr', 'dc', 'sref',
          'srefbf', 'blend', 'mask', 'a2c', 'vfetch', 'exports', 'pk')


def read(path):
    frames = collections.OrderedDict()
    for line in open(path, encoding='utf-8', errors='replace'):
        m = DRAW.search(line)
        if not m:
            continue
        g = m.groups()
        frame = int(g[0])
        d = dict(zip(FIELDS, g[2:]))
        frames.setdefault(frame, []).append(d)
    return frames


def passes(draws):
    out = []
    for d in draws:
        key = (d['w'], d['h'], d['fmt'], d['ntargets'], d['dfmt'], d['daddr'])
        if not out or out[-1][0] != key:
            out.append((key, []))
        out[-1][1].append(d)
    return out


def describe(key):
    w, h, fmt, n, dfmt, daddr = key
    return f'{w}x{h} fmt {fmt} x{n}, depth {dfmt} at {daddr}'


def compare(a, b, label_a, label_b):
    pa, pb = passes(a), passes(b)
    print(f'{label_a}: {len(a)} draws in {len(pa)} passes; {label_b}: {len(b)} draws in {len(pb)} passes')
    for i in range(max(len(pa), len(pb))):
        if i >= len(pa) or i >= len(pb):
            print(f'pass {i}: only in {label_a if i < len(pa) else label_b}: '
                  f'{describe((pa if i < len(pa) else pb)[i][0])}')
            return
        (ka, da), (kb, db) = pa[i], pb[i]
        if ka != kb:
            print(f'pass {i}: other targets: {label_a} {describe(ka)} / {label_b} {describe(kb)}')
            return
        diffs = []
        for j in range(max(len(da), len(db))):
            if j >= len(da) or j >= len(db):
                diffs.append(f'  draw {j}: only in {label_a if j < len(da) else label_b}')
                continue
            fields = [f for f in FIELDS if da[j][f] != db[j][f] and f not in ('daddr',)]
            if fields:
                diffs.append(f'  draw {j}: ' + ', '.join(f'{f} {da[j][f]} / {db[j][f]}' for f in fields))
        if diffs:
            print(f'pass {i} ({describe(ka)}, {len(da)} / {len(db)} draws): the first that differs')
            for line in diffs[:40]:
                print(line)
            if len(diffs) > 40:
                print(f'  ... {len(diffs) - 40} more')
            return
    print('the same passes and draws (the difference, if any, is in data the log does not carry: textures, constants)')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('a', nargs='?', type=int)
    ap.add_argument('b', nargs='?', type=int)
    ap.add_argument('--other')
    args = ap.parse_args()
    frames = read(args.log)
    if args.a is None:
        for f, draws in frames.items():
            ps = passes(draws)
            print(f'frame {f}: {len(draws)} draws, {len(ps)} passes')
            for k, d in ps:
                print(f'  {describe(k)}: {len(d)} draws')
        return
    other = read(args.other) if args.other else frames
    compare(frames[args.a], other[args.b], f'frame {args.a}', f'frame {args.b}' + (' (other log)' if args.other else ''))


if __name__ == '__main__':
    main()
