"""U21: the run's gta4.toml and its variants (out/u21/variants). Presets by NAME (t4_preset), the plan (t4_bench_plan)
and the menu check (t4_menu_open_after_s): the keys ultimate/app/src/cpu/t4_bench.cpp reads; the presets' values are
gta4_debug_options.cpp's table (the menu applies the same ones). Refuses to overwrite."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u21', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U21: the run's settings (U20's: U19-A's keys, no periodic captures, no 1 ms stack sampling; the 10 s
# profile report and the benchmark's per-thread CPU stay). The game menu opens with L+R+Up (tabs Options / Bench /
# Threads, + closes it) and writes its keys at the end of this file when it closes.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
switch_profile_stacks = false
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
banjo_renut_dynamic_resolution = false
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

VARIANTS = {
    '': ('', {}),
    'plan': ('the benchmark without the menu: 120 s after the first frame, Baseline / CPU / CPU+audio twice, 5 s of '
             'warm-up and 30 s each (about 5.5 min in all); stand still in the street meanwhile', {
        't4_bench_plan': '"Baseline,CPU,CPUaudio,Baseline,CPU,CPUaudio"', 't4_bench_auto_after_s': 120,
        't4_bench_auto_seconds': 30, 't4_bench_warmup_s': 5}),
    'menucheck': ('the menu opens BY ITSELF 60 s after the first frame (no buttons): only if L+R+Up does not open it',
                  {'t4_menu_open_after_s': 60}),
    'CPU': ('preset CPU without the menu', {'t4_preset': '"CPU"'}),
    'CPUaudio': ('preset CPU+audio without the menu', {'t4_preset': '"CPUaudio"'}),
    'Full': ('preset Full without the menu (the barrier census is read at start: it is here too)',
             {'t4_preset': '"Full"', 'sasrt_deko3d_diag_barriers': 'true'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    head = f'# {name}: {why}\n' if name else ''
    with open(os.path.join(out, f'gta4-U21{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + head + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
