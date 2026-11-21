// Theft4-NX (U22, 2026-11-19): the inexact audio natives' keys and census (gta4_audio_nx.h, gta4_audio_nx.cpp).
// Plain globals, refreshed by the keys' change callbacks: a native reads one word per call, and a key set from the
// menu or the benchmark plan (gta4_debug_options.cpp's AudioNX preset) takes effect at the next call.
#pragma once

#include <atomic>
#include <cstdint>

namespace theft4::anx {

struct Tunables {
  float mix_floor = 0.0f;      // gta4_anx_mix_floor (0: off)
  bool mix_silent = false;     // gta4_anx_mix_silent
  bool filter_silent = false;  // gta4_anx_filter_silent
  float state_floor = 1e-6f;   // gta4_anx_state_floor
  bool mc = false;             // gta4_anx_mc_filter
  bool shaper = false;         // gta4_anx_shaper
  bool resampler = false;      // gta4_anx_resampler
  int reverb_idle = 0;         // gta4_anx_reverb_idle (frames; 0: off)
  bool voice = false;          // gta4_anx_voice_filter (U23)
  bool voice_verify = false;   // gta4_anx_voice_verify (U23, PC tests)
  bool voice_fast = false;     // gta4_anx_voice_fast (U24: the voice filter's shorter chain, not bit-exact)
};
extern Tunables g_tune;
extern bool g_ready;
void Ready();  // the keys read and their change callbacks registered (once)

[[gnu::always_inline]] inline const Tunables& Tune() {
  if (!g_ready) [[unlikely]] Ready();
  return g_tune;
}

// The census (the 10 s "[audio-nx]" line with gta4_anx_census): calls and skips per native.
enum Counter : uint32_t {
  kMixCalls, kMixFloor, kMixSilent,
  kBqCalls, kBqSkip, kBqVoice, kBqVerified, kBqMismatch, kBqUlp1, kBqUlp4, kBqUlpMore,
  kMcCalls, kMcChannels, kMcSilent,
  kShCalls, kShRows, kShSilent,
  kRvCalls, kRvSkip,
  kRsCalls, kRsSamples,
  kSlotsNative, kSlotsDeclined, kSlotsMismatch, kSlotsNoise,  // U25: sub_82896E28's native (gta4_rage_natives.h)
  kCounters
};
extern std::atomic<uint64_t> g_count[kCounters];
void Tick();  // the report when 10 s have passed (called every 4096 mix calls)
// U25 (the mixer's U24 console profile: ~6 % of its samples on these counters' ldxr/stxr loops, census on or off): a
// relaxed load and store, no read-modify-write. The counters are the census's (a count lost when two threads add at
// once only changes a diagnostic figure); nothing the audio computes reads them.
[[gnu::always_inline]] inline void Count(Counter c, uint64_t n = 1) {
  const uint64_t before = g_count[c].load(std::memory_order_relaxed);
  g_count[c].store(before + n, std::memory_order_relaxed);
  if (c == kMixCalls && (before & 4095u) == 4095u) [[unlikely]] Tick();
}

}  // namespace theft4::anx
