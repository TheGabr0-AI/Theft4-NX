"""U27: the run's gta4.toml and its stage tomls (out/u27/variants), from U26's. Refuses to overwrite.
Stage 1 (A/B): the joined workers at the main thread's priority against the U26 defaults, one variable a preset,
alternated in one session (paired), no diagnostic on: U25audio (= the U26 NRO's defaults), U27jobs (task and animation
workers 0x3A), U25audio, U27jobs, U27anim (animation workers alone 0x3A), U25audio.
Stage 2 (who wakes whom): the wait census with U27's "woken by" edges, U27jobs then U25audio, with the GPU profile."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u27', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U27: the run's settings. Check in hbmenu that the NRO's version is 0.7.0-u27. No menu needed.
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

BENCH = {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 't4_bench_auto_after_s': 180,
         't4_bench_auto_seconds': 45, 't4_bench_warmup_s': 5}
VARIANTS = {
    # to play: the U26 defaults (the U27 priorities are not defaults until the console says so), warnings and errors
    '': ('to play: the U26 defaults, log_level "warn" (warnings and errors kept)',
         {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
    '1-ab': ('STAGE 1, the A/B: U25audio (U26 defaults) / U27jobs / U25audio / U27jobs / U27anim / U25audio, 45 s each '
             'from 180 s; no diagnostic on',
             dict(BENCH, t4_bench_plan='"U25audio,U27jobs,U25audio,U27jobs,U27anim,U25audio"',
                  t4_bench_scene='"U27-ab"')),
    '2-waits': ('STAGE 2, who wakes whom: the wait census (with the waker of each wait), U27jobs then U25audio, 45 s '
                'each from 180 s, the GPU profile',
                dict(BENCH, t4_bench_plan='"U27jobs,U25audio"', t4_wait_census='true', renut_gpu_profile=10.0,
                     t4_bench_scene='"U27-waits"')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U27{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
