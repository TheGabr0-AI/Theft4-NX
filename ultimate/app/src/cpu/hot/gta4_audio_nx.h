// Theft4-NX (U22, 2026-11-19): GTA IV's INEXACT audio natives (Chansey's go-ahead: "not necessarily bit-exact", a
// slight loss of quality allowed; blur-nx's blur_hand_natives_audio.h and blur_nx_mix.cpp are the model). Included by
// banjo_hand_natives.h inside namespace banjo::hand, after the exact natives (wrapped in namespace exact).
//
// The rules (blur-nx's, for inexact audio):
//   - They may change the SAMPLES they compute (fused or reordered float operations, work below an inaudible floor not
//     done); never the state the game reads back as bookkeeping (positions, counts, flags, coefficients' "last
//     frequency" words), which they write as the originals do.
//   - Each has its own key (gta4_anx_*, gta4_audio_nx.cpp), off by default and LIVE: the benchmark plan's AudioNX
//     preset turns them on and off in one session for an A/B in the same place. Off, the code before runs.
//   - They decline in the guard's logged forms (only the running form, banjo::hot::Fast, takes the shortcut): the guard
//     compares the generated copy with the original. A PC run with the guard on logs differences for the calls it
//     compares with the running form; run the A/B with banjo_hot_guard_calls = 0 and banjo_hot_guard_period = 0.
//   - Floors: a gain under gta4_anx_mix_floor (1e-4 = -80 dB in the AudioNX preset), a sample or filter state under
//     gta4_anx_state_floor (1e-6 = -120 dB; a 16-bit output's last bit is 3e-5).
//
// The natives (the PowerPC read from the generated code's listing, tools/renut-gta4/asm.py; docs/switch-port/23):
//   1. 8216DBB0 XAudio channel mix:   a route whose gain ramp stays under the floor is not mixed (mix_floor);
//   2.                                 a silent source row is not mixed (mix_silent);
//   3. 828C2D28 voice filter (2 biquad pairs): a silent row whose filter states are under the floor: states zeroed,
//      nothing computed (filter_silent);
//   4. 828C7848 multichannel biquad:  four channels a vector (NEON lanes) instead of one serial chain each (mc);
//   5.                                 a silent channel with its states under the floor is skipped (filter_silent);
//   6. 828C3AA0 waveshaper:            the table form natively (shaper);
//   7.                                 a silent row: one constant (shaper + filter_silent);
//   8. 828C6740 reverb:                skipped while its input is silent and its output has stayed under the floor
//                                      for gta4_anx_reverb_idle frames in a row (its tail has died away);
//   9. 82188C28 16-bit resampler:      the samples gathered and interpolated four lanes wide (resampler).
// (10. is not code: audio_speaker_config = 1, the game's own stereo mix instead of 5.1 folded by the port.)
#pragma once

#include <type_traits>

#include "cpu/hot/gta4_audio_nx_kernels.h"
#include "cpu/hot/gta4_audio_nx_tune.h"

namespace anx_detail {

template <class S>
inline constexpr bool kRunning = std::is_same_v<S, ::banjo::hot::Fast>;

using ::theft4::anx::Tune;
[[gnu::always_inline]] inline uint32_t L32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void S32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline uint8_t L8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline float LF(uint8_t* base, uint32_t a) {
  return ::theft4::anx::LoadBE(::banjo::hot::Raw(base, a));
}
[[gnu::always_inline]] inline void SF(uint8_t* base, uint32_t a, float f) {
  ::theft4::anx::StoreBE(::banjo::hot::Raw(base, a), f);
}
[[gnu::always_inline]] inline double LD(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  v = __builtin_bswap64(v);
  double d;
  std::memcpy(&d, &v, 8);
  return d;
}
// The audio buffer object's descriptor (sub_82168520: the header 8 bytes before it): its channel count (the byte at
// header + 21) and its sample rows (the word at header + 28; 1024 bytes a channel). false: no buffer.
[[gnu::always_inline]] inline bool Buffer(uint8_t* base, uint32_t buffer, uint32_t& channels, uint32_t& rows) {
  if (buffer < 8u || buffer > 0xFFFFF000u) return false;
  const uint32_t header = buffer - 8u;
  channels = L8(base, header + 21);
  rows = L32(base, header + 28);
  return channels <= 8 && (channels == 0 || detail::Straight(rows, 1024u * channels));
}
[[gnu::always_inline]] inline bool Under(float v, float floor) { return std::fabs(v) < floor; }

}  // namespace anx_detail

