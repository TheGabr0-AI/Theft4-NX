// Theft4-NX (2026-11-19, U20): the in-game benchmark (t4_bench.h).
//
// Frame times come from Renut's game-frame hook (the guest's Swap), GPU and render-thread times from its own
// measurements (the same as the 10 s report's), so a segment's numbers are the report's, over the segment. The sampler
// thread (Switch, once a second) reads each core's idle time by moving itself to that core (the kernel answers for the
// caller's core only) and each thread's CPU time (svcGetInfo ThreadTickCount); segments start and stop on its tick, so
// frames, cores and threads cover the same interval. Results: logs/bench/t4_bench.csv (a row a segment) and
// logs/bench/seg_NNN.txt (every thread, the options and the layout the kernel holds).
#include "t4_bench.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/platform.h>

#include "bench_plan.h"
#include "gta4_debug_options.h"
#include "gta4_population.h"
#include "gta4_threads.h"

namespace theft4 {
const char* BuildStamp();  // main.cpp
}

#if REX_PLATFORM_SWITCH
#include <switch.h>
extern "C" Result __real_svcSetThreadCoreMask(Handle handle, s32 preferred_core, u32 affinity_mask);
extern "C" unsigned RexSwitchProcessCoreMask(void);
extern "C" size_t RexSwitchPerfListThreads(u32* handles, char (*names)[32], size_t max);
extern "C" u64 RexSwitchPerfCounterValue(unsigned id);
extern "C" void RexSwitchPerfSetThreadName(u32 handle, const char* name);
#endif

REXCVAR_DEFINE_BOOL(t4_bench_sampler, true, "Theft4/Bench",
                    "The benchmark's sampler thread (Switch): per-core and per-thread CPU once a second, for the debug "
                    "menu and the segments. false: it reads nothing (no system calls); segments carry frame, GPU and "
                    "render-thread times only (the measurement without the sampler's own cost, ~0.3 ms a second)");
REXCVAR_DEFINE_INT32(t4_bench_auto_after_s, 0, "Theft4/Bench",
                     "A segment starts by itself this many seconds after the game's first frame (scene \"auto\"), for "
                     "t4_bench_auto_seconds; 0: off (segments from the debug menu only). With t4_bench_plan: when the "
                     "plan starts (60 s when 0)")
    .range(0, 3600);
// U38 (doc 22 section 24): U37's B launch had its first frame 59 s after the start (the DKSH cache's walk) and ~55 s of
// loading screen at 60 fps after it (a few draws a frame): its "120 s" began after ~64 s of play. With this key the plan
// counts from the gameplay's entry instead: the first second of 3 in a row with at least this many draws a frame.
REXCVAR_DEFINE_INT32(t4_bench_origin_draws, 0, "Theft4/Bench",
                     "t4_bench_plan's origin: 0 the game's first frame; N the entry into gameplay, the first of 3 "
                     "seconds in a row with N or more draws a frame (loading screens: a few); 300 s without it, the "
                     "first frame (a warning)")
    .range(0, 100000);
REXCVAR_DEFINE_INT32(t4_bench_origin_fps, 40, "Theft4/Bench",
                     "t4_bench_origin_draws: a gameplay second also has at most this many frames (the loading screen "
                     "runs at 60)")
    .range(1, 1000);
// U38: the plan's delay after the gameplay entry (t4_bench_origin_draws), a key of its own: a toml read by an older NRO
// too keeps t4_bench_auto_after_s for that one (counted from its first frame).
REXCVAR_DEFINE_INT32(t4_bench_play_after_s, 120, "Theft4/Bench",
                     "With t4_bench_origin_draws: the plan starts this many seconds after the gameplay's entry")
    .range(0, 3600);
REXCVAR_DEFINE_INT32(t4_bench_auto_seconds, 60, "Theft4/Bench",
                     "The automatic segment's length (t4_bench_auto_after_s), and each segment's of t4_bench_plan")
    .range(5, 3600);
// theft4-nx (2026-11-19, U21, the user: "prepara anche un sistema alternativo affidabile per selezionare i preset tramite
// configurazioni TOML, senza dipendere dal menu").
REXCVAR_DEFINE_STRING(t4_preset, "", "Theft4/Bench",
                      "A debug preset's live keys set at the game's first frame, without the menu: Baseline, CPU, "
                      "CPUaudio, GPU or Full (empty: none; the toml's own t4_core_* / t4_prio_* keys stay). The * keys "
                      "(read at start) are not a preset's business here: write them in the toml");
REXCVAR_DEFINE_STRING(t4_bench_plan, "", "Theft4/Bench",
                      "Presets measured one after the other without the menu, e.g. \"Baseline,CPU,CPUaudio,Baseline,CPU,"
                      "CPUaudio\": from t4_bench_auto_after_s, each one's live keys set, t4_bench_warmup_s of warm-up, "
                      "then a segment of t4_bench_auto_seconds (scene \"plan\"); at the end t4_preset's keys again. A "
                      "name not known: no plan (a warning in the log)");
