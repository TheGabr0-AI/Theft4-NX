"""sym_offsets.py ELF hexoff... : names image offsets."""
import bisect, subprocess, sys
elf = sys.argv[1]
nm = subprocess.run([r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe', '-C', '--defined-only', elf],
                    capture_output=True, text=True, errors='replace').stdout
syms = sorted((int(p[0], 16), p[2]) for p in (l.split(' ', 2) for l in nm.splitlines())
              if len(p) == 3 and p[1] in 'tTwW')
addrs = [a for a, _ in syms]
for a in sys.argv[2:]:
    off = int(a.replace('image+', ''), 16)
    i = bisect.bisect_right(addrs, off) - 1
    print(f'{off:#x} {syms[i][1][:150]}+{off - syms[i][0]:#x}')
