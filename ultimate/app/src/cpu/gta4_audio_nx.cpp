// Theft4-NX (U22, 2026-11-19): the keys of GTA IV's inexact audio natives (cpu/hot/gta4_audio_nx.h) and their census.
// Every key is live: its change callback refreshes theft4::anx::g_tune, which the natives read at each call (the
// menu's Options tab, the benchmark plan's AudioNX preset). Off by default: the code before (the exact natives).
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "cpu/hot/gta4_audio_nx_tune.h"

REXCVAR_DEFINE_DOUBLE(gta4_anx_mix_floor, 0.0, "Theft4/Audio",
                      "Inexact audio: a mixer route (XAudio's channel mix sub_8216DBB0) whose gain stays under this over "
                      "its 256 samples is not mixed (0: off; 0.0001 = -80 dB, the AudioNX preset's; at most 0.001)");
REXCVAR_DEFINE_BOOL(gta4_anx_mix_silent, false, "Theft4/Audio",
                    "Inexact audio: a mixer route whose source row is all zero is not mixed (it would add +-0)");
REXCVAR_DEFINE_BOOL(gta4_anx_filter_silent, false, "Theft4/Audio",
                    "Inexact audio: the filters (828C2D28, 828C7848) and the waveshaper (828C3AA0) skip a silent row whose "
                    "states are under gta4_anx_state_floor (the states become 0)");
REXCVAR_DEFINE_DOUBLE(gta4_anx_state_floor, 1e-6, "Theft4/Audio",
                      "Inexact audio: the level under which a filter state or a reverb output sample counts as silence "
                      "(1e-6 = -120 dB; a 16-bit output's last bit is 3e-5; at most 1e-4)");
REXCVAR_DEFINE_BOOL(gta4_anx_mc_filter, false, "Theft4/Audio",
                    "Inexact audio: the multichannel biquad 828C7848 natively, four channels a NEON vector (the same "
                    "fused operations per channel)");
REXCVAR_DEFINE_BOOL(gta4_anx_shaper, false, "Theft4/Audio",
                    "Inexact audio: the waveshaper 828C3AA0's table form natively (its curve form stays the game's)");
REXCVAR_DEFINE_BOOL(gta4_anx_resampler, false, "Theft4/Audio",
                    "Inexact audio: XAudio's 16-bit mono resampler 82188C28 natively, four lanes a vector (the gain ramp "
                    "computed per sample instead of summed per block)");
REXCVAR_DEFINE_INT32(gta4_anx_reverb_idle, 0, "Theft4/Audio",
                     "Inexact audio: the reverb 828C6740 is not computed for a silent input once its output has stayed "
                     "under the floor this many frames in a row (0: off; 16 = 85 ms, the AudioNX preset's; at least 8: "
                     "the longest comb's ring)");
REXCVAR_DEFINE_BOOL(gta4_anx_voice_filter, false, "Theft4/Audio",
                    "U23: the voice filter 828C2D28 natively, its up to four biquad stages as a NEON pipeline (one lane a "
                    "stage; the original's operations, exact but for the sign of a zero)");
REXCVAR_DEFINE_BOOL(gta4_anx_voice_verify, false, "Theft4/Audio",
                    "Test: with gta4_anx_voice_filter, each call runs the pipeline and the exact native on the same "
                    "row and filter and compares their bytes (the census counts mismatches; the exact result is kept)");
REXCVAR_DEFINE_BOOL(gta4_anx_voice_fast, false, "Theft4/Audio",
                    "U24, inexact: with gta4_anx_voice_filter, each biquad stage's state sums its terms in another order "
                    "(two fused operations on the serial chain instead of four); the states differ in their last bits. "
                    "Off: the original's order, bit for bit");
REXCVAR_DEFINE_BOOL(gta4_anx_census, false, "Theft4/Audio",
                    "Diagnostic: every 10 s, the inexact audio natives' calls and skips (the log's [audio-nx] line)");

