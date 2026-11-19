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

#include "gta4_debug_options.h"
#include "gta4_threads.h"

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
                     "t4_bench_auto_seconds; 0: off (segments from the debug menu only)")
    .range(0, 3600);
REXCVAR_DEFINE_INT32(t4_bench_auto_seconds, 60, "Theft4/Bench", "The automatic segment's length (t4_bench_auto_after_s)")
    .range(5, 3600);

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

// ---- Cumulative counters, sampled together ----
struct Totals {
  uint64_t at_ns = 0, frames = 0, render_us = 0, render_frames = 0, draws = 0, gpu_us = 0, gpu_frames = 0;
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
// The sampler's history (a sample a second, the last six) for the live view.
std::vector<Totals> g_history;
std::atomic<bool> g_sampler_started{false};
std::atomic<uint64_t> g_first_frame_ns{0};  // t4_bench_auto_after_s's origin
std::atomic<uint64_t> g_stop_at_ns{0};      // a timed segment without the sampler (the PC): stopped from OnGameFrame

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
  const int index = ++g_written;
  const std::filesystem::path csv = dir / "t4_bench.csv";
  const bool fresh = !std::filesystem::exists(csv, ec);
  if (std::ofstream o(csv, std::ios::app); o) {
    if (fresh)
      o << "seg,scene,preset,seconds,frames,fps,ft_mean_ms,ft_p50_ms,ft_p95_ms,ft_p99_ms,ft_max_ms,over50,over100,"
           "low1_fps,gpu_ms,render_ms,draws,core0,core1,core2,core3,audio_pct,mixer_ms_block,cpu_main,cpu_render,"
           "cpu_mixer,cpu_rage_audio,cpu_streamer,cpu_task_worker,cpu_host_render,cpu_uam,cpu_renut_bg,options\n";
    o << fmt::format("{},{},{},{:.1f},{},{:.2f},{:.2f},{:.2f},{:.2f},{:.2f},{:.2f},{},{},{:.2f},{},{},{},{},{},{},{},{},{},{},{},{},{},"
                     "{},{},{},{},{},\"{}\"\n",
                     index, seg.scene, seg.preset, secs, f.frames, f.fps, f.mean_ms, f.p50_ms, f.p95_ms, f.p99_ms,
                     f.max_ms, f.over_50ms, f.over_100ms, f.low1_fps, Fmt(gpu, 2), Fmt(render, 2), Fmt(draws, 0),
                     Fmt(core[0]), Fmt(core[1]), Fmt(core[2]), Fmt(core[3]), Fmt(audio, 2), Fmt(mixer_ms, 2),
                     Fmt(role("main")), Fmt(role("render")), Fmt(role("mixer")), Fmt(role("rage_audio")),
                     Fmt(role("streamer")), Fmt(role("task_worker")), Fmt(role("host_render")), Fmt(role("uam")),
                     Fmt(role("renut_bg")), seg.options);
  }
  const std::filesystem::path txt = dir / fmt::format("seg_{:03d}.txt", index);
  if (std::ofstream o(txt); o) {
    o << fmt::format("segment {}: scene {}, preset {}, {:.1f} s ({} asked)\n", index, seg.scene, seg.preset, secs,
                     seg.seconds ? std::to_string(seg.seconds) + " s" : std::string("manual"));
    o << fmt::format("frames {}: {:.2f} fps; frame time mean {:.2f}, p50 {:.2f}, p95 {:.2f}, p99 {:.2f}, max {:.2f} ms; "
                     "over 50 ms {}, over 100 ms {}; 1 % low {:.2f} fps\n",
                     f.frames, f.fps, f.mean_ms, f.p50_ms, f.p95_ms, f.p99_ms, f.max_ms, f.over_50ms, f.over_100ms,
                     f.low1_fps);
    o << fmt::format("GPU {} ms a frame; render thread busy {} ms a frame; {} draws a frame\n", Fmt(gpu, 2),
                     Fmt(render, 2), Fmt(draws, 0));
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
  REXLOG_INFO("[bench] {} (logs/bench/seg_{:03d}.txt)", g_last_result, index);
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

#if REX_PLATFORM_SWITCH
void SamplerMain() {
  RexSwitchPerfSetThreadName(threadGetCurHandle(), "T4 bench");  // not a layout role (Gta4ThreadNamed: other)
  svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2C);
  for (;;) {
    svcSleepThread(1000000000ll);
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
  const uint64_t n = g_frames.load(std::memory_order_relaxed);
  const uint64_t now = NowNs();
  g_frame_ns[n % kRing].store(now, std::memory_order_relaxed);
  g_frames.store(n + 1, std::memory_order_release);
  if (n == 0) g_first_frame_ns.store(now, std::memory_order_relaxed);
  // t4_bench_auto_after_s: once, from the game thread (its first frame's time as the origin).
  static bool auto_done = false;
  if (!auto_done) {
    const int after = REXCVAR_GET(t4_bench_auto_after_s);
    if (after <= 0) {
      auto_done = true;
    } else if (now - g_first_frame_ns.load(std::memory_order_relaxed) >= uint64_t(after) * 1000000000ull) {
      auto_done = true;
      Start("auto", "custom", REXCVAR_GET(t4_bench_auto_seconds));
    }
  }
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

void EnsureSampler() {
#if REX_PLATFORM_SWITCH
  if (g_sampler_started.exchange(true)) return;
  std::thread(SamplerMain).detach();
#endif
}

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