// ---------------------------------------------------------------------------------------------------------------------
// 3. sub_828C2D28 (the voice filter, gta4_biquad_native.inc's exact native in namespace exact): r3 the filter, r4 the
// buffer, one channel of 256 samples in place. The low-pass pair is on when +80 < 23900, the high-pass pair when +76 is
// not 0; their states are +24..+36 and +60..+72 (zeroed first when +100 / +101 is set); +88 / +84 hold the frequencies
// the coefficients were made for. The shortcut: no coefficient to make again (+88 == +80, +84 == +76), the row silent
// and every state of an active pair under the floor (or about to be zeroed). Then the output is under the floor: the
// row stays as it is (zeros), the active pairs' states become 0, the inactive pair's are written back flushed (as the
// original writes all eight), +100 / +101 = the pairs' "off" flags, r3 = 0.
namespace n_rage_biquad {
// U23 (gta4_anx_voice_filter): the same preconditions (coefficients up to date), the row neither overlapping the filter
// nor silent-skipped: the active stages through theft4::anx::VoiceFilterRow (a NEON pipeline, one lane a stage), then
// what the original's epilogue writes: the eight states flushed (+24..+36, +60..+72; an inactive pair's as they were),
// +100 / +101 the pairs' "off" flags, r3 = 0. A pair whose flag (+100 / +101) is set starts from f31's 0 (0x82000BFC).
template <class S>
inline bool VoicePipeline(PPCContext& __restrict ctx, uint8_t* base, uint32_t self, uint32_t rows, bool lpf, bool hpf) {
  using namespace anx_detail;
  if (uint64_t(rows) < uint64_t(self) + 104u && uint64_t(self) < uint64_t(rows) + 1024u) return false;
  const float zero = LF(base, 0x82000BFCu);
  float lp[4], hp[4];
  for (uint32_t k = 0; k < 4; ++k) {
    lp[k] = LF(base, self + 24 + 4 * k);
    hp[k] = LF(base, self + 60 + 4 * k);
  }
  if (lpf && L8(base, self + 100)) lp[0] = lp[1] = lp[2] = lp[3] = zero;
  if (hpf && L8(base, self + 101)) hp[0] = hp[1] = hp[2] = hp[3] = zero;
  const ::theft4::anx::VfStage cl{LF(base, self + 4), LF(base, self + 8), LF(base, self + 12), LF(base, self + 16),
                                  LF(base, self + 20)};
  const ::theft4::anx::VfStage ch{LF(base, self + 40), LF(base, self + 44), LF(base, self + 48), LF(base, self + 52),
                                  LF(base, self + 56)};
  // the lanes in the original's order: the low-pass pair's two stages (states 24/28 then 32/36), then the high-pass's
  ::theft4::anx::VfStage stage[4];
  float st[4][2];
  int n = 0;
  if (lpf) {
    stage[n] = cl, st[n][0] = lp[0], st[n][1] = lp[1], ++n;
    stage[n] = cl, st[n][0] = lp[2], st[n][1] = lp[3], ++n;
  }
  if (hpf) {
    stage[n] = ch, st[n][0] = hp[0], st[n][1] = hp[1], ++n;
    stage[n] = ch, st[n][0] = hp[2], st[n][1] = hp[3], ++n;
  }
  uint8_t* const row = ::banjo::hot::Raw(base, rows);
  if (::theft4::anx::g_tune.voice_fast) {  // U24 (gta4_anx_voice_fast): the shorter chain, not bit-exact
    if (n == 4)
      ::theft4::anx::VoiceFilterRow<4, true>(row, stage, st);
    else
      ::theft4::anx::VoiceFilterRow<2, true>(row, stage, st);
  } else if (n == 4) {
    ::theft4::anx::VoiceFilterRow<4>(row, stage, st);
  } else {
    ::theft4::anx::VoiceFilterRow<2>(row, stage, st);
  }
  n = 0;
  if (lpf) {
    lp[0] = st[n][0], lp[1] = st[n][1], ++n;
    lp[2] = st[n][0], lp[3] = st[n][1], ++n;
  }
  if (hpf) {
    hp[0] = st[n][0], hp[1] = st[n][1], ++n;
    hp[2] = st[n][0], hp[3] = st[n][1], ++n;
  }
  for (uint32_t k = 0; k < 4; ++k) {
    SF(base, self + 24 + 4 * k, ::theft4::anx::Flush(lp[k]));
    SF(base, self + 60 + 4 * k, ::theft4::anx::Flush(hp[k]));
  }
  *::banjo::hot::Raw(base, self + 100) = lpf ? 0 : 1;
  *::banjo::hot::Raw(base, self + 101) = hpf ? 0 : 1;
  ::banjo::hot::Card(base, self + 24, 80);
  ::banjo::hot::Card(base, rows, 1024);
  ::theft4::anx::Count(::theft4::anx::kBqVoice);
  ctx.r3.u64 = 0;
  return true;
}

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace anx_detail;
  const auto& t = Tune();
  if (kRunning<S> && (t.filter_silent || t.voice) && On(kRageBiquad)) {
    const uint32_t self = ctx.r3.u32;
    uint32_t channels = 0, rows = 0;
    if (self > 0x1000u && self < 0xFFFFF000u && Buffer(base, ctx.r4.u32, channels, rows) && channels != 0) {
      const bool lpf = L32(base, self + 80) < 23900u, hpf = L32(base, self + 76) != 0u;
      if ((lpf || hpf) && L32(base, self + 88) == L32(base, self + 80) && L32(base, self + 84) == L32(base, self + 76)) {
        ::theft4::anx::Count(::theft4::anx::kBqCalls);
        auto quiet = [&](bool on, uint32_t states, uint32_t reset) {
          if (!on || L8(base, self + reset)) return true;
          for (uint32_t k = 0; k < 4; ++k)
            if (!Under(LF(base, self + states + 4 * k), t.state_floor)) return false;
          return true;
        };
        if (t.filter_silent && quiet(lpf, 24, 100) && quiet(hpf, 60, 101) &&
            ::theft4::anx::RowSilent(::banjo::hot::Raw(base, rows), 1024)) {
          for (uint32_t k = 0; k < 4; ++k) {
            SF(base, self + 24 + 4 * k, lpf ? 0.0f : ::theft4::anx::Flush(LF(base, self + 24 + 4 * k)));
            SF(base, self + 60 + 4 * k, hpf ? 0.0f : ::theft4::anx::Flush(LF(base, self + 60 + 4 * k)));
          }
          *::banjo::hot::Raw(base, self + 100) = lpf ? 0 : 1;
          *::banjo::hot::Raw(base, self + 101) = hpf ? 0 : 1;
          ::banjo::hot::Card(base, self + 24, 80);
          ::theft4::anx::Count(::theft4::anx::kBqSkip);
          ctx.r3.u64 = 0;
          return true;
        }
        if (t.voice && t.voice_verify) {
          // the PC's in-game proof: the pipeline's bytes against the exact native's, from the same start
          uint8_t row0[1024], obj0[104], row1[1024], obj1[104];
          std::memcpy(row0, ::banjo::hot::Raw(base, rows), 1024);
          std::memcpy(obj0, ::banjo::hot::Raw(base, self), 104);
          const auto r3 = ctx.r3, r4 = ctx.r4;  // the pipeline returns r3 = 0: the exact native needs the arguments
          if (VoicePipeline<S>(ctx, base, self, rows, lpf, hpf)) {
            ctx.r3 = r3, ctx.r4 = r4;
            std::memcpy(row1, ::banjo::hot::Raw(base, rows), 1024);
            std::memcpy(obj1, ::banjo::hot::Raw(base, self), 104);
            std::memcpy(::banjo::hot::Raw(base, rows), row0, 1024);
            std::memcpy(::banjo::hot::Raw(base, self), obj0, 104);
            if (!n_rage_biquad_exact::Native<C, S>(ctx, base, s)) return false;  // the original runs from the start
            const bool same = std::memcmp(row1, ::banjo::hot::Raw(base, rows), 1024) == 0 &&
                              std::memcmp(obj1 + 24, ::banjo::hot::Raw(base, self + 24), 80) == 0;
            ::theft4::anx::Count(same ? ::theft4::anx::kBqVerified : ::theft4::anx::kBqMismatch);
            if (!same) {
              // the largest absolute difference over the row and the eight states (a 16-bit step is 3.05e-5)
              auto ulp = [](const uint8_t* a, const uint8_t* b) {
                return double(std::fabs(::theft4::anx::LoadBE(a) - ::theft4::anx::LoadBE(b)));
              };
              double worst = 0;
              for (int i = 0; i < 1024; i += 4) worst = std::max(worst, ulp(row1 + i, ::banjo::hot::Raw(base, rows) + i));
              for (int i = 24; i < 76; i += 4)
                if (i < 40 || i >= 60) worst = std::max(worst, ulp(obj1 + i, ::banjo::hot::Raw(base, self) + i));
              ::theft4::anx::Count(worst < 1e-7 ? ::theft4::anx::kBqUlp1 : worst < 3.05e-5 ? ::theft4::anx::kBqUlp4
                                                                                           : ::theft4::anx::kBqUlpMore);
              static std::atomic<double> g_worst{0};
              if (worst > g_worst.load(std::memory_order_relaxed)) {
                g_worst.store(worst, std::memory_order_relaxed);
                REXLOG_WARN("[audio-nx] voice filter: a new largest difference from the exact native, {:.3g}", worst);
              }
              static std::atomic<int> logged{0};
              if (logged.fetch_add(1, std::memory_order_relaxed) < 8) {
                int rb = -1, ob = -1;
                for (int i = 0; i < 1024 && rb < 0; ++i) rb = row1[i] != ::banjo::hot::Raw(base, rows)[i] ? i : -1;
                for (int i = 24; i < 104 && ob < 0; ++i) ob = obj1[i] != ::banjo::hot::Raw(base, self)[i] ? i : -1;
                const int rw = rb < 0 ? 0 : rb & ~3, ow = ob < 0 ? 24 : ob & ~3;
                REXLOG_WARN("[audio-nx] voice filter mismatch: lpf {} hpf {} flags {} {}; row byte {} (pipeline {:g} exact "
                            "{:g}, in {:g}); filter byte {} (pipeline {:g} exact {:g}, before {:g})",
                            lpf, hpf, obj0[100], obj0[101], rb, ::theft4::anx::LoadBE(row1 + rw),
                            ::theft4::anx::LoadBE(::banjo::hot::Raw(base, rows) + rw), ::theft4::anx::LoadBE(row0 + rw),
                            ob, ::theft4::anx::LoadBE(obj1 + ow), ::theft4::anx::LoadBE(::banjo::hot::Raw(base, self) + ow),
                            ::theft4::anx::LoadBE(obj0 + ow));
              }
            }
            return true;
          }
        } else if (t.voice && VoicePipeline<S>(ctx, base, self, rows, lpf, hpf)) {
          return true;
        }
      }
    }
  }
  return n_rage_biquad_exact::Native<C, S>(ctx, base, s);
}
}  // namespace n_rage_biquad