namespace theft4::anx {

Tunables g_tune;
bool g_ready = false;
std::atomic<uint64_t> g_count[kCounters];

namespace {

std::mutex g_ready_lock;

void Refresh() {
  Tunables t;
  t.mix_floor = float(std::fmin(std::fmax(REXCVAR_GET(gta4_anx_mix_floor), 0.0), 0.001));
  t.mix_silent = REXCVAR_GET(gta4_anx_mix_silent);
  t.filter_silent = REXCVAR_GET(gta4_anx_filter_silent);
  t.state_floor = float(std::fmin(std::fmax(REXCVAR_GET(gta4_anx_state_floor), 0.0), 1e-4));
  t.mc = REXCVAR_GET(gta4_anx_mc_filter);
  t.shaper = REXCVAR_GET(gta4_anx_shaper);
  t.resampler = REXCVAR_GET(gta4_anx_resampler);
  const int32_t idle = REXCVAR_GET(gta4_anx_reverb_idle);
  t.reverb_idle = idle <= 0 ? 0 : (idle < 8 ? 8 : idle);
  t.voice = REXCVAR_GET(gta4_anx_voice_filter);
  t.voice_verify = REXCVAR_GET(gta4_anx_voice_verify);
  t.voice_fast = REXCVAR_GET(gta4_anx_voice_fast);
  g_tune = t;  // a few words: a native reading them while they change sees an old or a new value of each
  REXLOG_INFO("[audio-nx] mix floor {:g}, silent routes {}, silent filters {} (state floor {:g}), multichannel filter "
              "{}, waveshaper {}, resampler {}, reverb idle {}, voice filter {} (fast chain {})",
              t.mix_floor, t.mix_silent, t.filter_silent, t.state_floor, t.mc, t.shaper, t.resampler, t.reverb_idle,
              t.voice, t.voice_fast);
}

}  // namespace

void Ready() {
  std::lock_guard<std::mutex> lock(g_ready_lock);
  if (g_ready) return;
  Refresh();
  for (const char* key : {"gta4_anx_mix_floor", "gta4_anx_mix_silent", "gta4_anx_filter_silent", "gta4_anx_state_floor",
                          "gta4_anx_mc_filter", "gta4_anx_shaper", "gta4_anx_resampler", "gta4_anx_reverb_idle",
                          "gta4_anx_voice_filter", "gta4_anx_voice_verify", "gta4_anx_voice_fast"})
    rex::cvar::RegisterChangeCallback(key, [](std::string_view, std::string_view) { Refresh(); });
  g_ready = true;
}

void Tick() {
  using Clock = std::chrono::steady_clock;
  static Clock::time_point last = Clock::now();
  static uint64_t before[kCounters] = {};
  const Clock::time_point now = Clock::now();
  const double s = std::chrono::duration<double>(now - last).count();
  if (s < 10.0) return;
  last = now;
  uint64_t d[kCounters];
  for (uint32_t i = 0; i < kCounters; ++i) {
    const uint64_t v = g_count[i].load(std::memory_order_relaxed);
    d[i] = v - before[i];
    before[i] = v;
  }
  if (!REXCVAR_GET(gta4_anx_census)) return;
  auto pct = [](uint64_t part, uint64_t whole) { return whole ? 100.0 * double(part) / double(whole) : 0.0; };
  REXLOG_INFO("[audio-nx] {:.1f} s: mix {} routes ({:.1f} % under the floor, {:.1f} % silent source); filter {} calls "
              "({:.1f} % skipped, {} native, {} verified, {} mismatched: {} under 1e-7, {} under a 16-bit step, {} more); multichannel filter {} calls, {} channels run, {} silent; waveshaper {} calls, {} rows "
              "run, {} silent; reverb {} calls ({:.1f} % skipped); resampler {} calls, {} samples; RAGE voice slots "
              "(82896E28) {} native, {} declined, {} verify mismatches, {} original-vs-original differences",
              s, d[kMixCalls], pct(d[kMixFloor], d[kMixCalls]), pct(d[kMixSilent], d[kMixCalls]), d[kBqCalls],
              pct(d[kBqSkip], d[kBqCalls]), d[kBqVoice], d[kBqVerified], d[kBqMismatch], d[kBqUlp1], d[kBqUlp4], d[kBqUlpMore], d[kMcCalls], d[kMcChannels], d[kMcSilent], d[kShCalls], d[kShRows],
              d[kShSilent], d[kRvCalls], pct(d[kRvSkip], d[kRvCalls]), d[kRsCalls], d[kRsSamples], d[kSlotsNative],
              d[kSlotsDeclined], d[kSlotsMismatch], d[kSlotsNoise]);
}

}  // namespace theft4::anx

// U25: sub_82896E28's native (cpu/hot/gta4_rage_natives.h): its verify key and counters.
REXCVAR_DEFINE_BOOL(gta4_hand_rage_slots_verify, false, "Theft4/Enhancements",
                    "Test (PC): every call of the RAGE voice-slot native (82896E28) also runs the original's form (the "
                    "voice copied, 828A0A38 on the copy, copied back) and compares the 224 bytes; the original's are "
                    "kept, a difference logs \"[hot] DIFFERENCE sub_82896E28\" (the census counts them). 828A0A38 runs twice");

namespace banjo::hand::rage_detail {
bool SlotsVerifyKey() { return REXCVAR_GET(gta4_hand_rage_slots_verify); }
void SlotsMismatch(uint32_t voice, uint32_t k, uint32_t first_byte) {
  theft4::anx::Count(theft4::anx::kSlotsMismatch);
  static std::atomic<int> logged{0};
  if (logged.fetch_add(1, std::memory_order_relaxed) < 16)
    REXLOG_WARN("[hot] DIFFERENCE sub_82896E28: voice {:08X} slot {}: {}", voice, k,
                first_byte == 0xFFFFFFFEu ? std::string("828A0A38 wrote the voice while it ran on the copy")
                                          : fmt::format("in-place bytes differ from byte {}", first_byte));
}
void SlotsNoise() { theft4::anx::Count(theft4::anx::kSlotsNoise); }
void SlotsCount(bool native) {
  theft4::anx::Count(native ? theft4::anx::kSlotsNative : theft4::anx::kSlotsDeclined);
}
}  // namespace banjo::hand::rage_detail
