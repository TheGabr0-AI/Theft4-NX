"""U42: the run's gta4.toml files (out/u42/variants), from U41's. Refuses to overwrite.
test (COPY_TO_SD): one launch, from 120 s of gameplay, 10 s of warm-up and 45 s a segment: U42aggressive, U42base,
U42fast, U42aggressive, U42fast, U42base, U42aggressive (each preset centred on the 4th). The population is the
console's in every preset; the dynamic resolution (540-720) is on from the start and U42base holds it at 720.
play (GIOCARE): U42fast."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u42', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U42: the run's settings, for the U42 NRO (0.7.0-u42: the *_u35 keys). No menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
switch_profile_stacks = false
masseffect_io_ranges_mb = 192  # room for rex_io_window_lazy's fills
banjo_renut_dynamic_resolution = true  # read at start; the presets set its budget (t4_drs_budget_ms)
banjo_renut_dynamic_handheld_low = 540
banjo_renut_dynamic_handheld_high = 720
t4_preset = "U25audio"  # an older NRO (no *_u35 keys) plays as U34
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))
PLAN = 'U42aggressive,U42base,U42fast,U42aggressive,U42fast,U42base,U42aggressive'

VARIANTS = {
    'test': ('THE TEST: 45 s segments after 10 s of warm-up each, from 120 s of gameplay',
             dict(t4_bench_auto_seconds=45, t4_bench_warmup_s=10, t4_bench_origin_draws=500, t4_bench_play_after_s=120,
                  t4_preset_u35='"U42aggressive"', t4_bench_plan_u35=f'"{PLAN}"', t4_bench_scene_u35='"U42B"')),
    'play': ('to play: U42fast (the dynamic resolution on a 40 ms GPU budget, the console\'s population), '
             'log_level "warn"',
             {'t4_preset_u35': '"U42fast"', 'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U42-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
