"""U33: the run's gta4.toml files (out/u33/variants), from U32's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A): U25audio twice, 45 s each from 150 s after the first frame, no
diagnostic on. A is U29's diet NRO (0.7.0-u29diet, the same file U30-U32 used), B is U33 (0.7.0-u33: U32 B's code with
LTO, the mixer as a live layout key, the stack sampler kept as the toml says, the U33 presets). Launches of NRO B
with their own toml, one variable each:
  mix:     the mixer's placement compared inside one launch: U25audio, U33mix3 (core 3 only), U33mix3p (prefers core 3),
           U25audio, 45 s each from 150 s (A B C A: the launch's drift cancels in A against B and C);
  profile: the stack sampler, the GPU profile split by pixel shader with its pixel and Zcull counters, one resolve trace
           every 30 s, the main thread's waits by who ends them (t4_wait_census, U26-U27); one segment, not a timing run;
  flicker: gta4_renut_clamp_7e3_skip_additive off (every 7e3 target clamped, additive lights too; U31's FLICKER never ran:
           the U31 B crashed before the street).
NRO P (0.7.0-u33pgo, the instrumented build of U33's sources) plays with the pgo toml: no benchmark, log warn."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u33', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U33: the run's settings. Two NROs read the test's file: 0.7.0-u29diet (A, the baseline) and 0.7.0-u33 (B). No menu needed.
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
             dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U33"')),
    'mix': ('NRO B, one launch: the mixer on core 3 against cores 0-2 in one launch (A B C A, 45 s each from 150 s)',
            dict(PLAN, t4_bench_plan='"U25audio,U33mix3,U33mix3p,U25audio"', t4_bench_scene='"U33mix"')),
    'profile': ('OPTIONAL, NRO B, one launch: the stack sampler, the GPU profile by pixel shader with its counters, a '
                'resolve trace every 30 s; not a timing run',
                dict(PLAN, switch_profile_stacks='true', renut_gpu_profile='10.0',
                     banjo_renut_diag_gpu_shaders='true', renut_gpu_profile_counters='true',
                     banjo_renut_diag_resolve_trace='true', t4_wait_census='true', t4_bench_plan='"U25audio"',
                     t4_bench_scene='"U33profile"')),
    'flicker': ('OPTIONAL, NRO B, one launch: the 7e3 clamp on the additive lights too (restart-only key); look at the '
                'signs, the street lights and the lamp discs',
                dict(PLAN, gta4_renut_clamp_7e3_skip_additive='false', t4_bench_plan='"U25audio"',
                     t4_bench_scene='"U33flicker"')),
    'pgo': ('NRO P only (the instrumented build): normal play, no benchmark; it writes pgo/banjo_pgo_<N>.stream',
            {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U33{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
