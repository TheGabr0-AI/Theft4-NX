"""U26: the run's gta4.toml and its stage tomls (out/u26/variants), from U25's. Refuses to overwrite.
Stage 1 (waits): the U25 profile plan again with t4_wait_census on all the session (init-only): where main and the
[GTA] RenderThread block, by guest caller chain. Stage 2 (log): the same plan with log_level "warn" (init-only: the
10 s report and the per-draw counts gone), against stage 1's segments (a different session: drift, read with care).
Stage 3 (flicker): A/B 170 (banjo-nx batch #18/#29's texture shortcuts) switched off and on every 30 s in the street."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u26', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U26: the run's settings. Check in hbmenu that the NRO's version is 0.7.0-u26. No menu needed.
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

PLAN = 'U25audio,Profile,U25audio,Profile'
BENCH = {'switch_profile_stacks': 'false', 'switch_profile_stacks_ms': 2, 't4_preset': '"U25audio"',
         't4_bench_plan': f'"{PLAN}"', 't4_bench_auto_after_s': 180, 't4_bench_auto_seconds': 45, 't4_bench_warmup_s': 5}
VARIANTS = {
    # to play: warnings and errors only (U26 item 4): no 10 s report, no per-draw counts, warnings in the 1 s batch
    '': ('to play: the U25 defaults, log_level "warn" (warnings and errors kept)',
         {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
    '1-waits': ('STAGE 1, where the threads wait: U25audio / Profile twice (45 s each) from 180 s; the wait census on',
                dict(BENCH, gta4_anx_census='true', t4_wait_census='true', renut_gpu_profile=10.0,
                     t4_bench_scene='"U26-waits"')),
    '2-warn': ('STAGE 2, the log at "warn": the same plan as stage 1, no 10 s report (the benchmark CSV stays)',
               dict(BENCH, log_level='"warn"', t4_bench_scene='"U26-warn"')),
    '3-flicker': ('STAGE 3, flicker: A/B 170 (the texture-slot shortcuts of the base\'s batches #18/#29) off for 30 s, '
                  'on for 30 s, from the start; [renut A/B] lines in the 10 s report',
                  {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'banjo_renut_ab_target': 170,
                   'banjo_renut_ab_s': 30}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U26{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
