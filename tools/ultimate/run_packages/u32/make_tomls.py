"""U32: the run's gta4.toml files (out/u32/variants), from U31's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A): U25audio twice, 45 s each from 150 s after the first frame, no
diagnostic on. A is U29's diet NRO (0.7.0-u29diet, the measured best, the same file U30 and U31 used), B is U32
(0.7.0-u32: U31's code, the merged loads without the run-time offset test where the offset register is 16, the
command stage's Zcull fix with the stage OFF by default, the whole program with LTO). Two optional launches of NRO B:
  stage:   banjo_deko3d_command_stage on (the stage on core 3, fixed after U31's crash; its share and its safety);
  profile: switch_profile_stacks and renut_gpu_profile on, one segment (the per-function samples U30 and U31 did not
           have, and the GPU's time by kind of work; its times are not compared with the others: both cost time)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u32', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U32: the run's settings. Two NROs read this file: 0.7.0-u29diet (A, the baseline) and 0.7.0-u32 (B). No menu needed.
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
PLAN = {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 't4_bench_auto_after_s': 150,
        't4_bench_auto_seconds': 45, 't4_bench_warmup_s': 5}

VARIANTS = {
    '': ('to play: the defaults, log_level "warn"',
         {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
    'test': ('THE TEST, each launch: U25audio twice, 45 s each from 150 s; no diagnostic on',
             dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U32"')),
    'stage': ('OPTIONAL, NRO B, one launch: banjo_deko3d_command_stage on (restart-only key)',
              dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U32stage"',
                   banjo_deko3d_command_stage='true')),
    'profile': ('OPTIONAL, NRO B, one launch: the stack sampler and the GPU profile (by kind of work, every 10 s) on; '
                'not a timing run',
                dict(PLAN, switch_profile_stacks='true', renut_gpu_profile='10.0', t4_bench_plan='"U25audio"',
                     t4_bench_scene='"U32profile"')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U32{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
