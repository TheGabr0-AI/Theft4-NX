"""U30: the run's gta4.toml files (out/u30/variants), from U29's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A): U25audio twice, 45 s each from 150 s after the first frame, no
diagnostic on, the console's auto-sleep off while the plan runs. A is U29's B NRO (0.7.0-u29diet, the register diet:
U29's measured best), B is U30 (0.7.0-u30: the base's ports 250-254, 204 more machine copies, the XMA cache that
cannot terminate the game); each CSV row names its build. The flicker toml (optional, NRO B, one launch, one key):
banjo_deko3d_depth_handover off from the start, one segment for its cost."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u30', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U30: the run's settings. Two NROs read this file: 0.7.0-u29diet (A, the U29 baseline) and 0.7.0-u30 (B). No menu needed.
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
    '': ('to play: the U26-U28 defaults, log_level "warn"',
         {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
    'test': ('THE TEST, each launch: U25audio twice, 45 s each from 150 s; no diagnostic on',
             dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U30"')),
    # Optional flicker launch of NRO B, one key: the depth hand-over off (a depth resolve drawn again instead of sampling
    # the target's image). U29 ruled the resolve skip out (0 skips in every launch) and the copy-run barriers are off by
    # default since U30 (the base's port 250, now logged).
    'flicker': ('OPTIONAL, NRO B, one launch: banjo_deko3d_depth_handover off from the start, one segment',
                dict(PLAN, t4_bench_plan='"U25audio"', t4_bench_scene='"U30handover"',
                     banjo_deko3d_depth_handover='false')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U30{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
