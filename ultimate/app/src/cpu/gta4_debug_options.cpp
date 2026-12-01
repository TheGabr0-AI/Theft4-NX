// Theft4-NX (2026-11-19, U20): the debug menu's options (gta4_debug_options.h).
//
// Only keys whose value changes what the code does. Live ("at once") only where the code reads the key at each use:
// the thread layout (t4_core_*, t4_prio_*: gta4_threads.cpp applies them to the running threads when the menu changes
// one), switch_yield_backoff (threading_posix.cpp, every backoff) and the benchmark's sampler. Every other key here is
// latched at start (a static, Renut's LatchTuning, plume's options, the hand natives' state byte) and is marked * by
// the menu: written to gta4.toml, taken at the next start. Defaults are the NRO's: the code's, or
// gta4_switch_defaults.toml's where it sets the key.
#include "gta4_debug_options.h"

#include <string_view>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "gta4_threads.h"

namespace theft4::debug {

const char* PresetName(int preset) {
  static const char* const kNames[] = {"Baseline", "CPU",         "CPU+audio", "GPU",    "Full",
                                       "AudioNX",  "CPUaudio+NX", "FPCRaudio", "FPCRall", "U22audio",
                                       "VoiceFast", "Profile", "U24base", "U25audio", "U25cpu", "U25all",
                                       "U27jobs",   "U27anim", "U28resolve", "U33mix3", "U33mix3p",
                                       "U34mixR",   "U34fpcr3", "U34cap10", "U35base", "U35safe", "U35aggr",
                                       "U35nohand", "U36base", "U36", "U36smaa", "U37base", "U37fast", "U37risk", "U37smaa",
                                       "U38base", "U38fast", "U38risk", "U38stream",
                                       "U39base", "U39fast", "U39aggressive", "U39jobs", "U39hr", "U39prof",
                                       "U40base", "U40fast", "U40aggressive", "U40prof",
                                       "U41base", "U41fast", "U41aggressive", "U41prof",
                                       "U42base", "U42fast", "U42aggressive", "U43base", "U43", "U43old", "U43nohelp", "U44ref", "U44", "U44prof"};
  return preset >= 0 && preset < kPresetCount ? kNames[preset] : "?";
}

namespace {

std::vector<Choice> CoreChoices() {
  return {{"base (0-2)", "0"}, {"cores 0-2", "1"}, {"core 3 only", "2"}, {"0-3, prefer 3", "3"}, {"cores 0-3", "4"}};
}
std::vector<Choice> PrioChoices() { return {{"base 0x3B", "-1"}, {"0x3A", "58"}, {"0x39", "57"}, {"0x38", "56"}}; }
std::vector<Choice> OnOff() { return {{"On", "true"}, {"Off", "false"}}; }
std::vector<Choice> OffOn() { return {{"Off", "false"}, {"On", "true"}}; }

Option Header(const char* category) { return Option{"", category, category, {}, 0, false, "", {}}; }

std::vector<Option> Make() {
  // Presets: Baseline = every default (the U19 NRO's behaviour). CPU = the light threads off cores 0-2 (streaming,
  // disk cache, path finding, the misc threads, the shader compiler and Renut's background work to core 3; the job
  // and animation workers allowed on core 3 too) and the frame's chain (main, RenderThread) above the other game
  // threads. CPU+audio = CPU and the RAGE audio engine and audio update preferring core 3 (the mixer stays on 0-2: U17
  // C1/C2). GPU = the barrier census (a diagnostic for the next GPU work; GPU time is measured the same in every
  // preset). Full = CPU+audio and GPU.
  // preset order:                Baseline  CPU      CPU+audio GPU      Full
  std::vector<Option> o;
  o.push_back(Header("CPU and scheduling"));
  o.push_back({"t4_prio_main", "CPU and scheduling", "Main thread priority", PrioChoices(), 0, false,
               "GTA IV's main thread (the update). Base: 0x3B, time-sliced with every game thread; 0x3A runs it first.",
               {nullptr, "58", "58", nullptr, "58"}});
  o.push_back({"t4_prio_render", "CPU and scheduling", "RenderThread priority", PrioChoices(), 0, false,
               "[GTA] RenderThread (builds the frame's draws). Base: 0x3B; 0x3A runs it before the other game threads.",
               {nullptr, "58", "58", nullptr, "58"}});
  // U27: the workers the main thread joins each frame; only the U27 presets set them (below).
  o.push_back({"t4_prio_task_workers", "CPU and scheduling", "Job workers priority", PrioChoices(), 0, false,
               "sysTaskManager workers (jobs the main thread waits for). Base: 0x3B, rotated every 10 ms with the "
               "other game threads; 0x3A: the main thread's, run as soon as woken.",
               {}});
  o.push_back({"t4_prio_anim_workers", "CPU and scheduling", "Animation workers priority", PrioChoices(), 0, false,
               "crmtScheduler workers (the main thread waits ~10 ms a frame for them in U26). Base: 0x3B; 0x3A: the "
               "main thread's.",
               {}});
  // U38: live (gta4_threads.cpp); only the U38 streaming presets set it (below).
  o.push_back({"t4_prio_streamer", "CPU and scheduling", "Streamer priority", {{"base 0x3B", "-1"}, {"0x2E", "46"}}, 0,
               false,
               "[RAGE] pgStreamer::Worker (reads and LZX decompression). On core 3 the game threads at 0x3B are not "
               "time-sliced: the streamer waits behind any of them. 0x2E: right below the mixer, above them.",
               {}});
  // U39: live (gta4_threads.cpp); only the U39hr / U39aggressive presets set them (below).
  o.push_back({"t4_prio_host_render", "CPU and scheduling", "Renut render thread priority",
               {{"base 0x2C", "-1"}, {"0x3A", "58"}}, 0, false,
               "Renut's render thread. Base: 0x2C, above every game thread (it preempts the main thread on core 1); "
               "0x3A: the main thread's.",
               {}});
  o.push_back({"t4_core_host_render", "CPU and scheduling", "Renut render thread cores", CoreChoices(), 0, false,
               "Renut's render thread: base core 1 only; cores 0-2 let the kernel place it.", {}});
  // U40: live (gta4_threads.cpp); only U40fast / U40aggressive set it (below).
  o.push_back({"t4_prio_mixer", "CPU and scheduling", "Mixer priority", {{"base 0x2D", "-1"}, {"0x2A", "42"}}, 0, false,
               "The XAudio mixer thread. 0x2A: above the XMA decoder (0x2B) and Renut's ring cleaner (0x2D), which share "
               "core 3 with it when the mixer is there.",
               {}});
  o.push_back({"switch_yield_backoff", "CPU and scheduling", "Spin-wait backoff", OnOff(), 0, false,
               "Guest spin waits sleep 100 us after 16 quick yields, giving the core to the thread they wait for.",
               {}});
  o.push_back({"gta4_xaudio_thread_priority", "CPU and scheduling", "XAudio threads priority",
               {{"0x2D", "45"}, {"game's 0x3B", "-1"}}, 0, true,
               "The XAudio mixer and its helpers above the game threads (U11). 0x3B: the audio starves (U10).", {}});
  o.push_back(Header("Thread affinity"));
  o.push_back({"t4_core_streamer", "Thread affinity", "Streamer (LZX)", CoreChoices(), 0, false,
               "[RAGE] pgStreamer::Worker: resource reads and LZX decompression, ~12 % of a core in the street.",
               {nullptr, "2", "2", nullptr, "2"}});
  o.push_back({"t4_core_diskcache", "Thread affinity", "Disk cache", CoreChoices(), 0, false,
               "[RAGE] DiskCache: copies streamed files to the cache.", {nullptr, "2", "2", nullptr, "2"}});
  o.push_back({"t4_core_path_server", "Thread affinity", "Path server", CoreChoices(), 0, false,
               "PathServerThread: path finding for the peds and cars, answered asynchronously.",
               {nullptr, "2", "2", nullptr, "2"}});
  o.push_back({"t4_core_guest_misc", "Thread affinity", "Other game threads", CoreChoices(), 0, false,
               "Network, telemetry, content enumeration, probes and XAPI helpers (little CPU).",
               {nullptr, "3", "3", nullptr, "3"}});
  o.push_back({"t4_core_particles", "Thread affinity", "Particles (RMPTFX)", CoreChoices(), 0, false,
               "RMPTFX Update: the particle systems' update.", {}});
  o.push_back({"t4_core_rage_audio", "Thread affinity", "RAGE audio engine", CoreChoices(), 0, false,
               "[RAGE Audio] - Engine Thread, ~27 % of a core: it feeds the mixer. Listen for gaps when moved.",
               {nullptr, nullptr, "3", nullptr, "3"}});
  o.push_back({"t4_core_audio_update", "Thread affinity", "GTA audio update", CoreChoices(), 0, false,
               "GTA Audio Update: the game's sound logic.", {nullptr, nullptr, "3", nullptr, "3"}});
  o.push_back({"t4_core_xma_decoder", "Thread affinity", "XMA decoder", CoreChoices(), 0, false,
               "The XMA decoder (0x2B, above the system's low threads: on core 3 it can slow the SD reads, U17 C2).",
               {}});
  o.push_back({"t4_core_log_writer", "Thread affinity", "Log writer", CoreChoices(), 0, false,
               "The log's writer thread (SD writes).", {nullptr, "2", "2", nullptr, "2"}});
  // U33: live; only the U33mix presets set it (below).
  o.push_back({"t4_core_mixer", "Thread affinity", "XAudio mixer", CoreChoices(), 0, false,
               "The mixer (0x2D, ~50 % of a core since U25). Core 3 frees cores 0-2 of their highest-priority game "
               "thread (U17-C2: +53 % fps when it cost ~1 core, audio lost). Listen for gaps; audio_pct says it.",
               {}});
  o.push_back(Header("Job system"));
  o.push_back({"t4_core_task_workers", "Job system", "Task workers", CoreChoices(), 0, false,
               "sysTaskManager's workers (3 x ~11 %): the jobs the main thread waits for. 0-3 lets them use core 3.",
               {nullptr, "4", "4", nullptr, "4"}});
  o.push_back({"t4_core_anim_workers", "Job system", "Animation workers", CoreChoices(), 0, false,
               "[RAGE] crmtScheduler: the animation jobs.", {nullptr, "4", "4", nullptr, "4"}});
  // U23: live, by thread class (cpu/gta4_fpcr.cpp); FPCRaudio (7) and FPCRall (8) set it. U25: "Audio threads" is the
  // default (gta4_switch_defaults.toml; U24 console, the street, two pairs: mixer 3.07/3.08 -> 2.97/2.92 ms a block,
  // audio 100 %); U24base (12) turns it off.
  o.push_back({"gta4_fpcr_one_mode", "CPU and scheduling", "FPCR one mode (no flush switches)",
               {{"Off", "0"}, {"Mixer", "1"}, {"Audio threads", "2"}, {"Every game thread", "3"}}, 2, false,
               "The flush-to-zero mode kept on in these threads: no msr fpcr at each VMX/FPU switch (~40 ns each). "
               "Scalar denormals become zero.",
               {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "2", "3"}});
  o.push_back({"gta4_job_poll_yield", "Job system", "Idle workers yield", OnOff(), 0, true,
               "GTA IV's job workers give up the core when they find no job (U8: ~1.1 core freed).", {}});
  o.push_back(Header("Rendering and deko3d"));
  o.push_back({"banjo_deko3d_vertex_texture_barrier", "Rendering and deko3d", "Vertex texture barrier", OnOff(), 0,
               true, "A draw whose vertex shader samples a texture waits for the GPU's earlier writes (port 161).", {}});
  o.push_back({"gta4_renut_clamp_7e3_skip_additive", "Rendering and deko3d", "7e3 clamp off for additive", OnOff(),
               0, true, "The 7e3 clamp kept off ONE/ONE lights only (U19: windows right, no lamp disc).", {}});
  o.push_back({"banjo_renut_resolve_skip", "Rendering and deko3d", "Skip unchanged resolves", OnOff(), 0, true,
               "An EDRAM resolve whose source has not changed since the last one is not done again.", {}});
  o.push_back({"banjo_async_present", "Rendering and deko3d", "Asynchronous present", OnOff(), 0, true,
               "The window's queue/dequeue calls on a helper thread (deadpool-nx turned it off for pacing spikes).", {}});
  o.push_back(Header("Shaders and pipelines"));
  o.push_back({"t4_core_uam", "Shaders and pipelines", "Shader compiler (uam)", CoreChoices(), 0, false,
               "deko3d's uam compile thread: base pinned to core 2 (~9 % of it in the street).",
               {nullptr, "2", "2", nullptr, "2"}});
  o.push_back({"t4_core_renut_bg", "Shaders and pipelines", "Renut background", CoreChoices(), 0, false,
               "Pipeline prebuild, ring cleaner, list writer, spare image chunk: base pinned to core 2.",
               {nullptr, "2", "2", nullptr, "2"}});
  o.push_back(Header("Memory and caches"));
  o.push_back({"blur_small_alloc_mb", "Memory and caches", "Small-block allocator", {{"32 MB", "32"}, {"Off", "0"}}, 0,
               true, "Host allocations up to 512 bytes from per-thread free lists instead of the system's lock.", {}});
  o.push_back({"banjo_xma_frame_cache", "Memory and caches", "XMA frame cache", OnOff(), 0, true,
               "Decoded XMA frames kept and answered again (~94 % of the frames in the street).", {}});
  // U38: live (host_path_file.cpp reads it at each read); only the U38 streaming presets set it (below).
  o.push_back({"rex_io_window_lazy", "Memory and caches", "Read-ahead on sequential reads", OffOn(), 0, false,
               "A file's read-ahead window taken at its second sequential small read (not at open: the first 16 files "
               "held every window), given back when it stops paying, and filled through the range cache.",
               {}});
  o.push_back(Header("Audio"));
  o.push_back({"gta4_hand_biquad", "Audio", "Native filter (biquad)", OnOff(), 0, true,
               "The mixer's filter 828C2D28 as an exact native (MAX-B: no measured change).", {}});
  o.push_back({"gta4_hand_reverb", "Audio", "Native reverb", OnOff(), 0, true,
               "The mixer's reverb 828C6740 as an exact native (MAX-A: 15.7 -> 12.7 % of a core).", {}});
  o.push_back({"gta4_hand_limiter", "Audio", "Native limiter", OnOff(), 0, true,
               "The mixer's limiter 828C5A58 as an exact native (MAX-A: 12.5 -> 2.5 % of a core).", {}});
  // U22 (Chansey's go-ahead for audio that is not bit-exact): live keys, all on in the AudioNX preset (index 5).
  // U23: on by default (gta4_switch_defaults.toml; U22 console: mixer 4.43 -> 3.38 ms a block, 100 % delivered, no
  // difference heard): the default choice is the on value, so every preset has them unless it says Off.
  o.push_back(Header("Audio, inexact (U22)"));
  o.push_back({"gta4_anx_mix_floor", "Audio, inexact (U22)", "Mixer: inaudible routes",
               {{"Off", "0"}, {"-80 dB", "0.0001"}, {"-60 dB", "0.001"}}, 1, false,
               "A mixer route whose gain stays under the level over its 256 samples is not mixed.",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "0.0001"}});
  o.push_back({"gta4_anx_mix_silent", "Audio, inexact (U22)", "Mixer: silent sources", OffOn(), 1, false,
               "A mixer route whose source row is all zero is not mixed.",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "true"}});
  o.push_back({"gta4_anx_filter_silent", "Audio, inexact (U22)", "Filters: silent rows", OffOn(), 1, false,
               "The filters and the waveshaper skip a silent row whose states are under -120 dB.",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "true"}});
  o.push_back({"gta4_anx_mc_filter", "Audio, inexact (U22)", "Multichannel filter, NEON", OffOn(), 1, false,
               "The filter 828C7848 natively, four channels a vector (U20 street: 5.9 % of the mixer).",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "true"}});
  o.push_back({"gta4_anx_shaper", "Audio, inexact (U22)", "Waveshaper, native", OffOn(), 1, false,
               "The waveshaper 828C3AA0's table form natively (2.2 % of the mixer).",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "true"}});
  o.push_back({"gta4_anx_resampler", "Audio, inexact (U22)", "Resampler, NEON", OffOn(), 1, false,
               "XAudio's 16-bit resampler 82188C28 natively, four lanes a vector (8.9 % of the mixer with its caller).",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "true"}});
  o.push_back({"gta4_anx_reverb_idle", "Audio, inexact (U22)", "Reverb: idle when silent",
               {{"Off", "0"}, {"16 frames", "16"}, {"64 frames", "64"}}, 1, false,
               "The reverb is not computed on silence once its tail has stayed under -100 dB for the frames given.",
               {nullptr, nullptr, nullptr, nullptr, nullptr, "16"}});
  // U23: exact (host test: bit for bit with the listing's order), on by default; U22audio (9) turns it off.
  o.push_back({"gta4_anx_voice_filter", "Audio, inexact (U22)", "Voice filter, NEON pipeline (U23)", OffOn(), 1, false,
               "The voice filter 828C2D28 (16 % of the mixer in U18): its four biquad stages as a NEON pipeline.",
               {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "false"}});
  // U24: not bit-exact (host test: a sample within 9.5e-6 of the listing's order, 0.31 of a 16-bit step). U25: on by
  // default (U24 console, two pairs: mixer 3.07/3.08 -> 3.00/3.02 ms a block, audio 100 %, nothing heard); U24base (12)
  // turns it off.
  o.push_back({"gta4_anx_voice_fast", "Audio, inexact (U22)", "Voice filter, shorter chain (U24)", OffOn(), 1, false,
               "The voice filter's biquad states summed in another order: two fused operations a step on the serial "
               "chain instead of four (U23 console: the filter 11.7 % of the mixer).",
               {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "true"}});
  o.push_back(Header("Diagnostics and profiling"));
  // U24: live (the sampler reads it once a second); Profile (11) turns it on. Its interval, switch_profile_stacks_ms,
  // is read at start.
  o.push_back({"switch_profile_stacks", "Diagnostics and profiling", "Stack sampler", OffOn(), 0, false,
               "Pauses one game thread every switch_profile_stacks_ms to sample where it runs (rex_profile.log): the "
               "function ranking; it costs frames (U23, 1 ms: 13 fps against 20).",
               {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                "true"}});
  o.push_back({"t4_bench_sampler", "Diagnostics and profiling", "Benchmark sampler", OnOff(), 0, false,
               "Per-core and per-thread CPU once a second (~0.3 ms a second). Off: frame, GPU, render times only.", {}});
  // U34: live (katamari_keys.cpp's limiter reads it each frame); only U34cap10 sets it.
  o.push_back({"t4_bench_frame_cap", "Diagnostics and profiling", "Benchmark frame cap",
               {{"Off", "0"}, {"10 fps", "10"}, {"20 fps", "20"}}, 0, false,
               "A frame cap on top of frame_cap while the game runs (the flicker test: frame time without the CPU "
               "load of the PGO run).",
               {}});
  o.push_back({"sasrt_deko3d_diag_barriers", "Diagnostics and profiling", "Barrier census", OffOn(), 0, true,
               "Counts why each deko3d barrier is made (street: ~1,800 fragment barriers a frame), in the 10 s report.",
               {nullptr, nullptr, nullptr, "true", "true"}});
  // U35: live (render/draw.cpp reads them at each EDRAM depth restore and clear, banjo_renut_tuning.cpp at each colour
  // resolve); off by default (the U34 renderer); only the U35 presets set them.
  o.push_back(Header("Renderer"));
  o.push_back({"t4_restore_clear_skip", "Renderer", "Depth restore before a whole clear", {{"Drawn", "false"}, {"Left out", "true"}},
               0, false,
               "An EDRAM depth restore (a whole-screen pass) left out when the clear that asked for it overwrites all of "
               "the target's depth and stencil. Exact.",
               {}});
  o.push_back({"t4_restore_elide", "Renderer", "Depth restore of the depth-words copy",
               {{"Depth pass", "false"}, {"Stencil only", "true"}}, 0, false,
               "GTA IV's depth-words copy restored into the depth it came from, unchanged since: the depth pass left out, "
               "the stencil written as before (the target keeps its own depth, finer than the words' 20e4). Experiment.",
               {}});
  o.push_back({"t4_color_handover_off", "Renderer", "Colour resolve hand-over", {{"On", "false"}, {"Off", "true"}}, 0,
               false,
               "Off: every colour resolve drawn when the game asks for it (on: left in the target's image, drawn later "
               "when the target is written: in the street every one of them).",
               {}});
  // U36: live too (render/draw.cpp DrawResolveCopy reads it at each colour resolve; SmaaOn at each composite).
  o.push_back({"ssasr_resolve_cleared_as_clear", "Renderer", "Resolve of a cleared target", {{"Copy", "false"}, {"Clear", "true"}},
               0, false,
               "A colour resolve of a target untouched since its whole clear to 0 or 1 clears the destination instead of "
               "copying (base port 378, exact).",
               {}});
  o.push_back({"banjo_renut_smaa", "Renderer", "SMAA after the final composite", OffOn(), 0, false,
               "SMAA 1x on the 3D image right after GTA IV's composite (CC0C2F3146CCC96E), before the HUD: smoother edges, "
               "~3 full-screen passes of GPU.",
               {}});
  // U37: live (sasrt_gpu_round.cpp PollT4Live, once a frame on the render thread); off by default, only U37risk sets them.
  o.push_back({"t4_gpu_binning", "Renderer", "Tiled cache (binning)", OffOn(), 0, false,
               "Maxwell's tiled caching: each screen tile's primitives together, colour and depth kept on chip (the "
               "G-buffer and the lights' bandwidth). Same pixels by design; experiment.",
               {}});
  o.push_back({"t4_gpu_lazy_depth", "Renderer", "Lazy depth decompression", OffOn(), 0, false,
               "A compressed depth target decompressed right before a read, not at each unbind. Experiment.",
               {}});
  // U40: live (render/surfaces.cpp at each GPU frame, backend/video.cpp at each kick, gpu_profile.cpp at each frame);
  // defaults = the NRO's behaviour; only the U40 presets set them (below).
  o.push_back({"t4_drs_budget_ms", "Renderer", "Dynamic resolution budget",
               {{"the toml's", "0"}, {"40 ms", "40"}, {"34 ms", "34"}, {"hold 720", "999"}}, 0, false,
               "With banjo_renut_dynamic_resolution on: the GPU time a frame above which the 3D height steps down "
               "(540-720 in the test). 999: never down, the height climbs to 720. The HUD stays at 720.",
               {}});
  o.push_back({"t4_drs_cpu_mode", "Renderer", "Dynamic resolution's CPU side",
               {{"sasrt's", "-1"}, {"none", "0"}, {"render thread", "1"}}, 0, false,
               "What raises the budget: sasrt's (the game thread's frame less its fence waits: in GTA IV ~55 ms, so it "
               "never steps down), none, or the render thread's busy time alone.",
               {}});
  o.push_back({"t4_kick_submit_hold", "Renderer", "Kick submits", {{"As the toml", "false"}, {"Held", "true"}}, 0,
               false,
               "With banjo_deko3d_kick_submit on: held = the whole frame goes to the GPU at the present (as with it off); "
               "as the toml = parts of the frame go at the game's kicks, the GPU starts sooner.",
               {}});
  o.push_back({"t4_vs_tex_barrier_depth_draws", "Renderer", "Vertex-texture barrier after depth draws", OffOn(), 0,
               false,
               "Flicker candidate (street lights, signs): a draw writing depth counts as a GPU write, so GTA IV's light "
               "visibility test (a vertex shader reading the depth around each light) waits for it. The log counts "
               "the barriers it adds.",
               {}});
  // U43: live (render/textures.cpp VertexTextureBarrierLocked at each vertex-texture draw); only U43base / U43old set it
  // false.
  // U43: live (gta4_job_poll.cpp RexAppBeforeMultiWait, at each multiple wait); only the U43 presets but U43nohelp set it.
  o.push_back({"t4_main_helps_jobs", "Renderer", "Main thread runs physics pairs while waiting", OffOn(), 0, false,
               "GTA IV's main thread claims and runs the remaining collision pairs of the physics job it is about to "
               "wait for, as a fourth task worker, instead of sleeping until the three workers finish them.",
               {}});
  // U44: off by default (render/textures.cpp): the menu's first choice is the default.
  o.push_back({"t4_vs_barrier_precise", "Renderer", "Vertex-texture barrier only when needed", OffOn(), 0, false,
               "The vertex-texture barrier (a whole GPU drain and texture cache drop) only when an image the vertex "
               "shader samples was written since the last one; off: after any write of the frame, as before U43.",
               {}});
  // U41: live (gta4_population.cpp, once a frame); 1 = the console's; only U41aggressive / U41prof set them.
  static const char* const kDensity[][2] = {{"t4_density_traffic", "Traffic density"},
                                            {"t4_density_parked", "Parked car density"},
                                            {"t4_density_peds", "Pedestrian density"},
                                            {"t4_density_scenario", "Scenario ped density"}};
  for (const auto& d : kDensity)
    o.push_back({d[0], "Population", d[1], {{"Console", "1"}, {"75 %", "0.75"}, {"50 %", "0.5"}}, 0, false,
                 "GTA IV's population: the game's requested density multiplier times this. Fewer cars and people: "
                 "less AI, animation, physics, visibility and draws on every thread and on the GPU. Takes effect as the "
                 "game spawns and removes them (seconds).",
                 {}});
  o.push_back({"renut_gpu_profile", "Diagnostics and profiling", "GPU time by kind of work",
               {{"Off", "0"}, {"Every 10 s", "10"}}, 0, false,
               "The GPU's time a frame by kind of work (draws per target and pixel shader, resolves, present) in the "
               "renderer's log: what the dynamic resolution scales and what it does not.",
               {}});
  // U22: CPUaudio+NX takes each key's CPU+audio value, else its AudioNX value.
  for (Option& x : o) x.preset[kCpuAudioNx] = x.preset[kCpuAudio] ? x.preset[kCpuAudio] : x.preset[kAudioNx];
  // U23: FPCRaudio / FPCRall = CPU+audio's layout with their own gta4_fpcr_one_mode.
  for (Option& x : o) {
    if (!x.preset[kFpcrAudio]) x.preset[kFpcrAudio] = x.preset[kCpuAudio];
    if (!x.preset[kFpcrAll]) x.preset[kFpcrAll] = x.preset[kCpuAudio];
    if (!x.preset[kU22Audio]) x.preset[kU22Audio] = x.preset[kCpuAudio];
    if (!x.preset[kVoiceFast]) x.preset[kVoiceFast] = x.preset[kCpuAudio];  // U24
    if (!x.preset[kProfile]) x.preset[kProfile] = x.preset[kCpuAudio];
  }
  // U25: the comparison presets, CPU+audio's layout in all four, the live keys as below. U24base = U24 as it shipped;
  // U25audio = the NRO's defaults (the audio threads' FPCR mode, the voice filter's fast chain); U25cpu = U24's audio
  // with the FPCR mode in every game thread (main, RenderThread, workers: ~4 % of a core on msr fpcr in U24's profile;
  // not exact for scalar denormals); U25all = both. Compiled in, so in every preset: ports 236-241, the raw spin locks,
  // the census counters without atomics, the resampler's one-load gather, the limiter's single divide.
  struct U25Key {
    const char* key;
    const char* value[4];  // U24base, U25audio, U25cpu, U25all
  };
  static const U25Key kU25[] = {
      {"gta4_fpcr_one_mode", {"0", "2", "3", "3"}},
      {"gta4_anx_voice_fast", {"false", "true", "false", "true"}},
  };
  const int kU25Presets[4] = {kU24Base, kU25Audio, kU25Cpu, kU25All};
  for (Option& x : o) {
    for (int p : kU25Presets) x.preset[p] = x.preset[kCpuAudio];
    for (const U25Key& k : kU25)
      if (x.key == std::string_view(k.key))
        for (int i = 0; i < 4; ++i) x.preset[kU25Presets[i]] = k.value[i];
  }
  // U27: U25audio plus the joined workers at 0x3A (one variable against U25audio in each).
  for (Option& x : o) {
    x.preset[kU27Jobs] = x.preset[kU27Anim] = x.preset[kU28Resolve] = x.preset[kU25Audio];
    const std::string_view key = x.key;
    if (key == "banjo_renut_resolve_skip") x.preset[kU28Resolve] = "false";
    if (key == "t4_prio_task_workers" || key == "t4_prio_anim_workers") x.preset[kU27Jobs] = "58";
    if (key == "t4_prio_anim_workers") x.preset[kU27Anim] = "58";
  }
  // U33: U25audio plus the mixer's placement (one variable against U25audio in each).
  for (Option& x : o) {
    x.preset[kU33Mix3] = x.preset[kU33Mix3p] = x.preset[kU25Audio];
    if (std::string_view(x.key) == "t4_core_mixer") {
      x.preset[kU33Mix3] = "2";
      x.preset[kU33Mix3p] = "3";
    }
  }
  // U34: U25audio plus one hypothesis each (gta4_debug_options.h).
  for (Option& x : o) {
    x.preset[kU34MixR] = x.preset[kU34Fpcr3] = x.preset[kU34Cap10] = x.preset[kU25Audio];
    const std::string_view key = x.key;
    if (key == "t4_core_mixer") x.preset[kU34MixR] = "2";
    if (key == "t4_core_rage_audio") x.preset[kU34MixR] = "1";
    if (key == "gta4_fpcr_one_mode") x.preset[kU34Fpcr3] = "3";
    if (key == "t4_bench_frame_cap") x.preset[kU34Cap10] = "10";
  }
  // U35 (gta4_debug_options.h): U35base = U25audio (the U34 PGO NRO's behaviour); U35safe = U34mixR's layout and the
  // exact restore skip; U35aggr = U35safe and the restore elision; U35nohand = U35safe and the colour hand-over off.
  for (Option& x : o) {
    x.preset[kU35Base] = x.preset[kU25Audio];
    x.preset[kU35Safe] = x.preset[kU35Aggr] = x.preset[kU35NoHand] = x.preset[kU34MixR];
    const std::string_view key = x.key;
    if (key == "t4_restore_clear_skip") x.preset[kU35Safe] = x.preset[kU35Aggr] = x.preset[kU35NoHand] = "true";
    if (key == "t4_restore_elide") x.preset[kU35Aggr] = "true";
    if (key == "t4_color_handover_off") x.preset[kU35NoHand] = "true";
  }
  // U36 (gta4_debug_options.h): U36base = U25audio (the U34 PGO NRO's behaviour); U36 = U34mixR's layout, the colour
  // hand-over off and the cleared resolve as a clear; U36smaa = U36 and SMAA.
  for (Option& x : o) {
    x.preset[kU36Base] = x.preset[kU25Audio];
    x.preset[kU36] = x.preset[kU36Smaa] = x.preset[kU34MixR];
    const std::string_view key = x.key;
    if (key == "t4_color_handover_off" || key == "ssasr_resolve_cleared_as_clear")
      x.preset[kU36] = x.preset[kU36Smaa] = "true";
    if (key == "banjo_renut_smaa") x.preset[kU36Smaa] = "true";
  }
  // U37 (gta4_debug_options.h): U37base = U25audio (the U34 PGO NRO's settings); U37fast = U34mixR's layout, the one
  // setting U36 confirmed again; U37risk = U37fast with the tiled cache, the lazy depth decompression and the colour
  // hand-over off; U37smaa = U37fast and SMAA.
  for (Option& x : o) {
    x.preset[kU37Base] = x.preset[kU25Audio];
    x.preset[kU37Fast] = x.preset[kU37Risk] = x.preset[kU37Smaa] = x.preset[kU34MixR];
    const std::string_view key = x.key;
    if (key == "t4_gpu_binning" || key == "t4_gpu_lazy_depth" || key == "t4_color_handover_off")
      x.preset[kU37Risk] = "true";
    if (key == "banjo_renut_smaa") x.preset[kU37Smaa] = "true";
  }
  // U38 (gta4_debug_options.h): U38base / U38stream on U25audio's layout, U38fast / U38risk on U34mixR's.
  for (Option& x : o) {
    x.preset[kU38Base] = x.preset[kU38Stream] = x.preset[kU25Audio];
    x.preset[kU38Fast] = x.preset[kU38Risk] = x.preset[kU34MixR];
    const std::string_view key = x.key;
    if (key == "t4_prio_streamer") x.preset[kU38Stream] = x.preset[kU38Fast] = x.preset[kU38Risk] = "46";
    if (key == "rex_io_window_lazy") x.preset[kU38Stream] = x.preset[kU38Fast] = x.preset[kU38Risk] = "true";
    if (key == "t4_color_handover_off") x.preset[kU38Fast] = x.preset[kU38Risk] = "true";
    if (key == "t4_core_xma_decoder") x.preset[kU38Risk] = "2";
  }
  // U39 (gta4_debug_options.h): U39base on U25audio; the others on U38risk, the best of U38's console run.
  for (Option& x : o) {
    x.preset[kU39Base] = x.preset[kU25Audio];
    x.preset[kU39Fast] = x.preset[kU39Aggressive] = x.preset[kU39Jobs] = x.preset[kU39Hr] = x.preset[kU38Risk];
    const std::string_view key = x.key;
    if (key == "t4_prio_task_workers" || key == "t4_prio_anim_workers")
      x.preset[kU39Jobs] = x.preset[kU39Aggressive] = "58";
    if (key == "t4_prio_host_render") x.preset[kU39Hr] = x.preset[kU39Aggressive] = "58";
    if (key == "t4_core_host_render") x.preset[kU39Hr] = x.preset[kU39Aggressive] = "1";
    x.preset[kU39Prof] = x.preset[kU39Aggressive];
    if (key == "switch_profile_stacks") x.preset[kU39Prof] = "true";
  }
  // U40 (gta4_debug_options.h): base = U39base held at 720; fast = U39fast + the dynamic resolution on 40 ms; aggressive
  // = U39fast's layout (U39: aggressive's 0x3A render thread and workers -0.6 % on the mean, p95 +3.6 %, Renut's render
  // thread 28.1 ms against 22.4) + the dynamic resolution on 34 ms + the kick submits + the light-flicker barrier; prof =
  // aggressive + the GPU and CPU profiles.
  for (Option& x : o) {
    x.preset[kU40Base] = x.preset[kU39Base];
    x.preset[kU40Fast] = x.preset[kU39Fast];
    x.preset[kU40Aggressive] = x.preset[kU39Fast];
    const std::string_view key = x.key;
    if (key == "t4_drs_budget_ms") {
      x.preset[kU40Base] = "999";
      x.preset[kU40Fast] = "40";
      x.preset[kU40Aggressive] = "34";
    }
    if (key == "t4_drs_cpu_mode") x.preset[kU40Base] = x.preset[kU40Fast] = x.preset[kU40Aggressive] = "1";
    if (key == "t4_kick_submit_hold") x.preset[kU40Base] = x.preset[kU40Fast] = "true";
    if (key == "t4_prio_mixer") x.preset[kU40Fast] = x.preset[kU40Aggressive] = "42";
    if (key == "t4_vs_tex_barrier_depth_draws") x.preset[kU40Aggressive] = "true";
    x.preset[kU40Prof] = x.preset[kU40Aggressive];
    if (key == "switch_profile_stacks") x.preset[kU40Prof] = "true";
    if (key == "renut_gpu_profile") x.preset[kU40Prof] = "10";
  }
  // U41 (gta4_debug_options.h): base = U40base; fast = U40fast; aggressive = U40fast on 34 ms + half the population.
  for (Option& x : o) {
    x.preset[kU41Base] = x.preset[kU40Base];
    x.preset[kU41Fast] = x.preset[kU41Aggressive] = x.preset[kU40Fast];
    const std::string_view key = x.key;
    if (key == "t4_drs_budget_ms") x.preset[kU41Aggressive] = "34";
    if (key.starts_with("t4_density_")) x.preset[kU41Aggressive] = "0.5";
    x.preset[kU41Prof] = x.preset[kU41Aggressive];
    if (key == "switch_profile_stacks") x.preset[kU41Prof] = "true";
    if (key == "renut_gpu_profile") x.preset[kU41Prof] = "10";
  }
  // U42 (gta4_debug_options.h): the population at 1 in all three (U41's presets leave t4_density_* at their default 1
  // except aggressive and prof, which U42 does not inherit).
  for (Option& x : o) {
    x.preset[kU42Base] = x.preset[kU41Base];
    x.preset[kU42Fast] = x.preset[kU42Aggressive] = x.preset[kU41Fast];
    const std::string_view key = x.key;
    if (key == "t4_drs_budget_ms") x.preset[kU42Aggressive] = "34";
    if (key == "t4_prio_main") x.preset[kU42Aggressive] = "57";
    if (key == "t4_prio_task_workers" || key == "t4_prio_anim_workers") x.preset[kU42Aggressive] = "58";
    if (key == "t4_prio_render") x.preset[kU42Aggressive] = "-1";  // its own 0x3B (registered there)
  }
  // U43 (gta4_debug_options.h): base = U42base with the barrier as before; U43 = U42aggressive + the precise barrier + a
  // cleared target's resolve as a clear; old = U43 with the barrier as before.
  for (Option& x : o) {
    x.preset[kU43Base] = x.preset[kU42Base];
    x.preset[kU43] = x.preset[kU43Old] = x.preset[kU43NoHelp] = x.preset[kU42Aggressive];
    const std::string_view key = x.key;
    if (key == "t4_vs_barrier_precise") {
      x.preset[kU43Base] = x.preset[kU43Old] = "false";
      x.preset[kU43] = "true";
    }
    if (key == "t4_vs_barrier_precise") x.preset[kU43NoHelp] = "true";
    if (key == "ssasr_resolve_cleared_as_clear") x.preset[kU43] = x.preset[kU43Old] = x.preset[kU43NoHelp] = "true";
    if (key == "t4_main_helps_jobs") {
      x.preset[kU43] = x.preset[kU43Old] = "true";
      x.preset[kU43Base] = x.preset[kU43NoHelp] = "false";
    }
  }
  // U44 (gta4_debug_options.h): ref = U42aggressive with the U43 keys at U42's behaviour; prof = U44 and the stack sampler.
  // U44 final (doc 22 section 31): U44 = ref. U43's precise barrier was neutral on the console and is a correctness risk
  // (the white lines and the lights' flicker are open), and the cleared resolve as a clear saves only a few resolves; the
  // U44 gains are in the build (the new PGO profile) and in gta4_switch_defaults.toml (U44 section).
  for (Option& x : o) {
    x.preset[kU44Ref] = x.preset[kU42Aggressive];
    x.preset[kU44] = x.preset[kU44Prof] = x.preset[kU42Aggressive];
    const std::string_view key = x.key;
    if (key == "t4_vs_barrier_precise") x.preset[kU44Ref] = x.preset[kU44] = x.preset[kU44Prof] = "false";
    if (key == "ssasr_resolve_cleared_as_clear") x.preset[kU44Ref] = x.preset[kU44] = x.preset[kU44Prof] = "false";
    if (key == "t4_main_helps_jobs") x.preset[kU44Ref] = x.preset[kU44] = x.preset[kU44Prof] = "false";
    if (key == "switch_profile_stacks") x.preset[kU44Prof] = "true";
  }
  return o;
}

}  // namespace

