"""U34: the run's gta4.toml files (out/u34/variants), from U33's. Refuses to overwrite.
The test (one toml for both NROs, launched A, B, A, B): U25audio twice, 45 s each from 150 s after the first frame, no
diagnostic on. A is U33 (0.7.0-u33: the same code with LTO and no profile, the file of the U33 session), B is U34
(0.7.0-u34pgo: U33's code with LTO and the console's PGO profile, plus the U34 presets). Launches of NRO B with their own
toml, compared inside the launch (A B C A: the launch's drift cancels):
  cpu:     U25audio, U34mixR (mixer on core 3 alone, RAGE Audio on cores 0-2), U34fpcr3 (FPCR one mode in every game
           thread), U25audio;
  flicker: U25audio, U34cap10 (a 10 fps cap set while the game runs), U25audio, U34cap10: the frame time alone, in the
           same street and the same minutes of the game's clock (the U33 PGO session was slower AND elsewhere AND later).
NRO P (0.7.0-u33pgo, U33's instrumented build, still on the card) with the flickerp toml: the same street, standing, the
U33 PGO build's code layout and speed in the reference scene."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u34', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U34: the run's settings. Two NROs read the test's file: 0.7.0-u33 (A, the reference) and 0.7.0-u34pgo (B). No menu needed.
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
    '': ('to play: the defaults, log_level "warn"',
         {'switch_profile_stacks': 'false', 't4_preset': '"U25audio"', 'log_level': '"warn"'}),
    'test': ('THE TEST, each launch: U25audio twice, 45 s each from 150 s; no diagnostic on',
             dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U34"')),
    'cpu': ('NRO B, one launch: the mixer on core 3 with RAGE Audio on cores 0-2, then the FPCR one mode everywhere '
            '(A B C A, 45 s each from 150 s)',
            dict(PLAN, t4_bench_plan='"U25audio,U34mixR,U34fpcr3,U25audio"', t4_bench_scene='"U34cpu"')),
    'flicker': ('NRO B, one launch: 10 fps cap on and off in the same street (A B A B, 45 s each from 150 s); look at '
                'the shadows, the signs, the street lights',
                dict(PLAN, t4_bench_plan='"U25audio,U34cap10,U25audio,U34cap10"', t4_bench_scene='"U34flicker"')),
    'flickerp': ('NRO P (U33 instrumented) only, one launch: the same street standing, as the test; look at the '
                 'flicker',
                 dict(PLAN, t4_bench_plan='"U25audio,U25audio"', t4_bench_scene='"U34flickerP"')),
}


def write(name, why, extra):
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U34{"-" + name if name else ""}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name or "default"}: {why}\n' + keys + CONTROLS)


for n, (why, e) in VARIANTS.items():
    write(n, why, e)
print(sorted(os.listdir(out)))
