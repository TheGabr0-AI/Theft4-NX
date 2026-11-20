"""U24 (from U23's): the console run folder out/console-runs/u24 from package_switch.py's output (out/console-runs/u24-base).
COPY_TO_SD gets the NRO and gta4.toml (= gta4-U24.toml, to play); TAPPA-1, TAPPA-2, TAPPA-3 each hold one gta4.toml (the
stage's), copied over the SD's for that stage, so no file is renamed on the console. No DKSH cache (the SD's stays).
Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
base = os.path.join(R, 'console-runs', 'u24-base')
out = os.path.join(R, 'console-runs', 'u24')
var = os.path.join(R, 'u24', 'variants')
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
shutil.copy2(os.path.join(var, 'gta4-U24.toml'), os.path.join(out, SD, 'gta4.toml'))
for n, v in (('TAPPA-1-strada', '1-street'), ('TAPPA-2-profilo', '2-profile'), ('TAPPA-3-glitch', '3-glitch')):
    os.makedirs(os.path.join(out, n))
    shutil.copy2(os.path.join(var, f'gta4-U24-{v}.toml'), os.path.join(out, n, 'gta4.toml'))
for f in ('theft4-ultimate.elf', 'renut.map'):
    shutil.copy2(os.path.join(base, f), os.path.join(out, f))
nro = os.path.join(out, SD, 'theft4-ultimate.nro')
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U24.template.txt'), encoding='utf-8').read()
readme = (readme.replace('{STAMP}', rec0['build_commit_stamp']).replace('{NRO_BYTES}', f'{os.path.getsize(nro):,}')
          .replace('{NRO_SHA}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U24.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace('\\', '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(rec0, what='Theft4-NX U24 console run package (docs/switch-port/22-u21-report.md section 9 (U24))', files=files,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + rec0['dksh_cache']['sha256'],
           session='LEGGIMI-U24.txt: the NRO checked in hbmenu (0.7.0-u24); stage 1 the renderer and the street A/B; '
                   'stage 2 the stack profile against no sampler; stage 3 the draw log')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
