"""U40: the run's gta4.toml files (out/u40/variants), from U39's. Refuses to overwrite.
test (COPY_TO_SD): B only (0.7.0-u40, *_u35 keys), from 120 s of gameplay (entry: 3 s in a row with >= 500 draws a frame
and <= 40 frames, t4_bench_origin_fps): U40aggressive, U40base, U40fast, U40aggressive, U40fast, U40base, U40aggressive
(each preset's segments centred on the 4th), then U40prof (the GPU's time by kind of work and the stack sampler). The
dynamic resolution (540-720) and the kick submits are on from the start (both read at start); U40base holds them back
(t4_drs_budget_ms 999: the height climbs to 720; t4_kick_submit_hold). 10 s of warm-up: a climb from 540 to 720 takes
~6 s (one step of 36 lines a second). play (GIOCARE): B at U40fast, dynamic resolution 540-720."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u40', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U40: the run's settings, for the U40 NRO (0.7.0-u40: the *_u35 keys). No menu needed.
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
PLAN_B = 'U40aggressive,U40base,U40fast,U40aggressive,U40fast,U40base,U40aggressive,U40prof'

VARIANTS = {
    'test': ('THE TEST, B only: 45 s segments after 10 s of warm-up each, from 120 s of gameplay',
             dict(banjo_deko3d_kick_submit='true', t4_bench_auto_seconds=45, t4_bench_warmup_s=10,
                  t4_bench_origin_draws=500, t4_bench_play_after_s=120,
                  t4_preset_u35='"U40aggressive"', t4_bench_plan_u35=f'"{PLAN_B}"', t4_bench_scene_u35='"U40B"')),
    'play': ('to play: B at U40fast (the dynamic resolution on a 40 ms GPU budget, the mixer above the XMA decoder), '
             'log_level "warn"',
             {'t4_preset_u35': '"U40fast"', 'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U40-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
