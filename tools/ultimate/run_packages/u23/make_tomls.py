"""U23: the run's gta4.toml and its stage tomls (out/u23/variants). Presets by NAME (t4_preset, t4_bench_plan:
gta4_debug_options.cpp's table, U23: FPCRaudio, FPCRall, U22audio), each stage's segments named (t4_bench_scene) so
the next launch keeps them. Refuses to overwrite."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u23', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U23: the run's settings (the 10 s profile report, the benchmark's per-thread CPU and the audio natives'
# census stay on). Check in hbmenu that the NRO's version is 0.7.0-u23. No menu needed: everything is automatic.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
banjo_renut_dynamic_resolution = false
gta4_anx_census = true
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

PLAN = 'CPUaudio,FPCRaudio,FPCRall,U22audio,CPUaudio,FPCRaudio,FPCRall,U22audio'
VARIANTS = {
    '': ('to play: the CPU+audio layout, every audio native (U22\'s and U23\'s voice filter), the flush mode exact',
         {'switch_profile_stacks': 'false', 't4_preset': '"CPUaudio"'}),
    '1-street': ('STAGE 1, the A/B: 180 s after the first frame, CPUaudio / FPCRaudio / FPCRall / U22audio twice (5 s of '
                 'warm-up and 30 s each, ~4 min 40 s); stand still in the street from minute 3 to minute 8',
                 {'switch_profile_stacks': 'false', 't4_preset': '"CPUaudio"', 't4_bench_scene': '"U23-street"',
                  't4_bench_plan': f'"{PLAN}"', 't4_bench_auto_after_s': 180, 't4_bench_auto_seconds': 30,
                  't4_bench_warmup_s': 5}),
    '2-glitch': ('STAGE 2, the glitch hunt: two frames of draws logged 150 s after the first draw and again every 10 s '
                 '(12 times, to minute 4 and a half); stand still where a light, a lamp\'s halo or a window flickers',
                 {'switch_profile_stacks': 'false', 't4_preset': '"CPUaudio"', 'banjo_renut_diag_draw_log_s': 150,
                  'gta4_drawlog_every_s': 10, 'gta4_drawlog_max': 12}),
    '3-profile': ('STAGE 3, where the CPU goes: the stack sampler on (it pauses each thread for a moment: the fps are '
                  'lower, not a measurement) and one 60 s segment 180 s after the first frame; stand still in the street',
                  {'switch_profile_stacks': 'true', 't4_preset': '"CPUaudio"', 't4_bench_scene': '"U23-profile"',
                   't4_bench_auto_after_s': 180, 't4_bench_auto_seconds': 60}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    head = f'# {name or "default"}: {why}\n'
    with open(os.path.join(out, f'gta4-U23{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + head + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
