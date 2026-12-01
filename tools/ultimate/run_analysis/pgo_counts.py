"""pgo_counts.py GEN_ELF PROFILE_DIR [regex-on-gcda-name] [top]: names the PGO profile's functions (the instrumented ELF's
__gcov_.<name> records: ident and checksums) and prints, per function, its entry-ish count (the first arc counter's
block = the largest of the counters is a better heat measure) and its largest arc count."""
import os, re, struct, subprocess, sys

elf, prof = sys.argv[1], sys.argv[2]
fpat = re.compile(sys.argv[3]) if len(sys.argv) > 3 else None
top = int(sys.argv[4]) if len(sys.argv) > 4 else 60
BIN = r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-'

data = open(elf, 'rb').read()
shoff, = struct.unpack_from('<Q', data, 0x28)
shentsize, shnum = struct.unpack_from('<HH', data, 0x3A)
secs = []
for i in range(shnum):
    o = shoff + i * shentsize
    _, typ, _, addr, off, size = struct.unpack_from('<IIQQQQ', data, o)
    if typ == 1 and addr:
        secs.append((addr, off, size))


def read(addr, n):
    for a, o, s in secs:
        if a <= addr < a + s:
            return data[o + addr - a:o + addr - a + n]
    return None


nm = subprocess.run([BIN + 'nm', elf], capture_output=True, text=True).stdout
dem = {}
raw = []
for l in nm.splitlines():
    p = l.split(' ', 2)
    if len(p) == 3 and p[2].startswith('__gcov_.'):
        raw.append((int(p[0], 16), p[2][8:]))
names = subprocess.run([BIN + 'c++filt'], input='\n'.join(n for _, n in raw), capture_output=True,
                       text=True).stdout.splitlines()
key = {}
for (a, _), n in zip(raw, names):
    b = read(a + 8, 12)
    if b:
        key[struct.unpack('<III', b)] = n

rows = []
for f in sorted(os.listdir(prof)):
    if not f.endswith('.gcda') or (fpat and not fpat.search(f)):
        continue
    out = subprocess.run([BIN + 'gcov-dump', '-l', os.path.join(prof, f)], capture_output=True, text=True).stdout
    cur = None
    for l in out.splitlines():
        m = re.search(r'FUNCTION ident=(\d+), lineno_checksum=0x([0-9a-f]+), cfg_checksum=0x([0-9a-f]+)', l)
        if m:
            cur = [key.get((int(m.group(1)), int(m.group(2), 16), int(m.group(3), 16)), '?' + m.group(1)), [], f]
            rows.append(cur)
            continue
        m = re.match(r'.*:\s+\d+: ([\d ]+)$', l)
        if cur and m and 'COUNTERS' not in l:
            cur[1] += [int(x) for x in m.group(1).split()]
rows = [(max(c) if c else 0, c[0] if c else 0, n, f) for n, c, f in rows]
rows.sort(reverse=True)
unk = sum(1 for r in rows if r[2].startswith('?'))
print(f'{len(rows)} functions, {unk} unnamed, {sum(1 for r in rows if r[0])} with counts')
for mx, first, n, f in rows[:top]:
    print(f'{mx:>12} {first:>12}  {n[:140]}')
