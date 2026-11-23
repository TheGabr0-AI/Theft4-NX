"""U29 (from U28's): the console run folder out/console-runs/u29 from package_switch.py's two outputs
(out/console-runs/u29o3-base: NRO A, U28's generated code; u29diet-base: NRO B, the register diet; one host commit apart
at most). COPY_TO_SD gets both NROs side by side under their own file names and the test's gta4.toml; GIOCARE and
FLICKER-1 / FLICKER-2 hold the toml to play with and the two optional flicker launches' (one key each). The two NACP names must be the ones the
forwarders will show, and different. No DKSH cache (the SD's stays). Refuses to overwrite anything."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
BUILDS = {  # key: (package folder, NRO file name on the SD, the NACP name a forwarder shows)
    'A': ('u29o3-base', 'theft4-ultimate-u29-o3.nro', 'Theft4-NX U29 - O3'),
    'B': ('u29diet-base', 'theft4-ultimate-u29-diet.nro', 'Theft4-NX U29 - Diet'),
}
out = os.path.join(R, 'console-runs', 'u29')
var = os.path.join(R, 'u29', 'variants')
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
for k, (_, _, name) in BUILDS.items():
    nro = recs[k]['nro']
    assert nro['name'] == name and nro.get('names_by_language') == [name], f'{k}: NACP {nro.get("names_by_language")}'
assert len({r['nro']['name'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP name'
assert len({r['nro']['version'] for r in recs.values()}) == len(BUILDS), 'two NROs with one NACP version'
stamps = {k: r['build_commit_stamp'] for k, r in recs.items()}
for sub in (SD, 'GIOCARE', 'FLICKER-1', 'FLICKER-2'):
    os.makedirs(os.path.join(out, sub))
for k, (base, fname, _) in BUILDS.items():
    b = os.path.join(R, 'console-runs', base)
    shutil.copy2(os.path.join(b, SD, 'theft4-ultimate.nro'), os.path.join(out, SD, fname))
    os.makedirs(os.path.join(out, 'elf-' + k))
    for f in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, f), os.path.join(out, 'elf-' + k, f))
shutil.copy2(os.path.join(var, 'gta4-U29-test.toml'), os.path.join(out, SD, 'gta4.toml'))
shutil.copy2(os.path.join(var, 'gta4-U29.toml'), os.path.join(out, 'GIOCARE', 'gta4.toml'))
shutil.copy2(os.path.join(var, 'gta4-U29-flicker-copy.toml'), os.path.join(out, 'FLICKER-1', 'gta4.toml'))
shutil.copy2(os.path.join(var, 'gta4-U29-flicker-resolve.toml'), os.path.join(out, 'FLICKER-2', 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U29.template.txt'), encoding='utf-8').read()
for k, (_, fname, _) in BUILDS.items():
    nro = os.path.join(out, SD, fname)
    readme = (readme.replace('{STAMP_' + k + '}', stamps[k]).replace('{BYTES_' + k + '}', f'{os.path.getsize(nro):,}')
              .replace('{SHA_' + k + '}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U29.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
rec = dict(recs['A'], what='Theft4-NX U29 console run package (docs/switch-port/22-u21-report.md section 14 (U29))',
           builds={k: {'stamp': stamps[k], 'nro': BUILDS[k][1], 'nacp_name': recs[k]['nro']['name'],
                       'nacp_version': recs[k]['nro']['version']} for k in BUILDS},
           files=files,
           dksh_cache_note='not in COPY_TO_SD: the SD keeps its own deko3d_shaders.bin; the cache the package was '
                           'checked against: ' + recs['A']['dksh_cache']['sha256'],
           session='LEGGIMI-U29.txt: three launches A (u29o3), B (u29diet), A; each U25audio twice, 45 s from 150 s; '
                   'optional flicker launches of A: banjo_deko3d_copy_run_barriers off, then banjo_renut_resolve_skip off, from the start')
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(rec, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