// ---------------------------------------------------------------------------------------------------------------------
// 8. sub_828C6740 (the reverb, gta4_reverb_native.inc's exact native): r3 the reverb, r4 the buffer, the channels of
// mask +78 in place (out = in * dry + the comb / allpass network's output). Each reverb gets a count of the frames in a
// row whose every enabled channel came out under the floor; once it reaches gta4_anx_reverb_idle (the longest comb is
// 1616 samples: 8 frames of 256 hold its whole ring) a frame whose enabled channels are all silent is not computed: the
// output would be under the floor (the rows stay zero) and the rings and indices are left as they are (what remains in
// them is under the floor). The counts: a small table by the reverb's address (a collision costs a count, not a sound).
namespace anx_detail {
struct ReverbSlot {
  uint32_t self;
  uint32_t idle;
};
inline ReverbSlot g_reverb[64];
inline bool RowsQuiet(uint8_t* base, uint32_t rows, uint32_t channels, uint32_t mask, float floor, bool exact_zero) {
  for (uint32_t c = 0; c < channels; ++c) {
    if (!((mask >> c) & 1u)) continue;
    const uint8_t* row = ::banjo::hot::Raw(base, rows + 1024u * c);
    if (exact_zero) {
      if (!::theft4::anx::RowSilent(row, 1024)) return false;
    } else {
      for (uint32_t n = 0; n < 256; ++n)
        if (!Under(::theft4::anx::LoadBE(row + 4 * n), floor)) return false;
    }
  }
  return true;
}
}  // namespace anx_detail
namespace n_rage_reverb {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace anx_detail;
  const auto& t = Tune();
  if (!kRunning<S> || t.reverb_idle <= 0 || !On(kRageReverb)) return n_rage_reverb_exact::Native<C, S>(ctx, base, s);
  const uint32_t self = ctx.r3.u32;
  uint32_t channels = 0, rows = 0;
  if (self < 0x1000u || self > 0xFFFFF000u || !Buffer(base, ctx.r4.u32, channels, rows) || channels == 0)
    return n_rage_reverb_exact::Native<C, S>(ctx, base, s);
  const uint32_t mask = L8(base, self + 78);
  ReverbSlot& slot = g_reverb[(self >> 4) & 63u];
  if (slot.self != self) slot = {self, 0};
  ::theft4::anx::Count(::theft4::anx::kRvCalls);
  if (slot.idle >= uint32_t(t.reverb_idle) && RowsQuiet(base, rows, channels, mask, 0.0f, true)) {
    ::theft4::anx::Count(::theft4::anx::kRvSkip);
    ctx.r3.u64 = 0;
    return true;
  }
  if (!n_rage_reverb_exact::Native<C, S>(ctx, base, s)) {
    slot.idle = 0;  // the copy runs: its output is not seen
    return false;
  }
  slot.idle = RowsQuiet(base, rows, channels, mask, t.state_floor * 10.0f, false) ? slot.idle + 1 : 0;
  return true;
}
}  // namespace n_rage_reverb

