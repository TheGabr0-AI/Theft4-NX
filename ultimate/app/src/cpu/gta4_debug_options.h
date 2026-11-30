// Theft4-NX (2026-11-19, U20, docs/switch-port/21-u20-cpu-layout.md): the debug menu's options, one table: each a
// key the code really reads, its category, its choices, its default (the NRO's own: the code's or
// gta4_switch_defaults.toml's), whether the running game takes it at once or at the next start, and its value in each
// preset. game_menu.cpp draws it (the Debug tab); t4_bench.cpp writes it into every segment.
#pragma once

#include <string>
#include <vector>

namespace theft4::debug {

// U22: AudioNX = the inexact audio natives on (gta4_audio_nx.h), every other key at its default; CPUaudio+NX = the
// CPU+audio layout and the AudioNX keys together (made from those two in Make()).
// U23: the natives are the NRO's default (AudioNX = Baseline now); FPCRaudio / FPCRall = CPU+audio with
// gta4_fpcr_one_mode 2 / 3 (cpu/gta4_fpcr.cpp).
// U22audio = CPU+audio with the voice filter native off (U22's natives only).
// U24: VoiceFast = CPU+audio with the voice filter's shorter chain (gta4_anx_voice_fast); Profile = CPU+audio with the
// stack sampler on (switch_profile_stacks, live since U24): its cost against CPU+audio in the same session.
enum Preset {
  kBaseline = 0, kCpu, kCpuAudio, kGpu, kFull, kAudioNx, kCpuAudioNx, kFpcrAudio, kFpcrAll, kU22Audio, kVoiceFast,
  kProfile, kU24Base, kU25Audio, kU25Cpu, kU25All, kU27Jobs, kU27Anim, kU28Resolve, kU33Mix3, kU33Mix3p,
  kU34MixR, kU34Fpcr3, kU34Cap10, kU35Base, kU35Safe, kU35Aggr, kU35NoHand, kU36Base, kU36, kU36Smaa,
  kU37Base, kU37Fast, kU37Risk, kU37Smaa, kU38Base, kU38Fast, kU38Risk, kU38Stream,
  kU39Base, kU39Fast, kU39Aggressive, kU39Jobs, kU39Hr, kU39Prof, kU40Base, kU40Fast, kU40Aggressive, kU40Prof,
  kU41Base, kU41Fast, kU41Aggressive, kU41Prof, kU42Base, kU42Fast, kU42Aggressive, kU43Base, kU43, kU43Old, kU43NoHelp, kU44Ref, kU44, kU44Prof,
  kPresetCount
};
// U44 (docs/switch-port/22 section 30): U44ref = U42aggressive as it was (the reference inside a launch); U44 = U43nohelp,
// the best of U43's console run (the precise vertex-texture barrier, a cleared target's resolve as a clear; the main
// thread's help left out: no gain in U43); U44prof = U44 with the stack sampler (the render thread's functions).
// U43 (docs/switch-port/22 section 29): the base synced to port 460. U43base = U42base (720 lines) with the
// vertex-texture barrier as before (t4_vs_barrier_precise false): the reference; U43 = U42aggressive + the
// vertex-texture barrier only for a written image (t4_vs_barrier_precise) + a resolve of a cleared target as a clear
// (ssasr_resolve_cleared_as_clear, exact) + the main thread running the rest of the physics job it waits for
// (t4_main_helps_jobs); U43old = U43 with the barrier as before; U43nohelp = U43 without the main thread's help.
// Population 1 in all three.
// U42 (docs/switch-port/22 section 28): the population at the console's density in all three (t4_density_* 1).
// U42base = U41base (720 lines); U42fast = U41fast (the dynamic resolution at 540, U39fast's layout, the mixer at 0x2A);
// U42aggressive = U42fast on a 34 ms budget + the frame's critical path first (U41's wait census: the main thread
// waits ~24 % of its time for the task workers' jobs and ~13 % for the animation workers, while GTA IV's render thread
// waits ~30 % for the main thread's kick): the main thread at 0x39, the task and animation workers at 0x3A, the render
// thread back to 0x3B, below them.
// U41 (docs/switch-port/22 section 27): U41base = U40base (720 lines, the reference); U41fast = U40fast, what U40's run
// confirmed (the dynamic resolution at 540 on a 40 ms budget, U39fast's layout, the mixer at 0x2A); U41aggressive =
// U41fast on a 34 ms budget + GTA IV's population at half its density (t4_density_*: traffic, parked cars, ambient and
// scenario pedestrians), without U40aggressive's kick submits and flicker barrier (U40: no gain, +2.4 ms of GPU, the
// flicker still there); U41prof = U41aggressive + the GPU profile + the stack sampler (the plan's last, not compared).
// U40 (docs/switch-port/22 section 26): U40base = U25audio at 720 lines (the reference; with the test toml's dynamic
// resolution held at its top: t4_drs_budget_ms 999); U40fast = U39fast (U38risk's layout: U39's console run put fast,
// jobs, hr and aggressive within 0.6 % of each other) + the dynamic resolution 540-720 on a 40 ms GPU budget (the render
// thread's busy time as its CPU side, not the game thread's waits); U40aggressive = U40fast on a 34 ms budget (U39fast's
// thread layout: U39aggressive's 0x3A render thread and workers gave -0.6 % and a worse p95) + the kick submits +
// t4_vs_tex_barrier_depth_draws (the street lights'
// flicker candidate); U40fast and U40aggressive also put the mixer at 0x2A (t4_prio_mixer); U40prof = U40aggressive + the GPU's time by kind of work
// (renut_gpu_profile) + the stack sampler: the plan's last segment, not compared.
// U39 (docs/switch-port/22 section 25): U39base = U25audio (the reference); U39fast = U38risk (U38's console run: -7.3 %
// against U38base; the XMA decoder on core 3 alone -5.2 %); U39jobs = U39fast + the task and animation workers at the
// main thread's 0x3A (U27 rejected it on saturated cores; U38risk leaves cores 0-2 at 81-88 %); U39hr = U39fast + Renut's
// render thread as a game thread (0x3A, cores 0-2, instead of 0x2C on core 1); U39aggressive = both; U39prof =
// U39aggressive + the stack sampler (the functions' CPU time, not the PGO arcs; the segment's own fps are not compared).
// U38 (docs/switch-port/22 section 24): U38base = U25audio (the in-launch reference, no streaming change); U38stream =
// U38base + the streaming items (t4_prio_streamer 0x2E: above core 3's other game threads; rex_io_window_lazy: read-ahead
// windows taken on sequential reads, filled through the range cache); U38fast = U34mixR's layout + the colour hand-over
// off + the streaming items; U38risk = U38fast + the XMA decoder on core 3 (off cores 0-2, where its 0x2B preempts the
// main thread).
// U37 (docs/switch-port/22 section 23): U37base = U25audio (the U34 PGO NRO's settings, the in-launch reference);
// U37fast = U34mixR's thread layout (better in five of five launches U34-U36); U37risk = U37fast + t4_gpu_binning
// (Maxwell's tiled cache) + t4_gpu_lazy_depth + t4_color_handover_off; U37smaa = U37fast + SMAA. Port 260's render-thread
// items are compiled in and on in every preset of the U37 NRO.
// U36 (docs/switch-port/22 section 22): U36base = U25audio (the U34 PGO NRO's behaviour, the in-launch reference);
// U36 = U34mixR's thread layout (better p95/p99 in all four U34-U35 launches) + t4_color_handover_off (U35 EXTRA: GPU
// -1.3 ms) + ssasr_resolve_cleared_as_clear (base port 378, exact); U36smaa = U36 + SMAA after GTA IV's composite.
// U35 (docs/switch-port/22 section 21): U35base = U25audio (the U34 PGO NRO's behaviour, the in-launch reference);
// U35safe = U34mixR's thread layout (U34 CPU: -6.5 % ms/frame, audio 99.99 %) and t4_restore_clear_skip (exact);
// U35aggr = U35safe and t4_restore_elide (the depth-words copy's restore without its depth pass, an experiment);
// U35nohand = U35safe and t4_color_handover_off (every colour hand-over was drawn after all in U34's street).
// U34 (docs/switch-port/22 section 19): U34mixR = U25audio with the mixer on core 3 alone AND the RAGE audio engine
// on cores 0-2 (U33 MIX: with the mixer alone on core 3 RAGE Audio, which prefers core 3, lost 6 points of a core and
// the audio 0.4 %); U34fpcr3 = U25audio with gta4_fpcr_one_mode 3 (no msr fpcr in any game thread: 2.2 % of all the
// U33 PROFILE samples sit on one); U34cap10 = U25audio with a 10 fps frame cap set while the game runs
// (t4_bench_frame_cap): the flicker test, frame time apart from CPU contention (the PGO run had both).
// U33: U33mix3 = U25audio with the mixer on core 3 alone (t4_core_mixer 2); U33mix3p = U25audio with the mixer
// preferring core 3, free to run on cores 0-2 when core 3 is taken (t4_core_mixer 3). One variable against U25audio.
// U28: U28resolve = U25audio with banjo_renut_resolve_skip off (the flicker candidate of doc 22 section 12.6, alone).
// U29: that key is latched at start, so in a bench plan U28resolve ran as U25audio (U28's console run); it is tested
// from the toml instead (doc 22 section 14), and ApplyPresetLive now warns about a restart key it cannot set.
// U27: U27jobs = U25audio (the U26 NRO's defaults) with the task and animation workers at the main thread's 0x3A
// (t4_prio_task_workers, t4_prio_anim_workers); U27anim = U25audio with the animation workers alone at 0x3A.
// U25: U24base = CPU+audio as U24 shipped (FPCR mode off, the exact voice chain); U25audio = the NRO's defaults (FPCR
// mode in the audio threads, the fast voice chain); U25cpu = the FPCR mode in every game thread; U25all = both
// (gta4_debug_options.cpp's kU25).
const char* PresetName(int preset);

struct Choice {
  const char* label;
  const char* raw;   // as the key takes it (SetFlagByName) and as gta4.toml writes it (strings are quoted there)
};

struct Option {
  const char* key;       // empty: a category's header row
  const char* category;
  const char* label;
  std::vector<Choice> choices;
  int default_choice;
  bool restart;          // read at start: written for the next start
  const char* help;
  const char* preset[kPresetCount];  // the raw value in each preset (nullptr: the default)
};

const std::vector<Option>& Options();

// Every option with the value the running game holds ("t4_core_streamer=2 gta4_hand_biquad=true* ..."; * = read at
// start), for the benchmark's segments.
std::string DescribeOptions();

// theft4-nx (U21): a preset's LIVE keys (-1: their defaults) set in the running game and the thread layout applied,
// without the menu (t4_preset, t4_bench_plan). Restart (*) keys are left alone: they are the toml's. Returns the keys
// set.
int ApplyPresetLive(int preset);

}  // namespace theft4::debug
