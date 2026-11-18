"""Theft4-NX (U19, docs/switch-port/20 section 2.29): whether a console run drew with the 7e3 clamp off. The log's
"[7e3] a pipeline with the 7e3 clamp" lines also come from pipeline_list.bin's prebuild (keys recorded earlier), so the
proof is in deko3d_variants.txt: the variants the run added are the 990-free twins of clamped ones.

    python clamp_twins.py <deko3d_variants.txt before the run> <deko3d_variants.txt after the run>
"""
import re
import sys


def load(path):
    return open(path, encoding='utf-8', errors='replace').read().splitlines()


def strip990(line):
    return re.sub(r' 990=\d+', '', line)


before, after = load(sys.argv[1]), load(sys.argv[2])
seen = set(before)
new = [x for x in after if x not in seen]
clamped_free = {strip990(x) for x in after if ' 990=' in x}
twins = [x for x in new if ' 990=' not in x and x in clamped_free]
new_clamped = [x for x in new if ' 990=' in x]
print(f'new variants {len(new)}: {len(twins)} are 990-free twins of clamped pipelines, {len(new_clamped)} carry 990; '
      f'990 lines in the file {sum(" 990=" in x for x in after)}')
