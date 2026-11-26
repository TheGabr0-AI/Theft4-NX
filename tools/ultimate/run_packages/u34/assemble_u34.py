"""U34 (from U33's): the console run folder out/console-runs/u34 from package_switch.py's outputs
(out/console-runs/u33-base: NRO A, U33 with LTO and no profile, the reference; u34pgo-base: NRO B, the same code with LTO
and the U33 console session's PGO profile, plus the U34 presets). COPY_TO_SD gets A and B side by side under their own
file names and the test's gta4.toml; CPU, FLICKER, FLICKERP and GIOCARE hold their tomls (NRO P, U33's instrumented
build, is already on the card). The NACP names must be the ones the forwarders will show, and different. No DKSH cache
(the SD's stays). Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
BUILDS = {  # key: (package folder, NRO file name, the NACP name a forwarder shows, folder in the package)
    'A': ('u33-base', 'theft4-ultimate-u33.nro', 'Theft4-NX U33', None),
    'B': ('u34pgo-base', 'theft4-ultimate-u34-pgo.nro', 'Theft4-NX U34 - PGO', None),
}
out = os.path.join(R, 'console-runs', 'u34')
var = os.path.join(R, 'u34', 'variants')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


recs = {k: json.load(open(os.path.join(R, 'console-runs', b[0], 'package.json'), encoding='utf-8'))
        for k, b in BUILDS.items()}
for k, (_, _, name, _) in BUILDS.items():
    nro = recs[k]['nro']
    assert nro['name'] == name and nro.get('names_by_language') == [name], f'{k}: NACP {nro.get("names_by_language")}'
assert len({r['nro']['name'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP name'
assert len({r['nro']['version'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP version'
for k in BUILDS:
    assert recs[k]['cmake_options'].get('BANJO_SWITCH_LTO') == 'ON', f'{k} is not an LTO build'
assert recs['A']['cmake_options'].get('BANJO_PGO') == '', 'A has a profile'
assert recs['B']['cmake_options'].get('BANJO_PGO') == 'use', 'B is not the PGO-use build'
stamps = {k: r['build_commit_stamp'] for k, r in recs.items()}
for sub in (SD, 'GIOCARE', 'CPU', 'FLICKER', 'FLICKERP'):
    os.makedirs(os.path.join(out, sub))
paths = {}
for k, (base, fname, _, sub) in BUILDS.items():
    b = os.path.join(R, 'console-runs', base)
    paths[k] = os.path.join(out, sub or SD, fname)
    shutil.copy2(os.path.join(b, SD, 'theft4-ultimate.nro'), paths[k])
    os.makedirs(os.path.join(out, 'elf-' + k))
    for f in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, f), os.path.join(out, 'elf-' + k, f))
for src, dst in (('gta4-U34-test.toml', SD), ('gta4-U34.toml', 'GIOCARE'), ('gta4-U34-cpu.toml', 'CPU'),
                 ('gta4-U34-flicker.toml', 'FLICKER'), ('gta4-U34-flickerp.toml', 'FLICKERP')):
    shutil.copy2(os.path.join(var, src), os.path.join(out, dst, 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U34.template.txt'), encoding='utf-8').read()
for k in BUILDS:
    readme = (readme.replace('{STAMP_' + k + '}', stamps[k]).replace('{BYTES_' + k + '}', f'{os.path.getsize(paths[k]):,}')
              .replace('{SHA_' + k + '}', sha256(paths[k])))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U34.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(recs['B'], what='Theft4-NX U34 console run package (docs/switch-port/22-u21-report.md section 19 (U34))',
           builds={k: {'stamp': stamps[k], 'nro': BUILDS[k][1], 'nacp_name': recs[k]['nro']['name'],
                       'nacp_version': recs[k]['nro']['version'], 'cmake_options': recs[k]['cmake_options']}
                   for k in BUILDS},
           files=files,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + recs['B']['dksh_cache']['sha256'],
           session='LEGGIMI-U34.txt: A (u33), B (u34pgo), A, B, each U25audio twice, 45 s from 150 s; then B with CPU '
                   '(U25audio, U34mixR, U34fpcr3, U25audio); then B with FLICKER (U25audio, U34cap10, U25audio, '
                   'U34cap10); optional P (u33pgo) with FLICKERP')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
