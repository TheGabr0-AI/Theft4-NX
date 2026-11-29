"""U39: the run's gta4.toml files (out/u39/variants), from U38's. Refuses to overwrite.
test (COPY_TO_SD): B (0.7.0-u39, *_u35 keys) from 120 s of gameplay (entry: 3 s in a row with >= 500 draws a frame and <= 40
frames, t4_bench_origin_fps): U39aggressive, U39base, U39fast, U39jobs, U39hr, U39fast, U39base, U39aggressive (pairs
centred between the 4th and 5th), then U39prof (the stack sampler); A (0.7.0-u34pgo, optional) from 175 s after its first
frame. play (GIOCARE): B at U39fast, dynamic resolution 540-720."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u39', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U39: the run's settings. Two NROs read this file: 0.7.0-u34pgo (A, the baseline: plain keys) and 0.7.0-u39 (B: the *_u35 keys). No menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
switch_profile_stacks = false
masseffect_io_ranges_mb = 192  # room for rex_io_window_lazy's fills (U38 presets); A's range cache holds ~12 MB
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))
FIXED = {'banjo_renut_dynamic_resolution': 'false'}
PLAN_B = 'U39aggressive,U39base,U39fast,U39jobs,U39hr,U39fast,U39base,U39aggressive,U39prof'

VARIANTS = {
    'test': ('THE TEST, launches B then A: 45 s segments, B from 120 s of gameplay, A from 175 s after its first frame',
             dict(FIXED, t4_bench_auto_after_s=175, t4_bench_auto_seconds=45, t4_bench_warmup_s=5,
                  t4_bench_origin_draws=500, t4_bench_play_after_s=120,
                  t4_preset='"U25audio"', t4_bench_plan='"U25audio,U34mixR,U25audio"', t4_bench_scene='"U39A"',
                  t4_preset_u35='"U39aggressive"', t4_bench_plan_u35=f'"{PLAN_B}"', t4_bench_scene_u35='"U39B"')),
    'play': ('to play: B at U39fast, A at U25audio, dynamic resolution 540-720 lines, log_level "warn"',
             {'banjo_renut_dynamic_resolution': 'true', 'banjo_renut_dynamic_handheld_low': 540,
              'banjo_renut_dynamic_handheld_high': 720, 't4_preset': '"U25audio"', 't4_preset_u35': '"U39fast"',
              'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U39-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
