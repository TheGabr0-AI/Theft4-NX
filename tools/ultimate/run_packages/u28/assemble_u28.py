"""U28 (from U27's): the console run folder out/console-runs/u28 from package_switch.py's two outputs
(out/console-runs/u28-base: the -O3 NRO, u28lto-base: the LTO NRO, one commit). COPY_TO_SD gets both NROs side by side
(theft4-ultimate.nro = 0.7.0-u28, theft4-ultimate-lto.nro = 0.7.0-u28lto) and the test's gta4.toml; GIOCARE holds the
toml to play with afterwards. No DKSH cache (the SD's stays). Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
bases = {'u28': os.path.join(R, 'console-runs', 'u28-base'), 'u28lto': os.path.join(R, 'console-runs', 'u28lto-base')}
out = os.path.join(R, 'console-runs', 'u28')
var = os.path.join(R, 'u28', 'variants')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
NAMES = {'u28': 'theft4-ultimate.nro', 'u28lto': 'theft4-ultimate-lto.nro'}
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


recs = {k: json.load(open(os.path.join(b, 'package.json'), encoding='utf-8')) for k, b in bases.items()}
stamps = {k: r['build_commit_stamp'] for k, r in recs.items()}
assert stamps['u28'].split('+')[0] == stamps['u28lto'].split('+')[0], f'two commits: {stamps}'
os.makedirs(os.path.join(out, SD))
os.makedirs(os.path.join(out, 'GIOCARE'))
for k, b in bases.items():
    shutil.copy2(os.path.join(b, SD, 'theft4-ultimate.nro'), os.path.join(out, SD, NAMES[k]))
    os.makedirs(os.path.join(out, 'elf-' + k))
    for f in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, f), os.path.join(out, 'elf-' + k, f))
shutil.copy2(os.path.join(var, 'gta4-U28-test.toml'), os.path.join(out, SD, 'gta4.toml'))
shutil.copy2(os.path.join(var, 'gta4-U28.toml'), os.path.join(out, 'GIOCARE', 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U28.template.txt'), encoding='utf-8').read()
for k in bases:
    nro = os.path.join(out, SD, NAMES[k])
    tag = k.upper()
    readme = (readme.replace('{STAMP_' + tag + '}', stamps[k]).replace('{BYTES_' + tag + '}', f'{os.path.getsize(nro):,}')
              .replace('{SHA_' + tag + '}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U28.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace('\\', '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(recs['u28'], what='Theft4-NX U28 console run package (docs/switch-port/22-u21-report.md section 13 (U28))',
           builds={k: {'stamp': stamps[k], 'nro': NAMES[k], 'nacp_version': '0.7.0-' + k} for k in bases},
           files=files,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + recs['u28']['dksh_cache']['sha256'],
           session='LEGGIMI-U28.txt: three launches A (u28, -O3), B (u28lto, LTO), A; each U25audio / U28resolve / '
                   'U25audio, 45 s from 150 s')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
