"""U38: the run's gta4.toml files (out/u38/variants), from U37's. Refuses to overwrite.
test (COPY_TO_SD): one toml for both NROs, B first, then A. NRO B (0.7.0-u38) reads the *_u35 keys and counts its plan
from the gameplay's entry (t4_bench_origin_draws, t4_bench_play_after_s: 120 s of play): U38risk, U38base, U38fast,
U38stream, U38fast, U38base, U38risk (each pair centred on the fourth segment, so a steady drift cancels for all four).
NRO A (0.7.0-u34pgo) reads the plain keys and counts from its first frame: 175 s = ~55 s of loading screen + 120 s.
play (GIOCARE): B at U38fast, A at U25audio, dynamic resolution 540-720 lines (75 %-100 %), log_level "warn".
training (PGO_TRAINING): the U38 training NRO at U38stream (the mixer off core 3: the instrumented mixer filled it in
U37's training, audio 81-85 %), no benchmark, log_level "warn"."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u38', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U38: the run's settings. Two NROs read this file: 0.7.0-u34pgo (A, the baseline: plain keys) and 0.7.0-u38 (B: the *_u35 keys). No menu needed.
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
PLAN_B = 'U38risk,U38base,U38fast,U38stream,U38fast,U38base,U38risk'

VARIANTS = {
    'test': ('THE TEST, launches B then A: 45 s segments, B from 120 s of gameplay, A from 175 s after its first frame',
             dict(FIXED, t4_bench_auto_after_s=175, t4_bench_auto_seconds=45, t4_bench_warmup_s=5,
                  t4_bench_origin_draws=300, t4_bench_play_after_s=120,
                  t4_preset='"U25audio"', t4_bench_plan='"U25audio,U34mixR,U25audio"', t4_bench_scene='"U38A"',
                  t4_preset_u35='"U38risk"', t4_bench_plan_u35=f'"{PLAN_B}"', t4_bench_scene_u35='"U38B"')),
    'play': ('to play: B at U38fast, A at U25audio, dynamic resolution 540-720 lines, log_level "warn"',
             {'banjo_renut_dynamic_resolution': 'true', 'banjo_renut_dynamic_handheld_low': 540,
              'banjo_renut_dynamic_handheld_high': 720, 't4_preset': '"U25audio"', 't4_preset_u35': '"U38fast"',
              'log_level': '"warn"'}),
    'training': ('the U38 PGO training NRO: U38stream (the mixer off core 3), no benchmark, log_level "warn"',
                 dict(FIXED, t4_preset='"U25audio"', t4_preset_u35='"U38stream"', log_level='"warn"')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U38-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
