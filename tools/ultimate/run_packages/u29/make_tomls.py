"""U29: the run's gta4.toml files (out/u29/variants), from U28's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A): U25audio twice, 45 s each from 150 s after the first frame, no
diagnostic on, the console's auto-sleep off while the plan runs. The NRO (u29o3 = U28's generated code, u29diet = the
register diet) is the only difference between launches; each CSV row names its build. The flicker tomls (optional,
NRO A, one launch each, one key each): banjo_deko3d_copy_run_barriers off (the base's port 250), then
banjo_renut_resolve_skip off (latched at start: U28's U28resolve preset never changed it); one segment for the cost."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u29', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U29: the run's settings. Two NROs read this file: 0.7.0-u29o3 (A) and 0.7.0-u29diet (B). No menu needed.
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
             dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U29"')),
    # Optional flicker launches of NRO A, one key each, both read at start. copy-run barriers first: the base's port
    # 250 turned banjo_deko3d_copy_run_barriers off by default after Blur's console showed ghosting, colour fringes and
    # grain with it on (4 of 4 races) and none off (3 of 3); GTA IV still has it on. Then the resolve skip, which U28's
    # U28resolve preset never changed (latched at start).
    'flicker-copy': ('OPTIONAL, NRO A, one launch: banjo_deko3d_copy_run_barriers off from the start (the base port '
                     '250 default), one segment', dict(PLAN, t4_bench_plan='"U25audio"',
                                                       t4_bench_scene='"U29copy"',
                                                       banjo_deko3d_copy_run_barriers='false')),
    'flicker-resolve': ('OPTIONAL, NRO A, one launch: banjo_renut_resolve_skip off from the start, one segment',
                        dict(PLAN, t4_bench_plan='"U25audio"', t4_bench_scene='"U29resolve"',
                             banjo_renut_resolve_skip='false')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U29{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