// ---------------------------------------------------------------------------------------------------------------------
// 4-5. sub_828C7848 (the multichannel biquad): r3 the filter, r4 the buffer. +68 set: nothing (r3 = 0). The channels of
// mask +74 (of the buffer's count), each with its states at word j of the arrays +32, +36 (stage 1) and +40, +44
// (stage 2), j counting the enabled channels; coefficients +12..+28 (b0 b1 b2 a1 a2), the output gain +60, +75 set: two
// stages. The states are stored back flushed (a denormal as 0), stage 2's too when only one stage runs. Declines (the
// copy runs): more than 8 channels, a range that is not one stretch, a state array overlapping the rows.
namespace n_gta4_filter_mc {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace anx_detail;
  const auto& t = Tune();
  if (!kRunning<S> || !t.mc) return false;
  const uint32_t self = ctx.r3.u32;
  if (self < 0x1000u || self > 0xFFFFF000u) return false;
  if (L8(base, self + 68) != 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  uint32_t channels = 0, rows = 0;
  if (!Buffer(base, ctx.r4.u32, channels, rows)) return false;
  const uint32_t mask = L8(base, self + 74);
  uint32_t on[8], n_on = 0;
  for (uint32_t c = 0; c < channels; ++c)
    if ((mask >> c) & 1u) on[n_on++] = c;
  if (n_on == 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  uint32_t arr[4];
  for (uint32_t k = 0; k < 4; ++k) {
    arr[k] = L32(base, self + 32 + 4 * k);
    if (!detail::Straight(arr[k], 4 * n_on) ||
        (uint64_t(arr[k]) < uint64_t(rows) + 1024u * channels && uint64_t(rows) < uint64_t(arr[k]) + 4 * n_on))
      return false;
  }
  ::theft4::anx::McCoef c{LF(base, self + 12), LF(base, self + 16), LF(base, self + 20), LF(base, self + 24),
                          LF(base, self + 28), LF(base, self + 60), L8(base, self + 75) != 0};
  ::theft4::anx::Count(::theft4::anx::kMcCalls);
  float st[8][4];
  for (uint32_t j = 0; j < n_on; ++j)
    for (uint32_t k = 0; k < 4; ++k) st[j][k] = LF(base, arr[k] + 4 * j);
  // Lanes: the enabled channels that are not skipped, four at a time.
  uint32_t lane_ch[8], n_lanes = 0;
  for (uint32_t j = 0; j < n_on; ++j) {
    if (t.filter_silent) {
      bool quiet = Under(st[j][0], t.state_floor) && Under(st[j][1], t.state_floor) &&
                   (!c.cascade || (Under(st[j][2], t.state_floor) && Under(st[j][3], t.state_floor)));
      if (quiet && ::theft4::anx::RowSilent(::banjo::hot::Raw(base, rows + 1024u * on[j]), 1024)) {
        st[j][0] = st[j][1] = 0.0f;
        if (c.cascade) st[j][2] = st[j][3] = 0.0f;
        ::theft4::anx::Count(::theft4::anx::kMcSilent);
        continue;
      }
    }
    lane_ch[n_lanes++] = j;
  }
  alignas(16) uint8_t scratch[1024];
  for (uint32_t first = 0; first < n_lanes; first += 4) {
    uint8_t* lanes_rows[4];
    float lst[4][4] = {};
    std::memset(scratch, 0, sizeof(scratch));
    for (uint32_t k = 0; k < 4; ++k) {
      if (first + k < n_lanes) {
        const uint32_t j = lane_ch[first + k];
        lanes_rows[k] = ::banjo::hot::Raw(base, rows + 1024u * on[j]);
        std::memcpy(lst[k], st[j], sizeof(lst[k]));
      } else {
        lanes_rows[k] = scratch;
      }
    }
    ::theft4::anx::McBiquad4(lanes_rows, lst, c);
    for (uint32_t k = 0; k < 4 && first + k < n_lanes; ++k) {
      const uint32_t j = lane_ch[first + k];
      st[j][0] = lst[k][0];
      st[j][1] = lst[k][1];
      if (c.cascade) {
        st[j][2] = lst[k][2];
        st[j][3] = lst[k][3];
      }
      ::banjo::hot::Card(base, rows + 1024u * on[j], 1024);
    }
  }
  ::theft4::anx::Count(::theft4::anx::kMcChannels, n_lanes);
  for (uint32_t j = 0; j < n_on; ++j)
    for (uint32_t k = 0; k < 4; ++k) SF(base, arr[k] + 4 * j, ::theft4::anx::Flush(st[j][k]));
  for (uint32_t k = 0; k < 4; ++k) ::banjo::hot::Card(base, arr[k], 4 * n_on);
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_gta4_filter_mc

// ---------------------------------------------------------------------------------------------------------------------
// 6-7. sub_828C3AA0 (the waveshaper): r3 the shaper, r4 the buffer. +29 set: nothing (r3 = 0). The channels of mask +46,
// row k at the buffer's rows + 1024 k. Its constants are the image's (read once, checked): lo 0x820AE4E0, lo_to
// 0x820026C0 (double), hi 0x820AE500 (double), bias 0x82000A20, scale 0x820026C8. Declines: the curve form (+852 set
// and +40 not 0: a guest function per sample), a table index that could leave the 201 words from +48.
namespace n_gta4_shaper {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace anx_detail;
  const auto& t = Tune();
  if (!kRunning<S> || !t.shaper) return false;
  const uint32_t self = ctx.r3.u32;
  if (self < 0x1000u || self > 0xFFFFF000u - 1024u || !detail::Straight(self, 856)) return false;
  if (L8(base, self + 29) != 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  uint32_t channels = 0, rows = 0;
  if (!Buffer(base, ctx.r4.u32, channels, rows)) return false;
  if (channels == 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  if (L8(base, self + 852) != 0 && L32(base, self + 40) != 0) return false;
  ::theft4::anx::Shaper p{};
  p.gain = LF(base, self + 32);
  p.mix = LF(base, self + 20);
  p.out_gain = LF(base, self + 36);
  p.lo = LF(base, 0x820AE4E0u);
  p.lo_to = LD(base, 0x820026C0u);
  p.hi = LD(base, 0x820AE500u);
  p.bias = LF(base, 0x82000A20u);
  p.scale = LF(base, 0x820026C8u);
  p.table = ::banjo::hot::Raw(base, self + 48);
  p.last = 199;  // words +48 .. +848: index 199 and its neighbour 200
  const double top = (std::fmax(p.hi, double(p.lo)) + double(p.bias)) * double(p.scale);
  if (!(top >= 0.0) || top >= 200.0 || !(double(p.lo_to) + p.bias >= 0.0)) return false;
  const uint32_t mask = L8(base, self + 46);
  ::theft4::anx::Count(::theft4::anx::kShCalls);
  for (uint32_t c = 0; c < channels; ++c) {
    if (!((mask >> c) & 1u)) continue;
    const bool silent = ::theft4::anx::ShapeRow(p, ::banjo::hot::Raw(base, rows + 1024u * c), t.filter_silent);
    ::banjo::hot::Card(base, rows + 1024u * c, 1024);
    ::theft4::anx::Count(silent ? ::theft4::anx::kShSilent : ::theft4::anx::kShRows);
  }
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_gta4_shaper

// ---------------------------------------------------------------------------------------------------------------------
// 9. sub_82188C28 (XAudio's 16-bit mono resampler): r3 the source (int16 at the voice's position), r5 the output floats,
// r6 the count, r7 the voice's resampler state. Its bookkeeping as the original's:
//   +36 = +40 (the gain ramp's end becomes its start); gstep = (+40 - +36) / count (single);
//   pos0 = trunc(+48 * 2^32), step = trunc(+44 * 2^32); blocks of 8 outputs, at least one (a do-while);
//   the source pointer advanced by 2 * (pos >> 32) and pos kept in its low 32 bits;
//   +8 = min((end - +0) / (2 * channels(+13)), +4); +28 = min((out_end - +20) / 4, +24);
//   +48 = float(double(pos low 32 bits, by sub_829939A0's bits) * 2^-32); r3 and f1 as sub_829939A0 leaves them.
// The image's constants are checked once (2^32, 8.0, the lane tables {0,1,2,3} {4,5,6,7}, 2^-32): any other and the
// native stays off.
namespace anx_detail {
inline int g_resampler_constants = 0;  // 0 not checked, 1 as expected, 2 not
inline bool ResamplerConstants(uint8_t* base) {
  if (g_resampler_constants == 0) {
    bool ok = LD(base, 0x820AE588u) == 4294967296.0 && LF(base, 0x820A79BCu) == 8.0f &&
              LD(base, 0x820AE580u) == 1.0 / 4294967296.0;
    for (uint32_t k = 0; k < 8; ++k) ok = ok && LF(base, 0x820AE480u + 4 * k) == float(k);
    g_resampler_constants = ok ? 1 : 2;
  }
  return g_resampler_constants == 1;
}
}  // namespace anx_detail
namespace n_gta4_resampler {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace anx_detail;
  const auto& t = Tune();
  if (!kRunning<S> || !t.resampler || !ResamplerConstants(base)) return false;
  const uint32_t src = ctx.r3.u32, out = ctx.r5.u32, st = ctx.r7.u32;
  const int32_t count = ctx.r6.s32;
  if (st < 0x1000u || st > 0xFFFFF000u || !detail::Straight(st, 52)) return false;
  const uint32_t ch2 = 2u * L8(base, st + 13);
  if (ch2 == 0 || count > 65536 || (out & 15u)) return false;
  const uint32_t blocks = count > 0 ? (uint32_t(count) + 7u) / 8u : 1u, n_out = 8u * blocks;
  const double two32 = 4294967296.0;
  const double fpos = double(LF(base, st + 48)) * two32, fstep = double(LF(base, st + 44)) * two32;
  if (!(fpos >= 0.0 && fpos < 9.0e18 && fstep >= 0.0 && fstep < 1.0e15)) return false;  // fctidz's range
  const uint64_t pos0 = uint64_t(fpos), step = uint64_t(fstep);
  const uint64_t pos_end = pos0 + uint64_t(n_out) * step;
  const uint64_t last_index = ((pos_end - step) >> 32) + 1u;  // the s1 of the last output
  if (last_index > 0x7FFFFFFFull || !detail::Straight(src, uint32_t(2u * last_index + 2u)) ||
      !detail::Straight(out, 4u * n_out) || (uint64_t(out) < uint64_t(st) + 52 && uint64_t(st) < uint64_t(out) + 4u * n_out))
    return false;
  ::theft4::anx::Count(::theft4::anx::kRsCalls);
  ::theft4::anx::Count(::theft4::anx::kRsSamples, n_out);
  const float g0 = LF(base, st + 36), g1 = LF(base, st + 40);
  SF(base, st + 36, g1);
  const float gstep = (g1 - g0) / float(double(count));  // fsubs, fcfid + frsp, fdivs
  ::theft4::anx::Resample(::banjo::hot::Raw(base, src), pos0, step, g0, gstep, ::banjo::hot::Raw(base, out), n_out);
  ::banjo::hot::Card(base, out, 4u * n_out);
  const uint32_t src_end = src + 2u * uint32_t(pos_end >> 32);
  const uint32_t frames = (src_end - L32(base, st + 0)) / ch2, limit = L32(base, st + 4);
  S32(base, st + 8, frames < limit ? frames : limit);
  const uint32_t q = (out + 4u * n_out - L32(base, st + 20)) >> 2, cap = L32(base, st + 24);
  S32(base, st + 28, q < cap ? q : cap);
  const uint64_t bits = ::theft4::anx::U64ToDoubleBits(uint64_t(uint32_t(pos_end)));
  double d;
  std::memcpy(&d, &bits, 8);
  SF(base, st + 48, float(d * (1.0 / two32)));
  ::banjo::hot::Card(base, st, 52);
  ctx.r3.u64 = bits;
  ctx.f1.f64 = d;
  return true;
}
}  // namespace n_gta4_resampler