// U23: one session, several launches (a stage a toml): each stage names its segments, and the files carry the name.
REXCVAR_DEFINE_STRING(t4_bench_scene, "", "Theft4/Bench",
                      "The scene name of t4_bench_plan's and t4_bench_auto_after_s's segments (empty: \"plan\" / "
                      "\"auto\"); with a name the files are logs/bench/seg_<name>_NNN.txt, so a later launch keeps them");
// U35: this NRO's own preset, plan and scene when set (OnGameFrame's first frame); the U34 NRO reads the plain keys.
REXCVAR_DEFINE_STRING(t4_preset_u35, "", "Theft4/Bench", "U35 and later: t4_preset for this NRO (empty: t4_preset)");
REXCVAR_DEFINE_STRING(t4_bench_plan_u35, "", "Theft4/Bench",
                      "U35 and later: t4_bench_plan for this NRO (empty: t4_bench_plan)");
REXCVAR_DEFINE_STRING(t4_bench_scene_u35, "", "Theft4/Bench",
                      "U35 and later: t4_bench_scene for this NRO (empty: t4_bench_scene)");
REXCVAR_DEFINE_INT32(t4_bench_warmup_s, 5, "Theft4/Bench",
                     "t4_bench_plan: the seconds between a preset's keys and its segment (the threads settle)")
    .range(0, 120);
REXCVAR_DEFINE_INT32(t4_menu_open_after_s, 0, "Theft4/Bench",
                     "The game menu opens by itself this many seconds after the first frame (once; + closes it): a check "
                     "of the menu's drawing without the buttons. 0: off")
    .range(0, 3600);

