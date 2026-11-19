// Theft4-NX (2026-11-19, U20): frame-time statistics of a benchmark segment. Pure (tools/ultimate/test_bench_stats.cpp
// tests it on the host).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace theft4::bench {

struct FrameStats {
  size_t frames = 0;
  double seconds = 0;  // the frames' times summed
  double fps = 0;      // frames / seconds
  double mean_ms = 0, p50_ms = 0, p95_ms = 0, p99_ms = 0, max_ms = 0;
  size_t over_50ms = 0, over_100ms = 0;  // hitches
  double low1_fps = 0;  // 1 % low: 1000 / the mean of the slowest 1 % of frames (at least one)
};

// Nearest rank: the smallest value with at least p % of the values at or below it.
inline double Percentile(const std::vector<double>& sorted, double p) {
  if (sorted.empty()) return 0;
  const double rank = std::ceil(p / 100.0 * double(sorted.size()));
  const size_t i = rank < 1 ? 0 : std::min(sorted.size() - 1, size_t(rank) - 1);
  return sorted[i];
}

inline FrameStats ComputeFrameStats(std::vector<double> ms) {
  FrameStats s;
  ms.erase(std::remove_if(ms.begin(), ms.end(), [](double v) { return !(v > 0) || !std::isfinite(v); }), ms.end());
  if (ms.empty()) return s;
  std::sort(ms.begin(), ms.end());
  s.frames = ms.size();
  for (double v : ms) {
    s.seconds += v / 1000.0;
    s.over_50ms += v > 50.0;
    s.over_100ms += v > 100.0;
  }
  s.fps = double(s.frames) / s.seconds;
  s.mean_ms = s.seconds * 1000.0 / double(s.frames);
  s.p50_ms = Percentile(ms, 50), s.p95_ms = Percentile(ms, 95), s.p99_ms = Percentile(ms, 99);
  s.max_ms = ms.back();
  const size_t worst = std::max<size_t>(1, ms.size() / 100);
  double sum = 0;
  for (size_t i = ms.size() - worst; i < ms.size(); ++i) sum += ms[i];
  s.low1_fps = 1000.0 / (sum / double(worst));
  return s;
}

}  // namespace theft4::bench
