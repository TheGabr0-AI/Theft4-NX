"""U33 (from U32's): the console run folder out/console-runs/u33 from package_switch.py's outputs
(out/console-runs/u29diet-base: NRO A, U29's register-diet build, the baseline; u33-base: NRO B, U33 with LTO;
u33pgo-base: NRO P, the PGO-instrumented build of U33's sources, for the profile session). COPY_TO_SD gets A and B side
by side under their own file names and the test's gta4.toml; MIX, PROFILE, FLICKER and GIOCARE hold their tomls; PGO
holds NRO P and its toml. The NACP names must be the ones the forwarders will show, and different. No DKSH cache (the
SD's stays). Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
BUILDS = {  # key: (package folder, NRO file name, the NACP name a forwarder shows, folder in the package)
    'A': ('u29diet-base', 'theft4-ultimate-u29-diet.nro', 'Theft4-NX U29 - Diet', None),
    'B': ('u33-base', 'theft4-ultimate-u33.nro', 'Theft4-NX U33', None),
    'P': ('u33pgo-base', 'theft4-ultimate-u33-pgo.nro', 'Theft4-NX U33 - PGO', 'PGO'),
}
out = os.path.join(R, 'console-runs', 'u33')
var = os.path.join(R, 'u33', 'variants')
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
assert recs['B']['cmake_options'].get('BANJO_SWITCH_LTO') == 'ON', 'B is not the LTO build'
assert recs['P']['cmake_options'].get('BANJO_PGO') == 'generate', 'P is not the instrumented build'
assert recs['P']['repository_commit'] == recs['B']['repository_commit'], 'P and B are not built from one commit'
stamps = {k: r['build_commit_stamp'] for k, r in recs.items()}
for sub in (SD, 'GIOCARE', 'MIX', 'PROFILE', 'FLICKER', 'PGO'):
    os.makedirs(os.path.join(out, sub))
paths = {}
for k, (base, fname, _, sub) in BUILDS.items():
    b = os.path.join(R, 'console-runs', base)
    paths[k] = os.path.join(out, sub or SD, fname)
    shutil.copy2(os.path.join(b, SD, 'theft4-ultimate.nro'), paths[k])
    os.makedirs(os.path.join(out, 'elf-' + k))
    for f in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, f), os.path.join(out, 'elf-' + k, f))
for src, dst in (('gta4-U33-test.toml', SD), ('gta4-U33.toml', 'GIOCARE'), ('gta4-U33-mix.toml', 'MIX'),
                 ('gta4-U33-profile.toml', 'PROFILE'), ('gta4-U33-flicker.toml', 'FLICKER'), ('gta4-U33-pgo.toml', 'PGO')):
    shutil.copy2(os.path.join(var, src), os.path.join(out, dst, 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U33.template.txt'), encoding='utf-8').read()
for k in BUILDS:
    readme = (readme.replace('{STAMP_' + k + '}', stamps[k]).replace('{BYTES_' + k + '}', f'{os.path.getsize(paths[k]):,}')
              .replace('{SHA_' + k + '}', sha256(paths[k])))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U33.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(recs['A'], what='Theft4-NX U33 console run package (docs/switch-port/22-u21-report.md section 18 (U33))',
           builds={k: {'stamp': stamps[k], 'nro': BUILDS[k][1], 'nacp_name': recs[k]['nro']['name'],
                       'nacp_version': recs[k]['nro']['version'], 'cmake_options': recs[k]['cmake_options']}
                   for k in BUILDS},
           files=files,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + recs['A']['dksh_cache']['sha256'],
           session='LEGGIMI-U33.txt: A (u29diet), B (u33), A, each U25audio twice, 45 s from 150 s; then B with MIX '
                   '(U25audio, U33mix3, U33mix3p, U25audio); then P (PGO session, normal play); optional B with PROFILE '
                   'and FLICKER')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
