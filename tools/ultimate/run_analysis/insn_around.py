"""insn_around.py ELF hexaddr [before after]: the instructions around an address (objdump), the address marked."""
import subprocess, sys
elf, a = sys.argv[1], int(sys.argv[2], 16)
b = int(sys.argv[3]) if len(sys.argv) > 3 else 12
f = int(sys.argv[4]) if len(sys.argv) > 4 else 4
out = subprocess.run([r'C:\devkitPro\devkitA64\bin\aarch64-none-elf-objdump.exe', '-d', '--no-show-raw-insn',
                      f'--start-address={a - 4 * b:#x}', f'--stop-address={a + 4 * f:#x}', elf],
                     capture_output=True, text=True).stdout.splitlines()
for l in out[6:]:
    l = l.split('<')[0] if '\t' in l and '<' in l and ('b' not in l.split('\t')[1][:2]) else l
    mark = '>>' if l.strip().startswith(f'{a:x}:') else '  '
    print(mark, l[:150])
