"""U39 (from U38's): the console run folder out/console-runs/u39 from package_switch.py's outputs
(out/console-runs/u34pgo-base: NRO A, the U34 PGO baseline; u39pgo-base: NRO B, U39 with the profile of U38's training;
and, when it was built, u39pgogen-base: NRO T, U39 instrumented for the next profile). COPY_TO_SD gets A and B and the
test's gta4.toml (one file for both: make_tomls.py); GIOCARE the toml to play; PGO_TRAINING T and its own toml. No DKSH
cache (the SD's stays). Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
BUILDS = {  # key: (package folder, NRO file name, the NACP name a forwarder shows, BANJO_PGO, LTO)
    'A': ('u34pgo-base', 'theft4-ultimate-u34-pgo.nro', 'Theft4-NX U34 - PGO', 'use', 'ON'),
    'B': ('u39pgo-base', 'theft4-ultimate-u39-pgo.nro', 'Theft4-NX U39 - PGO', 'use', 'ON'),
    'T': ('u39pgogen-base', 'theft4-ultimate-u39-pgo-training.nro', 'Theft4-NX U39 - PGO training', 'GENERATE', 'OFF'),
}
if not os.path.exists(os.path.join(R, 'console-runs', BUILDS['T'][0], 'package.json')):
    del BUILDS['T']  # the training NRO is optional
out = os.path.join(R, 'console-runs', 'u39')
var = os.path.join(R, 'u39', 'variants')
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
for k, (_, _, name, pgo, lto) in BUILDS.items():
    nro = recs[k]['nro']
    assert nro['name'] == name and nro.get('names_by_language') == [name], f'{k}: NACP {nro.get("names_by_language")}'
    assert recs[k]['cmake_options'].get('BANJO_SWITCH_LTO') == lto, f'{k}: LTO {recs[k]["cmake_options"].get("BANJO_SWITCH_LTO")}'
    assert recs[k]['cmake_options'].get('BANJO_PGO', '').lower() == pgo.lower(), f'{k}: BANJO_PGO'
assert len({r['nro']['name'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP name'
assert len({r['nro']['version'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP version'
if 'T' in BUILDS:
    assert recs['T']['repository_commit'] == recs['B']['repository_commit'], 'T is not B\'s commit'
stamps = {k: r['build_commit_stamp'] for k, r in recs.items()}
for sub in (SD, 'GIOCARE') + (('PGO_TRAINING',) if 'T' in BUILDS else ()):
    os.makedirs(os.path.join(out, sub))
paths = {}
for k, (base, fname, *_rest) in BUILDS.items():
    b = os.path.join(R, 'console-runs', base)
    paths[k] = os.path.join(out, 'PGO_TRAINING' if k == 'T' else SD, fname)
    shutil.copy2(os.path.join(b, SD, 'theft4-ultimate.nro'), paths[k])
    if k != 'T':
        os.makedirs(os.path.join(out, 'elf-' + k))
        for f in ('theft4-ultimate.elf', 'renut.map'):
            shutil.copy2(os.path.join(b, f), os.path.join(out, 'elf-' + k, f))
tomls = [('gta4-U39-test.toml', SD), ('gta4-U39-play.toml', 'GIOCARE')]
if 'T' in BUILDS:
    tomls.append(('gta4-U39-training.toml', 'PGO_TRAINING'))
for src, dst in tomls:
    shutil.copy2(os.path.join(var, src), os.path.join(out, dst, 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U39.template.txt'), encoding='utf-8').read()
if 'T' not in BUILDS:  # the training part of the README
    a, b = readme.index('[[PGO]]'), readme.index('[[/PGO]]') + len('[[/PGO]]')
    readme = readme[:a] + ' (Nessuna NRO di addestramento PGO in questo pacchetto.)\n' + readme[b:]
    while '[[PGO]]' in readme:
        a, b = readme.index('[[PGO]]'), readme.index('[[/PGO]]') + len('[[/PGO]]')
        readme = readme[:a] + readme[b:]
readme = readme.replace('[[PGO]]', '').replace('[[/PGO]]', '')
for k in BUILDS:
    readme = (readme.replace('{STAMP_' + k + '}', stamps[k]).replace('{BYTES_' + k + '}', f'{os.path.getsize(paths[k]):,}')
              .replace('{SHA_' + k + '}', sha256(paths[k])))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U39.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(recs['B'], what='Theft4-NX U39 console run package (docs/switch-port/22-u21-report.md section 25 (U39))',
           builds={k: {'stamp': stamps[k], 'nro': BUILDS[k][1], 'nacp_name': recs[k]['nro']['name'],
                       'nacp_version': recs[k]['nro']['version'], 'cmake_options': recs[k]['cmake_options']}
                   for k in BUILDS},
           files=files,
           pgo_profile='B: ultimate/pgo-u38-trn (U38 training stream banjo_pgo_1.stream, 562 .gcda, the training toml; the folder name '
                       'rewritten in the stream, pgo-inplace untouched)',
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + recs['B']['dksh_cache']['sha256'],
           session='LEGGIMI-U39.txt: B first (u39, from 120 s of gameplay: U39aggressive, U39base, U39fast, U39jobs, '
                   'U39hr, U39fast, U39base, U39aggressive, then U39prof), then optionally A (u34pgo, from 175 s after '
                   'its first frame: U25audio, U34mixR, U25audio)')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
