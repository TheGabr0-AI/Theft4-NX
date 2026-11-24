"""U31: the run's gta4.toml files (out/u31/variants), from U30's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A): U25audio twice, 45 s each from 150 s after the first frame, no
diagnostic on. A is U29's diet NRO (0.7.0-u29diet: U29-U30's measured best, the same file U30 used), B is U31
(0.7.0-u31: U30's ports and copies, the deko3d command stage really on core 3, the merged unaligned vector loads in the
copies); each CSV row names its build. Two optional single-key launches of NRO B:
  nostage: banjo_deko3d_command_stage off (B without the stage: its share of B's result);
  flicker: gta4_renut_clamp_7e3_skip_additive off (every 7e3 target clamped, additive lights too: the 360 saturates the
           blended sum, our skip lets ONE/ONE lights run past it)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u31', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U31: the run's settings. Two NROs read this file: 0.7.0-u29diet (A, the baseline) and 0.7.0-u31 (B). No menu needed.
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
             dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U31"')),
    'nostage': ('OPTIONAL, NRO B, one launch: banjo_deko3d_command_stage off (restart-only key)',
                dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U31nostage"',
                     banjo_deko3d_command_stage='false')),
    'flicker': ('OPTIONAL, NRO B, one launch: gta4_renut_clamp_7e3_skip_additive off (additive lights clamped too)',
                dict(PLAN, t4_bench_plan='"U25audio"', t4_bench_scene='"U31clampall"',
                     gta4_renut_clamp_7e3_skip_additive='false')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U31{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