namespace theft4::bench {
namespace {

uint64_t NowNs() {
#if REX_PLATFORM_SWITCH
  return armTicksToNs(armGetSystemTick());
#else
  return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                      std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}

// ---- Per-frame data (lock-free: one writer each) ----
constexpr size_t kRing = 1u << 15;  // ~18 min at 30 fps
std::array<std::atomic<uint64_t>, kRing> g_frame_ns{};  // relaxed loads/stores: plain ones on ARM64
std::atomic<uint64_t> g_frames{0};
std::atomic<uint64_t> g_render_us{0}, g_render_frames{0}, g_draws{0}, g_gpu_us{0}, g_gpu_frames{0};
std::atomic<uint64_t> g_lines_sum{0}, g_lines_n{0};  // U40

// ---- Cumulative counters, sampled together ----
struct Totals {
  uint64_t at_ns = 0, frames = 0, render_us = 0, render_frames = 0, draws = 0, gpu_us = 0, gpu_frames = 0;
  uint64_t lines_sum = 0, lines_n = 0;
  uint64_t audio_mixed = 0, audio_missing = 0;
  bool cores_ok = false;
  uint64_t idle_ns[4] = {};  // each core's idle time so far
  std::map<uint32_t, std::pair<std::string, uint64_t>> thread_ns;  // handle -> name, CPU time so far
};

Totals ReadTotals(bool with_sampler_parts) {
  Totals t;
  t.at_ns = NowNs();
  t.frames = g_frames.load(std::memory_order_acquire);
  t.render_us = g_render_us.load(std::memory_order_relaxed);
  t.render_frames = g_render_frames.load(std::memory_order_relaxed);
  t.draws = g_draws.load(std::memory_order_relaxed);
  t.gpu_us = g_gpu_us.load(std::memory_order_relaxed);
  t.gpu_frames = g_gpu_frames.load(std::memory_order_relaxed);
  t.lines_sum = g_lines_sum.load(std::memory_order_relaxed);
  t.lines_n = g_lines_n.load(std::memory_order_relaxed);
#if REX_PLATFORM_SWITCH
  t.audio_mixed = RexSwitchPerfCounterValue(24);
  t.audio_missing = RexSwitchPerfCounterValue(25);
  if (with_sampler_parts) {
    // Each core's idle ticks, asked from that core (only the caller's own core can be asked).
    const unsigned process = RexSwitchProcessCoreMask() & 0xF;
    s32 pref = -1;
    u64 mask = 0;
    svcGetThreadCoreMask(&pref, &mask, CUR_THREAD_HANDLE);
    t.cores_ok = true;
    for (int k = 0; k < 4; ++k) {
      if (!(process & (1u << k))) continue;
      u64 idle = 0;
      bool ok = R_SUCCEEDED(__real_svcSetThreadCoreMask(CUR_THREAD_HANDLE, k, 1u << k));
      if (ok && int(svcGetCurrentProcessorNumber()) != k) svcSleepThread(0);
      ok = ok && int(svcGetCurrentProcessorNumber()) == k &&
           R_SUCCEEDED(svcGetInfo(&idle, InfoType_IdleTickCount, INVALID_HANDLE, u64(k)));
      if (!ok) t.cores_ok = false;
      t.idle_ns[k] = armTicksToNs(idle);
    }
    __real_svcSetThreadCoreMask(CUR_THREAD_HANDLE, pref, u32(mask));
    static u32 handles[160];
    static char names[160][32];
    const size_t n = RexSwitchPerfListThreads(handles, names, 160);
    for (size_t i = 0; i < n; ++i) {
      u64 ticks = 0;
      if (R_SUCCEEDED(svcGetInfo(&ticks, InfoType_ThreadTickCount, handles[i], UINT64_MAX)))
        t.thread_ns[handles[i]] = {names[i], armTicksToNs(ticks)};
    }
  }
#else
  (void)with_sampler_parts;
#endif
  return t;
}

// ---- The segment ----
struct Segment {
  std::string scene, preset, options;
  int seconds = 0;
  Totals start;
};

std::mutex g_mutex;
bool g_running = false;
bool g_start_wanted = false, g_stop_wanted = false;
Segment g_segment;
std::string g_last_result;
int g_written = 0;

// U23: t4_bench_scene, the name of the automatic segments; "name_" in the file names (letters, digits, - and _ only).
std::string SceneOr(const char* fallback) {
  const std::string s = REXCVAR_GET(t4_bench_scene);
  return s.empty() ? std::string(fallback) : s;
}
std::string SceneTag() {
  std::string t;
  for (char c : std::string(REXCVAR_GET(t4_bench_scene)))
    if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') t += c;
  return t.empty() ? t : t + "_";
}
// The sampler's history (a sample a second, the last six) for the live view.
std::vector<Totals> g_history;
std::atomic<bool> g_sampler_started{false};
std::atomic<uint64_t> g_first_frame_ns{0};  // t4_bench_auto_after_s's origin
std::atomic<uint64_t> g_stop_at_ns{0};      // a timed segment without the sampler (the PC): stopped from OnGameFrame
std::atomic<bool> g_menu_open_request{false};  // U21: t4_menu_open_after_s

std::vector<double> FrameMsBetween(uint64_t from_frame, uint64_t to_frame, uint64_t from_ns) {
  std::vector<double> ms;
  if (to_frame <= from_frame + 1) return ms;
  const uint64_t first = std::max(from_frame, to_frame > kRing ? to_frame - kRing + 1 : 0);
  ms.reserve(size_t(to_frame - first));
  uint64_t prev = first == from_frame ? from_ns : g_frame_ns[(first - 1) % kRing].load(std::memory_order_relaxed);
  for (uint64_t i = first; i < to_frame; ++i) {
    const uint64_t t = g_frame_ns[i % kRing].load(std::memory_order_relaxed);
    if (t > prev) ms.push_back(double(t - prev) / 1e6);
    prev = t;
  }
  return ms;
}

std::string Fmt(double v, int digits = 1) { return v < 0 ? std::string("-") : fmt::format("{:.{}f}", v, digits); }

void WriteSegment(const Segment& seg, const Totals& end) {
  const Totals& a = seg.start;
  const double secs = double(end.at_ns - a.at_ns) / 1e9;
  // The first interval from the last frame before the start: whole frames only.
  const uint64_t before = a.frames ? g_frame_ns[(a.frames - 1) % kRing].load(std::memory_order_relaxed) : a.at_ns;
  const FrameStats f = ComputeFrameStats(FrameMsBetween(a.frames, end.frames, before));
  const double gpu = end.gpu_frames > a.gpu_frames ? double(end.gpu_us - a.gpu_us) / 1000.0 / double(end.gpu_frames - a.gpu_frames) : -1;
  const double render = end.render_frames > a.render_frames
                            ? double(end.render_us - a.render_us) / 1000.0 / double(end.render_frames - a.render_frames)
                            : -1;
  const double draws = end.render_frames > a.render_frames ? double(end.draws - a.draws) / double(end.render_frames - a.render_frames) : -1;
  const double lines = end.lines_n > a.lines_n ? double(end.lines_sum - a.lines_sum) / double(end.lines_n - a.lines_n) : -1;
  const uint64_t mixed = end.audio_mixed - a.audio_mixed, missing = end.audio_missing - a.audio_missing;
  const double audio = mixed + missing ? 100.0 * double(mixed) / double(mixed + missing) : -1;
  double core[4] = {-1, -1, -1, -1};
  if (a.cores_ok && end.cores_ok && secs > 0)
    for (int k = 0; k < 4; ++k)
      if (end.idle_ns[k] || a.idle_ns[k])
        core[k] = std::clamp(100.0 * (1.0 - double(end.idle_ns[k] - a.idle_ns[k]) / (secs * 1e9)), 0.0, 100.0);
  // Threads: CPU over the segment, % of one core, and by role.
  std::map<uint32_t, theft4::threads::ThreadInfo> roles;
  for (auto& t : theft4::threads::Snapshot()) roles[t.handle] = t;
  struct Row {
    std::string name, role;
    double cpu;
    std::string place;
  };
  std::vector<Row> rows;
  std::map<std::string, double> by_role;
  double mixer_cpu = -1;
  for (const auto& [h, nt] : end.thread_ns) {
    auto it = a.thread_ns.find(h);
    if (it == a.thread_ns.end() || secs <= 0) continue;
    const double cpu = 100.0 * double(nt.second - it->second.second) / (secs * 1e9);
    auto r = roles.find(h);
    const std::string role = r != roles.end() ? theft4::threads::RoleName(r->second.role) : "-";
    const std::string place =
        r != roles.end() ? fmt::format("mask 0x{:X} pref {} prio 0x{:X}", r->second.mask, r->second.pref, r->second.prio) : "";
    rows.push_back({nt.first, role, cpu, place});
    by_role[role] += cpu;
    if (role == "mixer") mixer_cpu = std::max(mixer_cpu, 0.0) + cpu;
  }
  std::sort(rows.begin(), rows.end(), [](const Row& x, const Row& y) { return x.cpu > y.cpu; });
  const double mixer_ms = mixer_cpu >= 0 && mixed ? mixer_cpu / 100.0 * secs * 1000.0 / double(mixed) : -1;
  auto role = [&](const char* n) { auto it = by_role.find(n); return it != by_role.end() ? it->second : -1.0; };

  std::error_code ec;
  const std::filesystem::path dir = rex::filesystem::GetExecutableFolder() / "logs" / "bench";
  std::filesystem::create_directories(dir, ec);
  const std::filesystem::path csv = dir / "t4_bench.csv";
  const bool fresh = !std::filesystem::exists(csv, ec);
  // U28: the numbering goes on from the rows already in the CSV, so a later launch (another NRO in the same folder)
  // adds its segments instead of writing over seg_*_001.txt.
  if (g_written == 0 && !fresh)
    if (std::ifstream in(csv); in)
      for (std::string line; std::getline(in, line);) g_written += !line.empty() && std::isdigit(static_cast<unsigned char>(line[0]));
  const int index = ++g_written;
  if (std::ofstream o(csv, std::ios::app); o) {
    if (fresh)
      o << "seg,scene,preset,seconds,frames,fps,ft_mean_ms,ft_p50_ms,ft_p95_ms,ft_p99_ms,ft_max_ms,over50,over100,"
           "low1_fps,gpu_ms,render_ms,draws,core0,core1,core2,core3,audio_pct,mixer_ms_block,cpu_main,cpu_render,"
           "cpu_mixer,cpu_rage_audio,cpu_streamer,cpu_task_worker,cpu_host_render,cpu_uam,cpu_renut_bg,options,build,"
           "lines\n";  // U40: lines last, so a CSV begun by an older NRO keeps its columns
    o << fmt::format("{},{},{},{:.1f},{},{:.2f},{:.2f},{:.2f},{:.2f},{:.2f},{:.2f},{},{},{:.2f},{},{},{},{},{},{},{},{},{},{},{},{},{},"
                     "{},{},{},{},{},\"{}\",{},{}\n",
                     index, seg.scene, seg.preset, secs, f.frames, f.fps, f.mean_ms, f.p50_ms, f.p95_ms, f.p99_ms,
                     f.max_ms, f.over_50ms, f.over_100ms, f.low1_fps, Fmt(gpu, 2), Fmt(render, 2), Fmt(draws, 0),
                     Fmt(core[0]), Fmt(core[1]), Fmt(core[2]), Fmt(core[3]), Fmt(audio, 2), Fmt(mixer_ms, 2),
                     Fmt(role("main")), Fmt(role("render")), Fmt(role("mixer")), Fmt(role("rage_audio")),
                     Fmt(role("streamer")), Fmt(role("task_worker")), Fmt(role("host_render")), Fmt(role("uam")),
                     Fmt(role("renut_bg")), seg.options, theft4::BuildStamp(), Fmt(lines, 0));
  }
  const std::string tag = SceneTag();
  const std::filesystem::path txt = dir / fmt::format("seg_{}{:03d}.txt", tag, index);
  if (std::ofstream o(txt); o) {
    o << fmt::format("segment {}: scene {}, preset {}, {:.1f} s ({} asked)\n", index, seg.scene, seg.preset, secs,
                     seg.seconds ? std::to_string(seg.seconds) + " s" : std::string("manual"));
    o << fmt::format("frames {}: {:.2f} fps; frame time mean {:.2f}, p50 {:.2f}, p95 {:.2f}, p99 {:.2f}, max {:.2f} ms; "
                     "over 50 ms {}, over 100 ms {}; 1 % low {:.2f} fps\n",
                     f.frames, f.fps, f.mean_ms, f.p50_ms, f.p95_ms, f.p99_ms, f.max_ms, f.over_50ms, f.over_100ms,
                     f.low1_fps);
    o << fmt::format("GPU {} ms a frame; render thread busy {} ms a frame; {} draws a frame; 3D at {} lines on average\n",
                     Fmt(gpu, 2), Fmt(render, 2), Fmt(draws, 0), Fmt(lines, 0));
    o << "population at the end (U41): " << theft4::population::Describe() << "\n";
    o << fmt::format("cores busy (the system's work included): 0 {} %, 1 {} %, 2 {} %, 3 {} %\n", Fmt(core[0]),
                     Fmt(core[1]), Fmt(core[2]), Fmt(core[3]));
    o << fmt::format("audio: {} blocks mixed, {} requests without data ({} % delivered); mixer {} ms a block\n", mixed,
                     missing, Fmt(audio, 2), Fmt(mixer_ms, 2));
    o << "options at the start: " << seg.options << "\n";
    o << "layout at the end: " << theft4::threads::LayoutSummary() << "\n";
    o << "CPU by role (% of one core):";
    for (const auto& [r, c] : by_role) o << fmt::format(" {} {:.1f};", r, c);
    o << "\nthreads (% of one core over the segment):\n";
    for (const Row& r : rows) o << fmt::format("  {:6.1f}  {:<32} {:<12} {}\n", r.cpu, r.name, r.role, r.place);
  }
  g_last_result = fmt::format("#{} {} [{}] {:.1f} s: {:.2f} fps, p95 {:.1f} p99 {:.1f} ms, GPU {} ms, render {} ms, "
                              "audio {} %", index, seg.scene, seg.preset, secs, f.fps, f.p95_ms, f.p99_ms, Fmt(gpu, 1),
                              Fmt(render, 1), Fmt(audio, 1));
  REXLOG_INFO("[bench] {} (logs/bench/seg_{}{:03d}.txt)", g_last_result, tag, index);
}

// Under g_mutex.
void BeginLocked(bool with_sampler_parts) {
  g_segment.start = ReadTotals(with_sampler_parts);
  g_running = true;
  REXLOG_INFO("[bench] segment started: scene {}, preset {}, {}; options {}", g_segment.scene, g_segment.preset,
              g_segment.seconds ? fmt::format("{} s", g_segment.seconds) : std::string("manual stop"), g_segment.options);
}

void EndLocked(bool with_sampler_parts) {
  const Totals end = ReadTotals(with_sampler_parts);
  g_running = false;
  WriteSegment(g_segment, end);
}

// ---- t4_bench_plan (U21): one thread drives it (the sampler on the Switch, the game thread on the PC) ----
struct Plan {
  enum Phase { kUnparsed, kWaitStart, kWarm, kRun, kDone };
  Phase phase = kUnparsed;
  std::vector<int> steps;
  size_t step = 0;
  uint64_t at_ns = 0;
};
Plan g_plan;

int StartupPreset() { return PresetIndex(REXCVAR_GET(t4_preset)); }  // -1: none (the defaults)

void PlanApply(size_t i) {
  const int preset = g_plan.steps[i];
  const int keys = theft4::debug::ApplyPresetLive(preset);
  REXLOG_INFO("[bench] plan step {} of {}: {} ({} live keys; {} s of warm-up, then {} s)", i + 1, g_plan.steps.size(),
              theft4::debug::PresetName(preset), keys, REXCVAR_GET(t4_bench_warmup_s), REXCVAR_GET(t4_bench_auto_seconds));
}

// Called about once a second (the PC: every frame), without g_mutex.
void PlanTick(uint64_t now) {
  Plan& p = g_plan;
  switch (p.phase) {
    case Plan::kUnparsed: {
      std::string bad;
      p.steps = ParsePlan(REXCVAR_GET(t4_bench_plan), &bad);
      if (!bad.empty())
        REXLOG_WARN("[bench] t4_bench_plan: \"{}\" is not a preset (Baseline, CPU, CPUaudio, GPU, Full): no plan", bad);
      p.phase = p.steps.empty() ? Plan::kDone : Plan::kWaitStart;
      if (!p.steps.empty()) {
        REXLOG_INFO("[bench] plan: {} segments of {} s from {} s after the first frame", p.steps.size(),
                    REXCVAR_GET(t4_bench_auto_seconds), REXCVAR_GET(t4_bench_auto_after_s) > 0 ? REXCVAR_GET(t4_bench_auto_after_s) : 60);
#if REX_PLATFORM_SWITCH
        // U28: U27's stage 1 lost its last segments to the console's auto-sleep (an untouched pad). "Media playing"
        // turns auto-sleep and dimming off until the plan is done.
        const Result rc = appletSetMediaPlaybackState(true);
        REXLOG_INFO("[bench] auto-sleep off during the plan: {}", R_SUCCEEDED(rc) ? "yes" : fmt::format("no (0x{:08X})", rc));
#endif
      }
      return;
    }
    case Plan::kWaitStart: {
      uint64_t first = g_first_frame_ns.load(std::memory_order_relaxed);
      if (!first) return;
      // U38: t4_bench_origin_draws, the entry into gameplay (draws a frame, from the render thread's counters).
      if (const int need = REXCVAR_GET(t4_bench_origin_draws); need > 0) {
        static uint64_t play_ns = 0, run_from = 0, last_draws = 0, last_frames = 0;
        if (!play_ns) {
          const uint64_t d = g_draws.load(std::memory_order_relaxed), f = g_render_frames.load(std::memory_order_relaxed);
          // U39: and at most t4_bench_origin_fps frames that second. U38's console run: the entry was taken 2.0 s after
          // the first frame, in the loading screen (its draws counted over 300 a frame), which runs at 60 fps; the
          // street runs under 30.
          const uint64_t frames = f - last_frames, max_fps = uint64_t(std::max(1, int(REXCVAR_GET(t4_bench_origin_fps))));
          const bool busy = frames && frames <= max_fps && d - last_draws >= uint64_t(need) * frames;
          last_draws = d, last_frames = f;
          run_from = busy ? (run_from ? run_from : now) : 0;
          if (run_from && now - run_from >= 2000000000ull) {
            play_ns = run_from;
            REXLOG_INFO("[bench] gameplay entered {:.1f} s after the first frame (t4_bench_origin_draws {}): the plan "
                        "starts {} s after it", double(play_ns - first) / 1e9, need, REXCVAR_GET(t4_bench_play_after_s));
          } else if (now - first >= 300000000000ull) {
            play_ns = first;
            REXLOG_WARN("[bench] no gameplay entry seen in 300 s (t4_bench_origin_draws {}): the plan counts from the "
                        "first frame", need);
          } else {
            return;
          }
        }
        if (now - play_ns < uint64_t(REXCVAR_GET(t4_bench_play_after_s)) * 1000000000ull) return;
      } else {
        const int after = REXCVAR_GET(t4_bench_auto_after_s) > 0 ? REXCVAR_GET(t4_bench_auto_after_s) : 60;
        if (now - first < uint64_t(after) * 1000000000ull) return;
      }
      p.step = 0;
      PlanApply(0);
      p.at_ns = now + uint64_t(REXCVAR_GET(t4_bench_warmup_s)) * 1000000000ull;
      p.phase = Plan::kWarm;
      return;
    }
    case Plan::kWarm:
      if (now < p.at_ns) return;
      Start(SceneOr("plan"), theft4::debug::PresetName(p.steps[p.step]), REXCVAR_GET(t4_bench_auto_seconds));
      p.phase = Plan::kRun;
      return;
    case Plan::kRun:
      if (Running()) return;
      if (++p.step < p.steps.size()) {
        PlanApply(p.step);
        p.at_ns = now + uint64_t(REXCVAR_GET(t4_bench_warmup_s)) * 1000000000ull;
        p.phase = Plan::kWarm;
        return;
      }
      theft4::debug::ApplyPresetLive(StartupPreset());
      REXLOG_INFO("[bench] plan done: {} segments in logs/bench/t4_bench.csv; the keys back to t4_preset's ({})",
                  p.steps.size(), StartupPreset() >= 0 ? theft4::debug::PresetName(StartupPreset()) : "defaults");
#if REX_PLATFORM_SWITCH
      appletSetMediaPlaybackState(false);
#endif
      p.phase = Plan::kDone;
      return;
    case Plan::kDone:
      return;
  }
}

#if REX_PLATFORM_SWITCH
// U21: a libnx thread, not a std::thread: std::thread::detach throws on the Switch (libnx has no pthread_detach: it
// returns ENOSYS), and U20's console run lost the game menu to it (the menu's opening started the sampler; the UI
// thread then spun at ~110 % of a core above the game threads until the end). sasrt-nx port 72 met the same throw.
void SamplerMain(void*) {
  RexSwitchPerfSetThreadName(threadGetCurHandle(), "T4 bench");  // not a layout role (Gta4ThreadNamed: other)
  for (;;) {
    svcSleepThread(1000000000ll);
    PlanTick(NowNs());
    if (!REXCVAR_GET(t4_bench_sampler)) {
      std::lock_guard<std::mutex> lock(g_mutex);
      g_history.clear();
      if (g_start_wanted) { g_start_wanted = false; BeginLocked(false); }
      const bool due = g_running && g_segment.seconds > 0 &&
                       double(NowNs() - g_segment.start.at_ns) / 1e9 >= double(g_segment.seconds);
      if (g_stop_wanted || due) { g_stop_wanted = false; if (g_running) EndLocked(false); }
      continue;
    }
    Totals now = ReadTotals(true);
    std::lock_guard<std::mutex> lock(g_mutex);
    g_history.push_back(now);
    if (g_history.size() > 6) g_history.erase(g_history.begin());
    if (g_start_wanted) {
      g_start_wanted = false;
      g_segment.start = std::move(now);
      g_running = true;
      REXLOG_INFO("[bench] segment started: scene {}, preset {}, {}; options {}", g_segment.scene, g_segment.preset,
                  g_segment.seconds ? fmt::format("{} s", g_segment.seconds) : std::string("manual stop"),
                  g_segment.options);
      continue;
    }
    const bool due = g_running && g_segment.seconds > 0 &&
                     double(g_history.back().at_ns - g_segment.start.at_ns) / 1e9 >= double(g_segment.seconds);
    if (g_running && (g_stop_wanted || due)) {
      g_stop_wanted = false;
      g_running = false;
      WriteSegment(g_segment, g_history.back());
    }
    g_stop_wanted = false;
  }
}
#endif

}  // namespace

void OnGameFrame() {
  theft4::population::OnGameFrame();  // U41: t4_density_* (five guest floats)
  const uint64_t n = g_frames.load(std::memory_order_relaxed);
  const uint64_t now = NowNs();
  g_frame_ns[n % kRing].store(now, std::memory_order_relaxed);
  g_frames.store(n + 1, std::memory_order_release);
  if (n == 0) {
    g_first_frame_ns.store(now, std::memory_order_relaxed);
    // U35: one toml for an A/B/A between the U34 NRO and this one: the *_u35 keys (unknown to U34, which keeps the plain
    // ones) take the place of t4_preset, t4_bench_plan and t4_bench_scene here.
    if (!REXCVAR_GET(t4_preset_u35).empty()) REXCVAR_SET(t4_preset, REXCVAR_GET(t4_preset_u35));
    if (!REXCVAR_GET(t4_bench_plan_u35).empty()) REXCVAR_SET(t4_bench_plan, REXCVAR_GET(t4_bench_plan_u35));
    if (!REXCVAR_GET(t4_bench_scene_u35).empty()) REXCVAR_SET(t4_bench_scene, REXCVAR_GET(t4_bench_scene_u35));
    // U21: t4_preset's live keys, once (the threads made before this frame are moved by the layout).
    if (const int preset = StartupPreset(); preset >= 0) {
      const int keys = theft4::debug::ApplyPresetLive(preset);
      REXLOG_INFO("[bench] t4_preset = {}: {} live keys set ({})", theft4::debug::PresetName(preset), keys,
                  theft4::debug::DescribeOptions());
    } else if (!REXCVAR_GET(t4_preset).empty()) {
      REXLOG_WARN("[bench] t4_preset = \"{}\": not a preset (Baseline, CPU, CPUaudio, GPU, Full): nothing set",
                  REXCVAR_GET(t4_preset));
    }
#if REX_PLATFORM_SWITCH
    if (!REXCVAR_GET(t4_bench_plan).empty()) EnsureSampler();  // the plan's clock (PlanTick)
#endif
  }
  // U21: t4_menu_open_after_s, once.
  static bool menu_done = false;
  if (!menu_done) {
    const int after = REXCVAR_GET(t4_menu_open_after_s);
    if (after <= 0) {
      menu_done = true;
    } else if (now - g_first_frame_ns.load(std::memory_order_relaxed) >= uint64_t(after) * 1000000000ull) {
      menu_done = true;
      g_menu_open_request.store(true, std::memory_order_release);
      REXLOG_INFO("[bench] t4_menu_open_after_s = {}: the game menu asked to open", after);
    }
  }
  // t4_bench_auto_after_s: once, from the game thread (its first frame's time as the origin); not with a plan (the plan
  // starts there instead).
  static bool auto_done = false;
  if (!auto_done) {
    const int after = REXCVAR_GET(t4_bench_auto_after_s);
    if (after <= 0 || !REXCVAR_GET(t4_bench_plan).empty()) {
      auto_done = true;
    } else if (now - g_first_frame_ns.load(std::memory_order_relaxed) >= uint64_t(after) * 1000000000ull) {
      auto_done = true;
      Start(SceneOr("auto"), "custom", REXCVAR_GET(t4_bench_auto_seconds));
    }
  }
#if !REX_PLATFORM_SWITCH
  PlanTick(now);  // the PC has no sampler thread: the game thread drives the plan
#endif
  if (const uint64_t stop = g_stop_at_ns.load(std::memory_order_relaxed); stop && now >= stop) {
    g_stop_at_ns.store(0, std::memory_order_relaxed);
    Stop();
  }
}

void OnRenderFrame(double busy_ms, uint64_t draws) {
  g_render_us.store(g_render_us.load(std::memory_order_relaxed) + uint64_t(busy_ms * 1000.0), std::memory_order_relaxed);
  g_render_frames.store(g_render_frames.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
  g_draws.store(g_draws.load(std::memory_order_relaxed) + draws, std::memory_order_relaxed);
}

void OnGpuFrame(double ms) {
  g_gpu_us.store(g_gpu_us.load(std::memory_order_relaxed) + uint64_t(ms * 1000.0), std::memory_order_relaxed);
  g_gpu_frames.store(g_gpu_frames.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}

void OnRenderLines(uint32_t lines) {  // one writer (the thread that collects the GPU's time)
  g_lines_sum.store(g_lines_sum.load(std::memory_order_relaxed) + lines, std::memory_order_relaxed);
  g_lines_n.store(g_lines_n.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}

void EnsureSampler() {
#if REX_PLATFORM_SWITCH
  if (g_sampler_started.exchange(true)) return;
  // Priority 0x2C (above the game threads: a tick is short and must come on time), any core of the process; 256 KB of
  // stack (fmt, the files of a segment).
  static ::Thread thread;
  const Result rc = ::threadCreate(&thread, SamplerMain, nullptr, nullptr, 256 * 1024, 0x2C, -2);
  if (R_FAILED(rc) || R_FAILED(::threadStart(&thread))) {
    REXLOG_WARN("[bench] the sampler thread did not start (0x{:X}): no per-core / per-thread CPU, no plan", rc);
    return;
  }
  REXLOG_INFO("[bench] sampler thread started");
#endif
}

bool TakeMenuOpenRequest() { return g_menu_open_request.exchange(false, std::memory_order_acq_rel); }

void Start(const std::string& scene, const std::string& preset, int seconds) {
  EnsureSampler();
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_running || g_start_wanted) return;
  g_segment = {};
  g_segment.scene = scene;
  g_segment.preset = preset;
  g_segment.seconds = seconds;
  g_segment.options = theft4::debug::DescribeOptions();
#if REX_PLATFORM_SWITCH
  g_start_wanted = true;  // at the sampler's next tick (within a second), with the cores and threads read together
#else
  BeginLocked(false);
  if (seconds > 0) g_stop_at_ns.store(g_segment.start.at_ns + uint64_t(seconds) * 1000000000ull, std::memory_order_relaxed);
#endif
}

void Stop() {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_start_wanted) {
    g_start_wanted = false;
    return;
  }
  if (!g_running) return;
#if REX_PLATFORM_SWITCH
  g_stop_wanted = true;
#else
  EndLocked(false);
#endif
}

bool Running() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_running || g_start_wanted;
}

double RunningSeconds() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_running ? double(NowNs() - g_segment.start.at_ns) / 1e9 : 0.0;
}

