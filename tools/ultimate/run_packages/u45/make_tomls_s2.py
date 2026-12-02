"""U45 session 2: the gta4.toml files (out/u45/variants-s2). Refuses to overwrite.
One measured launch per NRO in the same street, the same bench plan as U44's session 2 (from 120 s of gameplay, 10 s of
warm-up and 45 s a segment, six segments: ~7.5 min), one preset for the whole launch:
  u44 (AVVIO1-U44): the U44 NRO already on the card (0.7.0-u44) at U44 (session 2 of U44: ~20 fps, 16 stalls);
  u45 (AVVIO2-U45): the U45 NRO (the profile of U45's session 1) at U44 (U45's new keys are on by default).
play (GIOCARE): the U45 NRO at U44, log_level "warn"."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u45', 'variants-s2')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U45 session 2: no menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
switch_profile_stacks = false
masseffect_io_ranges_mb = 192
banjo_renut_dynamic_resolution = true  # read at start; the presets set its budget (t4_drs_budget_ms)
banjo_renut_dynamic_handheld_low = 540
banjo_renut_dynamic_handheld_high = 720
t4_preset = "U25audio"  # an older NRO (no *_u35 keys) plays as U34
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))


def bench(preset, scene):
    return dict(t4_bench_auto_seconds=45, t4_bench_warmup_s=10, t4_bench_origin_draws=500, t4_bench_play_after_s=120,
                t4_preset_u35=f'"{preset}"', t4_bench_plan_u35='"' + ','.join([preset] * 6) + '"',
                t4_bench_scene_u35=f'"{scene}"')


VARIANTS = {
    'u44': ('AVVIO1-U44: the U44 NRO at U44, six 45 s segments from 120 s', bench('U44', 'U44R')),
    'u45': ('AVVIO2-U45: the U45 NRO (new PGO) at U44, six 45 s segments from 120 s', bench('U44', 'U45F')),
    'play': ('GIOCARE: the U45 NRO at U44, log_level "warn"', {'t4_preset_u35': '"U44"', 'log_level': '"warn"'}),
}

for name, (why, extra) in VARIANTS.items():
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U45-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)
print(sorted(os.listdir(out)))
