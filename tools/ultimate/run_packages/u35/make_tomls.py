"""U35: the run's gta4.toml files (out/u35/variants), from U34's. Refuses to overwrite.
One toml for both NROs (COPY_TO_SD), launched A, B, A: NRO A (0.7.0-u34pgo, the U34 PGO baseline) reads the plain keys,
NRO B (0.7.0-u35) its *_u35 keys (t4_bench.cpp, U35; U34 only warns "unknown cvar" about them).
  A: U25audio, U34mixR, U25audio (the baseline twice around the mixer layout, 45 s each from 150 s);
  B: U35base (= U25audio, the U34 renderer), U35safe (U34mixR layout + t4_restore_clear_skip), U35aggr (U35safe +
     t4_restore_elide), U35safe, U35base: the launch's drift cancels around the aggressive step.
EXTRA (NRO B only, optional): U35safe, U35nohand (colour hand-over off), U35safe, U35nohand.
GIOCARE: to play: A at U25audio, B at U35safe, log_level "warn"."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u35', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U35: the run's settings. Two NROs read this file: 0.7.0-u34pgo (A, the baseline: plain keys) and 0.7.0-u35 (B: the *_u35 keys). No menu needed.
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
TIMING = {'t4_bench_auto_after_s': 150, 't4_bench_auto_seconds': 45, 't4_bench_warmup_s': 5}

VARIANTS = {
    '': ('to play: A at U25audio, B at U35safe, log_level "warn"',
         {'t4_preset': '"U25audio"', 't4_preset_u35': '"U35safe"', 'log_level': '"warn"'}),
    'test': ('THE TEST, launches A B A (then EXTRA with B): 45 s segments from 150 s, no diagnostic on',
             dict(TIMING, t4_preset='"U25audio"', t4_bench_plan='"U25audio,U34mixR,U25audio"',
                  t4_bench_scene='"U35A"', t4_preset_u35='"U35base"',
                  t4_bench_plan_u35='"U35base,U35safe,U35aggr,U35safe,U35base"', t4_bench_scene_u35='"U35B"')),
    'extra': ('NRO B only, optional: the colour hand-over off against U35safe (45 s each from 150 s)',
              dict(TIMING, t4_preset='"U25audio"', t4_preset_u35='"U35safe"',
                   t4_bench_plan_u35='"U35safe,U35nohand,U35safe,U35nohand"', t4_bench_scene_u35='"U35hand"')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U35{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
