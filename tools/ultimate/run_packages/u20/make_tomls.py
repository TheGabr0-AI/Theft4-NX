"""U20: the run's gta4.toml and the presets' fallback tomls (out/u20/variants). The preset values mirror
ultimate/app/src/cpu/gta4_debug_options.cpp's table (the menu applies the same ones); a fallback is only for a console
where the menu does not open. Refuses to overwrite."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u20', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U20: the run's settings (U19-A's, without the periodic captures and the 1 ms stack sampling, which cost
# render-thread and game-thread time; the 10 s profile report and the benchmark's per-thread CPU stay). The debug menu
# (A+B+X+Y+L+R, tabs Debug / Bench / Threads) writes its keys at the end of this file when it closes.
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

CPU = {'t4_prio_main': 58, 't4_prio_render': 58, 't4_core_streamer': 2, 't4_core_diskcache': 2,
       't4_core_path_server': 2, 't4_core_guest_misc': 3, 't4_core_log_writer': 2, 't4_core_task_workers': 4,
       't4_core_anim_workers': 4, 't4_core_uam': 2, 't4_core_renut_bg': 2}
AUDIO = {'t4_core_rage_audio': 3, 't4_core_audio_update': 3}
presets = {'CPU': CPU, 'CPUaudio': {**CPU, **AUDIO}, 'Full': {**CPU, **AUDIO, 'sasrt_deko3d_diag_barriers': 'true'}}


def write(name, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    head = f'# preset {name} (fallback: the same keys as the menu\'s preset)\n' if extra else ''
    with open(os.path.join(out, f'gta4-U20{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + head + keys + CONTROLS)


write('', {})
for n, e in presets.items():
    write(n, e)
print(sorted(os.listdir(out)))
