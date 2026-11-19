"""U22: the run's gta4.toml and its variants (out/u22/variants). Presets by NAME (t4_preset, gta4_debug_options.cpp's
table: Baseline, CPU, CPUaudio, GPU, Full, AudioNX, CPUaudio+NX), the benchmark plan (t4_bench_plan), the audio census
and the glitch hunt's draw log. Refuses to overwrite."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u22', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U22: the run's settings (U21's keys; the 10 s profile report, the benchmark's per-thread CPU and the
# inexact audio natives' census stay on). The game menu opens with L+R+Up (tabs Options / Bench / Threads; + closes
# it) and writes its keys at the end of this file when it closes. Check in hbmenu that the NRO's version is 0.7.0-u22.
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
gta4_anx_census = true
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

VARIANTS = {
    '': ('the default: the CPU+audio thread layout (U20: 11.0 fps in the street against 9.2-10.2 with the base layout, '
         'audio reported good), the inexact audio natives OFF', {'t4_preset': '"CPUaudio"'}),
    'plan': ('the A/B without the menu: 90 s after the first frame, Baseline / AudioNX / CPUaudio / CPUaudio+NX twice '
             '(5 s of warm-up and 30 s each, about 5 min in all); stand still in the street meanwhile', {
        't4_bench_plan': '"Baseline,AudioNX,CPUaudio,CPUaudio+NX,Baseline,AudioNX,CPUaudio,CPUaudio+NX"',
        't4_bench_auto_after_s': 90, 't4_bench_auto_seconds': 30, 't4_bench_warmup_s': 5}),
    'NX': ('the CPU+audio layout AND the inexact audio natives (preset CPUaudio+NX): the one to play and listen to',
           {'t4_preset': '"CPUaudio+NX"'}),
    'AudioNX': ('the inexact audio natives alone (the base thread layout)', {'t4_preset': '"AudioNX"'}),
    'stereo': ('the CPU+audio layout and the natives, with the game told the speakers are stereo (it mixes for two '
               'speakers itself instead of 5.1 folded by the port); the channel census on. Listen for missing voices',
               {'t4_preset': '"CPUaudio+NX"', 'audio_speaker_config': 1, 'audio_channel_census': 'true'}),
    'drawlog': ('the glitch hunt: two frames of draws logged 60 s after the first draw and again every 10 s (12 times); '
                'stand still where a light or a window flickers. Slower (the draw path with its log)',
                {'t4_preset': '"CPUaudio"', 'banjo_renut_diag_draw_log_s': 60, 'gta4_drawlog_every_s': 10,
                 'gta4_drawlog_max': 12}),
    'menucheck': ('the menu opens BY ITSELF 60 s after the first frame (no buttons): only if L+R+Up does not open it',
                  {'t4_preset': '"CPUaudio"', 't4_menu_open_after_s': 60}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    head = f'# {name or "default"}: {why}\n'
    with open(os.path.join(out, f'gta4-U22{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + head + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
