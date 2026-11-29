"""U37: the run's gta4.toml files (out/u37/variants), from U36's. Refuses to overwrite.
One toml for both NROs (COPY_TO_SD), launched B first, then A, segments of 45 s from 120 s. NRO B (0.7.0-u37) reads the
*_u35 keys: U37risk, U37base, U37fast, U37base, U37risk (symmetric, so a steady drift cancels in each pair), then U37smaa
with SMAA's before/after captures (banjo_renut_diag_smaa_compare_s: SMAA's own frames only). NRO A (0.7.0-u34pgo, the U34
PGO baseline) reads the plain keys: U25audio, U34mixR, U25audio. No MSAA launch (U36: +3.1-3.9 ms of GPU, nothing seen).
GIOCARE: A at U25audio, B at U37fast, log_level "warn"; also the toml of the optional PGO training NRO (it is U37)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u37', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U37: the run's settings. Two NROs read this file: 0.7.0-u34pgo (A, the baseline: plain keys) and 0.7.0-u37 (B: the *_u35 keys). No menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
banjo_renut_dynamic_resolution = false
switch_profile_stacks = false
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))
TIMING = {'t4_bench_auto_after_s': 120, 't4_bench_auto_seconds': 45, 't4_bench_warmup_s': 5}

VARIANTS = {
    '': ('to play (and the PGO training NRO): A at U25audio, B at U37fast, log_level "warn"',
         {'t4_preset': '"U25audio"', 't4_preset_u35': '"U37fast"', 'log_level': '"warn"'}),
    'test': ('THE TEST, launches B then A: 45 s segments from 120 s; SMAA captures in the last B segment only',
             dict(TIMING, t4_preset='"U25audio"', t4_bench_plan='"U25audio,U34mixR,U25audio"',
                  t4_bench_scene='"U37A"', t4_preset_u35='"U37risk"',
                  t4_bench_plan_u35='"U37risk,U37base,U37fast,U37base,U37risk,U37smaa"', t4_bench_scene_u35='"U37B"',
                  banjo_renut_diag_smaa_compare_s=15)),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U37{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
