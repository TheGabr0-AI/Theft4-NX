// Theft4-NX (2026-11-19, U20, docs/switch-port/21-u20-cpu-layout.md): the in-game benchmark. Segments started and
// stopped from the debug menu (game_menu.cpp, the Bench tab), each written to logs/bench/ with frame-time percentiles,
// GPU and render-thread time, per-core and per-thread CPU, audio delivery, and the options as the threads hold them.
// U21: also without the menu: t4_preset (a preset's live keys at the first frame) and t4_bench_plan (presets one after
// the other, each a warm-up then a segment, from gta4.toml alone).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bench_stats.h"

namespace theft4::bench {

// Renut's per-frame hooks (banjo_renut_tuning.cpp): a clock read and a few stores each.
void OnGameFrame();
void OnRenderFrame(double busy_ms, uint64_t draws);
void OnGpuFrame(double ms);
void OnRenderLines(uint32_t lines);  // U40: the 3D image's height at each GPU frame (render/surfaces.cpp)

// A segment: Start names it (the scene and the preset), Stop writes it. seconds > 0: it stops by itself.
void Start(const std::string& scene, const std::string& preset, int seconds);
void Stop();
bool Running();
double RunningSeconds();
int SegmentsWritten();
std::string LastResult();  // the last segment's one-line summary (the menu shows it)

// The last ~5 s, for the menu (frame times, GPU, render thread, and the sampler's per-core and per-thread CPU).
struct Live {
  FrameStats frames;
  double gpu_ms = 0, render_ms = 0, draws = 0;
  double core_busy[4] = {-1, -1, -1, -1};  // % of each core (the system's work on core 3 included); -1 not known
  double audio_delivered = -1;            // % of the audio blocks asked for that were mixed
  struct Thread {
    std::string name;
    std::string role;
    double cpu;  // % of one core
    uint64_t mask;
    int32_t prio;
  };
  std::vector<Thread> threads;  // by CPU, largest first
};
Live LiveStats();

// The sampler thread (per-core and per-thread CPU once a second, the auto stop): t4_bench_sampler. Off: no thread, no
// cost; the segments then carry frame, GPU and render-thread times only.
void EnsureSampler();

// theft4-nx (U21): t4_menu_open_after_s's request, taken once (the game menu asks on the UI thread and opens itself).
bool TakeMenuOpenRequest();

}  // namespace theft4::bench
