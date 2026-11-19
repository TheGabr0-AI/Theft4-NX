"""U21: rex_profile.log's 10 s blocks -> one line each: fps, CPU total, and each named thread's CPU % (top N)."""
import re, sys
def blocks(path):
    cur = None
    for line in open(path, encoding='utf-8', errors='replace'):
        m = re.match(r'==== ([\d.]+) s \| mode: (\w+) \| game ([\d.]+) fps \| CPU total (\d+)%', line)
        if m:
            if cur: yield cur
            cur = {'fps': float(m[3]), 'cpu': int(m[4]), 'mode': m[2], 'thr': []}
            continue
        m = re.match(r'-- thread (\d+) "([^"]*)": CPU ([\d.]+)% \| priority (0x\w+), preferred core (-?\d+), mask (0x\w+)', line)
        if m and cur:
            cur['thr'].append((m[2], float(m[3]), m[4], int(m[5]), m[6]))
    if cur: yield cur
if __name__ == '__main__':
    top = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    for i, b in enumerate(blocks(sys.argv[1])):
        t = sorted(b['thr'], key=lambda x: -x[1])[:top]
        print(f"{i:3} {b['fps']:5.1f}fps cpu{b['cpu']:3}% | " + ' | '.join(f"{n[:14]} {c:.0f} {p}/{m}" for n, c, p, pc, m in t))
