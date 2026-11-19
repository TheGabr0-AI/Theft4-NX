"""U21: the console run folder out/console-runs/u21 from package_switch.py's output (out/console-runs/u21-base).
COPY_TO_SD gets the NRO, gta4.toml (= gta4-U21.toml) and the presets' fallback tomls; no DKSH cache (the SD's stays).
Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
base = os.path.join(R, 'console-runs', 'u21-base')
out = os.path.join(R, 'console-runs', 'u21')
var = os.path.join(R, 'u21', 'variants')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rec0 = json.load(open(os.path.join(base, 'package.json'), encoding='utf-8'))
os.makedirs(os.path.join(out, SD))
shutil.copy2(os.path.join(base, SD, 'theft4-ultimate.nro'), os.path.join(out, SD, 'theft4-ultimate.nro'))
for v in ('', '-plan', '-menucheck', '-CPU', '-CPUaudio', '-Full'):
    shutil.copy2(os.path.join(var, f'gta4-U21{v}.toml'), os.path.join(out, SD, f'gta4-U21{v}.toml'))
shutil.copy2(os.path.join(var, 'gta4-U21.toml'), os.path.join(out, SD, 'gta4.toml'))
for f in ('theft4-ultimate.elf', 'renut.map'):
    shutil.copy2(os.path.join(base, f), os.path.join(out, f))
nro = os.path.join(out, SD, 'theft4-ultimate.nro')
readme = open(os.path.join(R, 'u21', 'README-U21.template.txt'), encoding='utf-8').read()
readme = (readme.replace('{STAMP}', rec0['build_commit_stamp']).replace('{NRO_BYTES}', f'{os.path.getsize(nro):,}')
          .replace('{NRO_SHA}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'README-U21.txt'), 'w', encoding='utf-8', newline='\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace('\\', '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(rec0, what='Theft4-NX U21 console run package (docs/switch-port/22-u21-report.md)', files=files,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin (U10 + the variants the console '
                           'compiled); the U10 cache the package was checked against: ' + rec0['dksh_cache']['sha256'],
           session='two stages: the menu (L+R+Up) checked first; then the benchmark plan without the menu (gta4-U21-plan.toml), README-U21.txt')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
