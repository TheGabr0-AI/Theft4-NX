"""U36: the run's gta4.toml files (out/u36/variants), from U35's. Refuses to overwrite.
One toml for both NROs (COPY_TO_SD), launched A, B, A, segments of 45 s from 120 s: NRO A (0.7.0-u34pgo, the U34 PGO
baseline) reads the plain keys: U25audio, U34mixR, U25audio; NRO B (0.7.0-u36) its *_u35 keys (read by U35 and later):
U36base (= U25audio, the U34 renderer), U36, U36smaa, U36, U36base.
MSAA (NRO B only, optional): msaa_level = 2 (GTA IV's own 2x for its G-buffer; read at start, so its own launch), U36
twice, against launch B's U36 segments. GIOCARE: A at U25audio, B at U36, log_level "warn"."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u36', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U36: the run's settings. Two NROs read this file: 0.7.0-u34pgo (A, the baseline: plain keys) and 0.7.0-u36 (B: the *_u35 keys). No menu needed.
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
    '': ('to play: A at U25audio, B at U36, log_level "warn"',
         {'t4_preset': '"U25audio"', 't4_preset_u35': '"U36"', 'log_level': '"warn"'}),
    'test': ('THE TEST, launches A B A (then MSAA with B): 45 s segments from 120 s, no diagnostic on',
             dict(TIMING, t4_preset='"U25audio"', t4_bench_plan='"U25audio,U34mixR,U25audio"',
                  t4_bench_scene='"U36A"', t4_preset_u35='"U36base"',
                  t4_bench_plan_u35='"U36base,U36,U36smaa,U36,U36base"', t4_bench_scene_u35='"U36B"')),
    'msaa': ("NRO B only, optional: msaa_level 2 (GTA IV's own 2x for its G-buffer; read at start), U36 twice",
             dict(TIMING, t4_preset='"U25audio"', t4_preset_u35='"U36"', t4_bench_plan_u35='"U36,U36"',
                  t4_bench_scene_u35='"U36msaa2"')),
}


def write(name, why, extra):
    base = BASE.replace('msaa_level = 1', 'msaa_level = 2') if name == 'msaa' else BASE
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U36{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(base + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
