"""U44 session 1: the console run folder out/console-runs/u44s1 from package_switch.py's output
out/console-runs/u44pgogen-base (NRO T, the U44 PGO training NRO). PROFILO gets the toml for the U43 NRO already on the
card (the stack sampler on), PGO_TRAINING T and its toml, GIOCARE the toml to play (the U43 NRO). No DKSH cache (the SD's
stays). Refuses to overwrite."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
base = os.path.join(R, 'console-runs', 'u44pgogen-base')
out = os.path.join(R, 'console-runs', 'u44s1')
var = os.path.join(R, 'u44', 'variants')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rec = json.load(open(os.path.join(base, 'package.json'), encoding='utf-8'))
name = 'Theft4-NX U44 - PGO training'
assert rec['nro']['name'] == name, rec['nro']['name']
assert rec['cmake_options'].get('BANJO_PGO', '').lower() == 'generate', rec['cmake_options'].get('BANJO_PGO')
for sub in ('PROFILO', 'PGO_TRAINING', 'GIOCARE'):
    os.makedirs(os.path.join(out, sub))
nro = os.path.join(out, 'PGO_TRAINING', 'theft4-ultimate-u44-pgo-training.nro')
shutil.copy2(os.path.join(base, SD, 'theft4-ultimate.nro'), nro)
for src, dst in (('gta4-U44-profile.toml', 'PROFILO'), ('gta4-U44-training.toml', 'PGO_TRAINING'),
                 ('gta4-U44-play.toml', 'GIOCARE')):
    shutil.copy2(os.path.join(var, src), os.path.join(out, dst, 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U44-sessione1.template.txt'),
              encoding='utf-8').read()
readme = (readme.replace('{STAMP_T}', rec['build_commit_stamp']).replace('{BYTES_T}', f'{os.path.getsize(nro):,}')
          .replace('{SHA_T}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U44-sessione1.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(dict(rec, what='Theft4-NX U44 session 1 (profile with the U43 NRO, PGO training)', files=files), f,
              indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
