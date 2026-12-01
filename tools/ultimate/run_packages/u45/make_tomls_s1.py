"""U45 session 1: the gta4.toml files (out/u45/variants-s1). Refuses to overwrite.
training (PGO_TRAINING): the U45 training NRO (instrumented, no LTO) at U44 (the preset the final NRO plays at) with the
mixer at the base's core (the instrumented mixer filled core 3 in U37's training), the dynamic resolution on (its code
counted too), no benchmark. Its pgo/ folder next to the NRO is the profile. The stall watchdog writes its dumps as
always (banjo_profiler.log): U45's freeze fix and the lock owner are read there.
play (GIOCARE): the U44 NRO already on the card at U44, log_level "warn"."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u45', 'variants-s1')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U45 session 1: no menu needed.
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
    'training': ('PGO_TRAINING: the U45 training NRO at U44 (the mixer at the base\'s core), no benchmark',
                 {'t4_preset_u35': '"U44"', 't4_core_mixer': '0', 'switch_profile_stacks': 'false',
                  'log_level': '"warn"'}),
    'play': ('GIOCARE: the U44 NRO at U44, log_level "warn"',
             {'t4_preset_u35': '"U44"', 'switch_profile_stacks': 'false', 'log_level': '"warn"'}),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U45-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
