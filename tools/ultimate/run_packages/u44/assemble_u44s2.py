"""U44 session 2: the console run folder out/console-runs/u44 from package_switch.py's outputs out/console-runs/u44pgo-base
(NRO F, U44 with the session 1 training's profile) and, when built, out/console-runs/u44lto-base (NRO N, the same commit
without PGO). COPY_TO_SD gets F and launch 2's gta4.toml; AVVIO1-U42 the U42 launch's toml (the U42 NRO already on the
card); AVVIO3-U44-senza-PGO N and its toml; GIOCARE the toml to play (make_tomls_s2.py). No DKSH cache (the SD's stays).
Refuses to overwrite."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
BUILDS = {  # key: (package folder, NRO file name, the NACP name a forwarder shows, BANJO_PGO, LTO)
    'F': ('u44pgo-base', 'theft4-ultimate-u44-pgo.nro', 'Theft4-NX U44 - PGO', 'use', 'ON'),
    'N': ('u44lto-base', 'theft4-ultimate-u44-senza-pgo.nro', 'Theft4-NX U44 - senza PGO', '', 'ON'),
}
if not os.path.exists(os.path.join(R, 'console-runs', BUILDS['N'][0], 'package.json')):
    del BUILDS['N']  # the no-PGO NRO is optional
out = os.path.join(R, 'console-runs', 'u44')
var = os.path.join(R, 'u44', 'variants-s2')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
N_DIR = 'AVVIO3-U44-senza-PGO'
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
    assert recs[k]['cmake_options'].get('BANJO_SWITCH_LTO') == lto, f'{k}: LTO'
    got = recs[k]['cmake_options'].get('BANJO_PGO', '').lower()
    assert got == pgo or (not pgo and got in ('', 'off', 'none')), f'{k}: BANJO_PGO {got}'
assert len({r['nro']['version'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP version'
if 'N' in BUILDS:
    assert recs['N']['repository_commit'] == recs['F']['repository_commit'], 'N is not F\'s commit'
stamps = {k: r['build_commit_stamp'] for k, r in recs.items()}
for sub in (SD, 'AVVIO1-U42', 'AVVIO2-U44', 'GIOCARE') + ((N_DIR,) if 'N' in BUILDS else ()):
    os.makedirs(os.path.join(out, sub))
paths = {}
for k, (base, fname, *_rest) in BUILDS.items():
    b = os.path.join(R, 'console-runs', base)
    paths[k] = os.path.join(out, N_DIR if k == 'N' else SD, fname)
    shutil.copy2(os.path.join(b, SD, 'theft4-ultimate.nro'), paths[k])
    os.makedirs(os.path.join(out, 'elf-' + k))
    for f in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, f), os.path.join(out, 'elf-' + k, f))
tomls = [('gta4-U44-u44.toml', SD), ('gta4-U44-u42.toml', 'AVVIO1-U42'), ('gta4-U44-play.toml', 'GIOCARE')]
if 'N' in BUILDS:
    tomls.append(('gta4-U44-nopgo.toml', N_DIR))
for src, dst in tomls:
    shutil.copy2(os.path.join(var, src), os.path.join(out, dst, 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U44.template.txt'), encoding='utf-8').read()
if 'N' not in BUILDS:  # the no-PGO part of the README
    while '[[N]]' in readme:
        a, b = readme.index('[[N]]'), readme.index('[[/N]]') + len('[[/N]]')
        readme = readme[:a] + readme[b:]
readme = readme.replace('[[N]]', '').replace('[[/N]]', '')
for k in BUILDS:
    readme = (readme.replace('{STAMP_' + k + '}', stamps[k]).replace('{BYTES_' + k + '}', f'{os.path.getsize(paths[k]):,}')
              .replace('{SHA_' + k + '}', sha256(paths[k])))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U44.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(recs['F'], what='Theft4-NX U44 console run package, session 2 (docs/switch-port/22-u21-report.md section 31)',
           builds={k: {'stamp': stamps[k], 'nro': BUILDS[k][1], 'nacp_name': recs[k]['nro']['name'],
                       'nacp_version': recs[k]['nro']['version'], 'cmake_options': recs[k]['cmake_options']}
                   for k in BUILDS},
           files=files,
           pgo_profile='F: ultimate/pgo-u44-trn (the U44 session 1 training stream banjo_pgo_1.stream of NRO '
                       '323b6660f597+u44trn, merged by tools/pgo_merge.py: 572 .gcda; a copy of ultimate/pgo-inplace)',
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + recs['F']['dksh_cache']['sha256'],
           session='LEGGIMI-U44.txt: launch 1 the U42 NRO at U42aggressive, launch 2 F at U44, launch 3 (optional) N at '
                   'U44; each from 120 s, 10 s + 45 s x 6; the same street; the population at 1')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
