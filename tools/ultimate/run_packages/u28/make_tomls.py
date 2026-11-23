"""U28: the run's two gta4.toml (out/u28/variants), from U27's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A): U25audio (the U26/U27 defaults) / U28resolve (the same with
banjo_renut_resolve_skip off: the flicker candidate, alone) / U25audio, 45 s each from 150 s after the first frame, no
diagnostic on, the console's auto-sleep off while the plan runs (t4_bench.cpp, U28). The NRO (u28 = -O3, u28lto = LTO)
is the only difference between launches; each CSV row names its build."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u28', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U28: the run's settings. Two NROs read this file: 0.7.0-u28 (-O3) and 0.7.0-u28lto (LTO). No menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
banjo_renut_dynamic_resolution = false
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

VARIANTS = {
    '': ('to play: the U26/U27 defaults (U27\'s worker priorities stay off: no gain on the console), log_level "warn"',
         {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
    'test': ('THE TEST, each launch: U25audio / U28resolve / U25audio, 45 s each from 150 s; no diagnostic on',
             {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 't4_bench_auto_after_s': 150,
              't4_bench_auto_seconds': 45, 't4_bench_warmup_s': 5, 't4_bench_plan': '"U25audio,U28resolve,U25audio"',
              't4_bench_scene': '"U28"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U28{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
