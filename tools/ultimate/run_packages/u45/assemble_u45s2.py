"""U45 session 2: the console run folder out/console-runs/u45 from package_switch.py's output out/console-runs/u45pgo-base
(NRO F, U45 with the session 1 training's profile). COPY_TO_SD gets F and launch 2's gta4.toml; AVVIO1-U44 the U44
launch's toml (the U44 NRO already on the card); GIOCARE the toml to play (make_tomls_s2.py). No DKSH cache (the SD's
stays). Refuses to overwrite. argv[1]: the profile folder's description for package.json."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
base = os.path.join(R, 'console-runs', 'u45pgo-base')
out = os.path.join(R, 'console-runs', 'u45')
var = os.path.join(R, 'u45', 'variants-s2')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
FNAME, NAME = 'theft4-ultimate-u45-pgo.nro', 'Theft4-NX U45 - PGO'
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')
profile = sys.argv[1] if len(sys.argv) > 1 else ''
assert profile, 'give the profile folder description'


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rec = json.load(open(os.path.join(base, 'package.json'), encoding='utf-8'))
assert rec['nro']['name'] == NAME and rec['nro'].get('names_by_language') == [NAME], rec['nro'].get('names_by_language')
assert rec['cmake_options'].get('BANJO_SWITCH_LTO') == 'ON', 'LTO'
assert rec['cmake_options'].get('BANJO_PGO', '').lower() == 'use', rec['cmake_options'].get('BANJO_PGO')
assert rec['build_commit_stamp'].endswith('+u45'), rec['build_commit_stamp']
for sub in (SD, 'AVVIO1-U44', 'AVVIO2-U45', 'GIOCARE', 'elf-F'):
    os.makedirs(os.path.join(out, sub))
nro = os.path.join(out, SD, FNAME)
shutil.copy2(os.path.join(base, SD, 'theft4-ultimate.nro'), nro)
for f in ('theft4-ultimate.elf', 'renut.map'):
    shutil.copy2(os.path.join(base, f), os.path.join(out, 'elf-F', f))
for src, dst in (('gta4-U45-u45.toml', SD), ('gta4-U45-u44.toml', 'AVVIO1-U44'), ('gta4-U45-play.toml', 'GIOCARE')):
    shutil.copy2(os.path.join(var, src), os.path.join(out, dst, 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U45.template.txt'), encoding='utf-8').read()
readme = (readme.replace('{STAMP_F}', rec['build_commit_stamp']).replace('{BYTES_F}', f'{os.path.getsize(nro):,}')
          .replace('{SHA_F}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U45.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(rec, what='Theft4-NX U45 console run package, session 2 (docs/switch-port/22-u21-report.md section 32)',
           builds={'F': {'stamp': rec['build_commit_stamp'], 'nro': FNAME, 'nacp_name': rec['nro']['name'],
                         'nacp_version': rec['nro']['version'], 'cmake_options': rec['cmake_options']}},
           files=files, pgo_profile=profile,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + rec['dksh_cache']['sha256'],
           session='LEGGIMI-U45.txt: launch 1 the U44 NRO at U44, launch 2 F at U44; each from 120 s, 10 s + 45 s x 6; '
                   'the same street; the population at 1')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
