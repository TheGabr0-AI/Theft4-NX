"""U41: the run's gta4.toml files (out/u41/variants), from U40's. Refuses to overwrite.
test (COPY_TO_SD): from 120 s of gameplay, 20 s of warm-up and 40 s a segment (the population needs seconds to follow
t4_density_*): U41aggressive, U41base, U41fast, U41aggressive, U41fast, U41base, U41aggressive (each preset centred on
the 4th), then U41prof. The dynamic resolution (540-720) is on from the start; U41base holds it at 720.
diag (DIAGNOSI, a second short launch): the same NRO at U41prof with what is read at start only: the guest wait census
(t4_wait_census: who waits on whom, the frame's chain), the GPU profile split by shader with the pixel counters at
540 lines (what does not scale), and the game mixing for stereo (audio_speaker_config 1: the mixer's ms a block against
the test's 5.1).
play (GIOCARE): U41fast (what U40 confirmed)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u41', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U41: the run's settings, for the U41 NRO (0.7.0-u41: the *_u35 keys). No menu needed.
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
PLAN = 'U41aggressive,U41base,U41fast,U41aggressive,U41fast,U41base,U41aggressive,U41prof'
BENCH = dict(t4_bench_auto_seconds=40, t4_bench_warmup_s=20, t4_bench_origin_draws=500, t4_bench_play_after_s=120)

VARIANTS = {
    'test': ('THE TEST: 40 s segments after 20 s of warm-up each, from 120 s of gameplay',
             dict(BENCH, t4_preset_u35='"U41aggressive"', t4_bench_plan_u35=f'"{PLAN}"', t4_bench_scene_u35='"U41B"')),
    'diag': ('DIAGNOSIS (second launch): U41prof twice with the wait census, the GPU profile by shader and pixel '
             'counters, the game mixing for stereo',
             dict(BENCH, t4_wait_census='true', banjo_renut_diag_gpu_shaders='true', renut_gpu_profile_counters='true',
                  sasrt_gpu_diag_profile_vs='true', audio_speaker_config=1,
                  t4_preset_u35='"U41prof"', t4_bench_plan_u35='"U41prof,U41prof"', t4_bench_scene_u35='"U41D"')),
    'play': ('to play: U41fast (the dynamic resolution on a 40 ms GPU budget, the mixer above the XMA decoder), '
             'log_level "warn"',
             {'t4_preset_u35': '"U41fast"', 'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U41-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
