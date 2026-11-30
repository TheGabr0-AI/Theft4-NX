"""U43: the run's gta4.toml files (out/u43/variants), from U42's. Refuses to overwrite.
test1 (COPY_TO_SD, launch 1): from 120 s of gameplay, 10 s of warm-up and 45 s a segment: U43, U43base, U43old,
U43nohelp, U43, U43nohelp, U43old, U43 (U43 three times; the barrier alone (old) and the main thread's help alone (nohelp)
twice each). The base's kernel-wait ports (401-403: striped handle lookups,
critical sections on the address wait, the fast mutant acquire; read at start) on for the whole launch.
test2 (launch 2): those three keys off (the base's defaults) and no main-thread help: U43nohelp, U43base, U43nohelp,
U43old, U43nohelp (U43nohelp against launch 1's: the kernel keys; the fallback if launch 1 hangs or crashes).
flicker (FLICKER, optional): Zcull off for the whole launch (banjo_deko3d_zcull, read at start), U43 only.
play (GIOCARE): U43nohelp with the kernel keys (the main thread's help is new: U43 once launch 1 shows it safe)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u43', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U43: the run's settings, for the U43 NRO (0.7.0-u43: the *_u35 keys). No menu needed.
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
KERNEL_ON = '''# U43: the base's kernel-wait ports from sleeping-dogs-nx and tekken6-nx (read at start)
kernel_handle_lookup_striped = true
kernel_critsec_direct_futex = true
thread_mutant_acquire_fast = true
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))
PLAN = 'U43,U43base,U43old,U43nohelp,U43,U43nohelp,U43old,U43'
PLAN2 = 'U43nohelp,U43base,U43nohelp,U43old,U43nohelp'
BENCH = dict(t4_bench_auto_seconds=45, t4_bench_warmup_s=10, t4_bench_origin_draws=500, t4_bench_play_after_s=120,
             t4_preset_u35='"U43"', t4_bench_plan_u35=f'"{PLAN}"')

VARIANTS = {
    'test1': ('LAUNCH 1: the kernel-wait keys on; 45 s segments after 10 s of warm-up each, from 120 s of gameplay',
              True, dict(BENCH, t4_bench_scene_u35='"U43K"')),
    'test2': ('LAUNCH 2: the kernel-wait keys off (the base\'s defaults), no main-thread help',
              False, dict(BENCH, t4_preset_u35='"U43nohelp"', t4_bench_plan_u35=f'"{PLAN2}"', t4_bench_scene_u35='"U43N"')),
    'flicker': ('FLICKER (optional): Zcull off, U43 only, no bench plan; look at the signs, dumpsters and shadows',
                True, {'t4_preset_u35': '"U43"', 'banjo_deko3d_zcull': 'false'}),
    'play': ('to play: U43nohelp (the dynamic resolution on a 34 ms GPU budget, the console\'s population; U43 adds the '
             'main thread\'s help once launch 1 shows it safe), log_level "warn"',
             True, {'t4_preset_u35': '"U43nohelp"', 'log_level': '"warn"'}),
}


def write(name, why, kernel, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U43-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + (KERNEL_ON if kernel else '') + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, k, e) in VARIANTS.items():
    write(n, why, k, e)
print(sorted(os.listdir(out)))
