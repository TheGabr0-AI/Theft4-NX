"""U44 session 1: the gta4.toml files (out/u44/variants). Refuses to overwrite.
profile (PROFILO): the U43 NRO already on the card (0.7.0-u43) at U43nohelp with the stack sampler on for the whole
launch: which functions the render thread (and the game's threads) spend their time in, on the synced code. No bench
plan; the 10 s report and the sampler's lines are what is read.
training (PGO_TRAINING): the U44 training NRO (instrumented, no LTO) at U43base: 720 lines and the mixer off core 3 (the
instrumented mixer filled core 3 in U37's training: audio 81-85 %), the population at 1, no benchmark. Its pgo/ folder
next to the NRO is the profile (tools/ultimate/run_packages/u44/LEGGIMI: copy it back)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u44', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U44 session 1: no menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
masseffect_io_ranges_mb = 192
banjo_renut_dynamic_resolution = true
banjo_renut_dynamic_handheld_low = 540
banjo_renut_dynamic_handheld_high = 720
t4_preset = "U25audio"
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

VARIANTS = {
    'profile': ('PROFILO: the U43 NRO at U43nohelp with the stack sampler on (the render thread\'s functions)',
                {'t4_preset_u35': '"U43nohelp"', 'switch_profile_stacks': 'true'}),
    'training': ('PGO_TRAINING: the U44 training NRO at U43base (720 lines, the mixer off core 3), no benchmark',
                 {'t4_preset_u35': '"U43base"', 'switch_profile_stacks': 'false', 'log_level': '"warn"'}),
    'play': ('GIOCARE: the U43 NRO at U43nohelp (its best on the console), log_level "warn"',
             {'t4_preset_u35': '"U43nohelp"', 'switch_profile_stacks': 'false', 'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U44-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