int SegmentsWritten() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_written;
}

std::string LastResult() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_last_result;
}

Live LiveStats() {
  Live live;
  const uint64_t now = NowNs();
  const uint64_t n = g_frames.load(std::memory_order_acquire);
  // The frames of the last 5 s.
  uint64_t first = n;
  auto at = [](uint64_t i) { return g_frame_ns[i % kRing].load(std::memory_order_relaxed); };
  while (first > 0 && n - first < kRing - 1 && now - at(first - 1) < 5000000000ull) --first;
  if (first > 0) live.frames = ComputeFrameStats(FrameMsBetween(first, n, at(first - 1)));
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_history.size() >= 2) {
    const Totals& a = g_history.front();
    const Totals& b = g_history.back();
    const double secs = double(b.at_ns - a.at_ns) / 1e9;
    if (b.gpu_frames > a.gpu_frames) live.gpu_ms = double(b.gpu_us - a.gpu_us) / 1000.0 / double(b.gpu_frames - a.gpu_frames);
    if (b.render_frames > a.render_frames) {
      live.render_ms = double(b.render_us - a.render_us) / 1000.0 / double(b.render_frames - a.render_frames);
      live.draws = double(b.draws - a.draws) / double(b.render_frames - a.render_frames);
    }
    const uint64_t mixed = b.audio_mixed - a.audio_mixed, missing = b.audio_missing - a.audio_missing;
    if (mixed + missing) live.audio_delivered = 100.0 * double(mixed) / double(mixed + missing);
    if (a.cores_ok && b.cores_ok && secs > 0)
      for (int k = 0; k < 4; ++k)
        if (b.idle_ns[k] || a.idle_ns[k])
          live.core_busy[k] = std::clamp(100.0 * (1.0 - double(b.idle_ns[k] - a.idle_ns[k]) / (secs * 1e9)), 0.0, 100.0);
    std::map<uint32_t, theft4::threads::ThreadInfo> roles;
    for (auto& t : theft4::threads::Snapshot()) roles[t.handle] = t;
    for (const auto& [h, nt] : b.thread_ns) {
      auto it = a.thread_ns.find(h);
      if (it == a.thread_ns.end() || secs <= 0) continue;
      Live::Thread t;
      t.name = nt.first;
      t.cpu = 100.0 * double(nt.second - it->second.second) / (secs * 1e9);
      auto r = roles.find(h);
      t.role = r != roles.end() ? theft4::threads::RoleName(r->second.role) : "-";
      t.mask = r != roles.end() ? r->second.mask : 0;
      t.prio = r != roles.end() ? r->second.prio : -1;
#if REX_PLATFORM_SWITCH
      if (r == roles.end()) {  // a thread outside the layout: what the kernel holds for it
        s32 pref = -1, prio = -1;
        u64 mask = 0;
        if (R_SUCCEEDED(svcGetThreadCoreMask(&pref, &mask, h))) t.mask = mask;
        if (R_SUCCEEDED(svcGetThreadPriority(&prio, h))) t.prio = prio;
      }
#endif
      live.threads.push_back(std::move(t));
    }
    std::sort(live.threads.begin(), live.threads.end(), [](const Live::Thread& x, const Live::Thread& y) { return x.cpu > y.cpu; });
  }
  return live;
}

}  // namespace theft4::bench