const std::vector<Option>& Options() {
  static const std::vector<Option> kOptions = Make();
  return kOptions;
}

int ApplyPresetLive(int preset) {
  // U33: the stack sampler's value at the first preset (the toml's). U32's PROFILE run had it on in the toml and every
  // U25audio segment set it back to the option's default, off (rex_profile.log "Stack sampling: disabled", no sample).
  static const std::string toml_stacks = rex::cvar::GetFlagByName("switch_profile_stacks");
  int set = 0;
  for (const Option& o : Options()) {
    if (!*o.key || o.choices.empty()) continue;
    if (std::string_view(o.key) == "t4_bench_sampler") continue;  // the measurement's own switch: the toml's
    const char* raw = preset >= 0 && preset < kPresetCount ? o.preset[preset] : nullptr;
    if (!raw && std::string_view(o.key) == "switch_profile_stacks" && !toml_stacks.empty()) raw = toml_stacks.c_str();
    if (o.restart) {
      // U29: U28's U28resolve changed banjo_renut_resolve_skip, latched at start: it never applied, silently.
      if (raw && rex::cvar::GetFlagByName(o.key) != raw)
        REXLOG_WARN("[bench] preset {}: {} = {} needs a restart (latched at start): not applied, still {}",
                    PresetName(preset), o.key, raw,
                    rex::cvar::GetFlagByName(o.key));
      continue;
    }
    if (!raw) raw = o.choices[size_t(o.default_choice)].raw;
    set += rex::cvar::SetFlagByName(o.key, raw) ? 1 : 0;
  }
  theft4::threads::ApplyLayout();
  return set;
}

std::string DescribeOptions() {
  std::string s;
  for (const Option& o : Options()) {
    if (!*o.key) continue;
    if (!s.empty()) s += ' ';
    s += fmt::format("{}={}{}", o.key, rex::cvar::GetFlagByName(o.key), o.restart ? "*" : "");
  }
  return s;
}

}  // namespace theft4::debug
