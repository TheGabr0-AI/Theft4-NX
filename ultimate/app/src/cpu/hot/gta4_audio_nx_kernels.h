// Theft4-NX (U22, 2026-11-19; Chansey's go-ahead for audio natives that are not bit-exact): the pure kernels of the
// inexact audio natives (gta4_audio_nx.h). Host pointers only, no guest state: tools/ultimate/test_audio_nx.cpp runs
// them on the PC against reference loops written from the PowerPC listings. Vectors through simde, which is the A57's
// own NEON on the Switch and an emulation on the PC (the same code is tested).
//
// Guest data is big-endian: every float and int16 is byte-swapped on its way in and out.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include <simde/arm/neon.h>

namespace theft4::anx {

inline float LoadBE(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  v = __builtin_bswap32(v);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
inline void StoreBE(uint8_t* p, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
inline int16_t LoadBE16(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return int16_t(__builtin_bswap16(v));
}
// A denormal (or zero) as +0, as the originals store their filter states back (the exponent test rlwinm 1,8).
inline float Flush(float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return (b & 0x7F800000u) ? f : 0.0f;
}

// Are the n bytes (a multiple of 64) of big-endian floats all +0 or -0? The sign bit of each float is bit 7 of its
// first byte: bits 7 and 39 of each little-endian 8-byte word. Stops at the first 64 bytes with another value.
inline bool RowSilent(const uint8_t* p, uint32_t n) {
  constexpr uint64_t kNoSign = ~((uint64_t(0x80) << 32) | 0x80);
  for (uint32_t i = 0; i < n; i += 64) {
    uint64_t w[8];
    std::memcpy(w, p + i, 64);
    const uint64_t any = (w[0] | w[1] | w[2] | w[3] | w[4] | w[5] | w[6] | w[7]) & kNoSign;
    if (any) return false;
  }
  return true;
}

// XAudio's channel mix (sub_8216DBB0): 256 samples, the gain of vector k of block b is g0 + k*sv + b*4*sv (four lanes:
// the four samples of the vector). Its largest |gain| over the 256 samples is at one end of the ramp: the first
// vector's lanes or the last one's (g0 + 63*sv).
inline float RampPeak(const float g0[4], const float sv[4]) {
  float peak = 0.0f;
  for (int k = 0; k < 4; ++k) {
    peak = std::fmax(peak, std::fabs(g0[k]));
    peak = std::fmax(peak, std::fabs(g0[k] + 63.0f * sv[k]));
  }
  return peak;
}

// ---------------------------------------------------------------------------------------------------------------------
// sub_828C7848: GTA IV's multichannel biquad (transposed direct form II, one stage or two of the same coefficients),
// 256 samples of each channel in place, the output times a gain; the recursion runs on the unscaled values. Per sample:
//   y = x*b0 + s1;  s1 = (x*b1 - y*a1) + s2;  s2 = x*b2 - y*a2;  (stage 2 the same on y, states t1 t2);  out = y*gain
// with the original's own fused operations (fmadds, and fmsubs after an fmuls: x*b1 - round(y*a1)).
// Here four channels at once, one a lane (the channels are independent; each lane runs its channel's serial chain in
// the original's order): per four samples the four rows are loaded, transposed, run sample by sample and stored back.
struct McCoef {
  float b0, b1, b2, a1, a2, gain;
  bool cascade;
};

// rows[4]: host pointers of the lanes' 1024-byte rows (an unused lane points at a scratch row);
// st[4][4]: each lane's s1, s2, t1, t2 (in and out).
inline void McBiquad4(uint8_t* const rows[4], float st[4][4], const McCoef& c) {
  float lane[4];
  for (int k = 0; k < 4; ++k) lane[k] = st[k][0];
  simde_float32x4_t s1 = simde_vld1q_f32(lane);
  for (int k = 0; k < 4; ++k) lane[k] = st[k][1];
  simde_float32x4_t s2 = simde_vld1q_f32(lane);
  for (int k = 0; k < 4; ++k) lane[k] = st[k][2];
  simde_float32x4_t t1 = simde_vld1q_f32(lane);
  for (int k = 0; k < 4; ++k) lane[k] = st[k][3];
  simde_float32x4_t t2 = simde_vld1q_f32(lane);
  const simde_float32x4_t b0 = simde_vdupq_n_f32(c.b0), b1 = simde_vdupq_n_f32(c.b1), b2 = simde_vdupq_n_f32(c.b2);
  const simde_float32x4_t a1 = simde_vdupq_n_f32(c.a1), a2 = simde_vdupq_n_f32(c.a2), g = simde_vdupq_n_f32(c.gain);
  auto load = [](const uint8_t* p) {
    return simde_vreinterpretq_f32_u8(simde_vrev32q_u8(simde_vld1q_u8(p)));
  };
  auto store = [](uint8_t* p, simde_float32x4_t v) {
    simde_vst1q_u8(p, simde_vrev32q_u8(simde_vreinterpretq_u8_f32(v)));
  };
  // A 4x4 transpose: rows (channels) x 4 samples <-> samples x 4 channels.
  auto transpose = [](simde_float32x4_t& r0, simde_float32x4_t& r1, simde_float32x4_t& r2, simde_float32x4_t& r3) {
    const simde_float32x4x2_t p01 = simde_vtrnq_f32(r0, r1), p23 = simde_vtrnq_f32(r2, r3);
    r0 = simde_vcombine_f32(simde_vget_low_f32(p01.val[0]), simde_vget_low_f32(p23.val[0]));
    r1 = simde_vcombine_f32(simde_vget_low_f32(p01.val[1]), simde_vget_low_f32(p23.val[1]));
    r2 = simde_vcombine_f32(simde_vget_high_f32(p01.val[0]), simde_vget_high_f32(p23.val[0]));
    r3 = simde_vcombine_f32(simde_vget_high_f32(p01.val[1]), simde_vget_high_f32(p23.val[1]));
  };
  auto stage = [&](simde_float32x4_t x, simde_float32x4_t& a, simde_float32x4_t& b) {
    const simde_float32x4_t y = simde_vfmaq_f32(a, x, b0);                                      // fmadds
    a = simde_vaddq_f32(simde_vfmaq_f32(simde_vnegq_f32(simde_vmulq_f32(y, a1)), x, b1), b);   // fmuls, fmsubs, fadds
    b = simde_vfmaq_f32(simde_vnegq_f32(simde_vmulq_f32(y, a2)), x, b2);                       // fmuls, fmsubs
    return y;
  };
  for (uint32_t off = 0; off < 1024; off += 16) {
    simde_float32x4_t v0 = load(rows[0] + off), v1 = load(rows[1] + off), v2 = load(rows[2] + off),
                      v3 = load(rows[3] + off);
    transpose(v0, v1, v2, v3);
    simde_float32x4_t* const xs[4] = {&v0, &v1, &v2, &v3};
    for (int j = 0; j < 4; ++j) {
      simde_float32x4_t y = stage(*xs[j], s1, s2);
      if (c.cascade) y = stage(y, t1, t2);
      *xs[j] = simde_vmulq_f32(y, g);
    }
    transpose(v0, v1, v2, v3);
    store(rows[0] + off, v0);
    store(rows[1] + off, v1);
    store(rows[2] + off, v2);
    store(rows[3] + off, v3);
  }
  simde_vst1q_f32(lane, s1);
  for (int k = 0; k < 4; ++k) st[k][0] = lane[k];
  simde_vst1q_f32(lane, s2);
  for (int k = 0; k < 4; ++k) st[k][1] = lane[k];
  simde_vst1q_f32(lane, t1);
  for (int k = 0; k < 4; ++k) st[k][2] = lane[k];
  simde_vst1q_f32(lane, t2);
  for (int k = 0; k < 4; ++k) st[k][3] = lane[k];
}

// ---------------------------------------------------------------------------------------------------------------------
// sub_828C3AA0: GTA IV's waveshaper, its table form (the curve form calls a guest function: the native declines it).
// Per sample: x = gain*in; x clamped (below lo -> lo_to, above hi -> hi, the original's two fsel); v = (x + bias) *
// scale; i = trunc(v); y = table[i] + (table[i+1] - table[i]) * (v - i); out = ((y - x) * mix + x) * out_gain.
struct Shaper {
  float gain, mix, out_gain, lo, bias, scale;
  double lo_to, hi;
  const uint8_t* table;  // host pointer of the big-endian float table
  int last;              // the largest i whose i+1 is still in the table
};
inline float ShapeOne(const Shaper& p, float in) {
  float x = p.gain * in;                                      // fmuls
  const double a = (x - p.lo >= 0.0f) ? double(x) : p.lo_to;  // fsubs, fsel
  const double r = (a - p.hi >= 0.0) ? p.hi : a;              // fsub, fsel
  x = float(r);                                               // frsp
  const float v = (x + p.bias) * p.scale;                     // fadds, fmuls
  int i = int(v);                                             // fctiwz
  if (i < 0) i = 0;
  if (i > p.last) i = p.last;
  const float t0 = LoadBE(p.table + 4 * i), t1 = LoadBE(p.table + 4 * (i + 1));
  const float y = std::fma(t1 - t0, v - float(i), t0);        // fsubs, fmadds
  return std::fma(y - x, p.mix, x) * p.out_gain;              // fsubs, fmadds, fmuls
}
// One 256-sample row in place. A silent row gives one constant (the curve at 0): written only when it is not 0.
// Returns true when the row was silent.
inline bool ShapeRow(const Shaper& p, uint8_t* row, bool skip_silent) {
  if (skip_silent && RowSilent(row, 1024)) {
    const float c = ShapeOne(p, 0.0f);
    if (c != 0.0f)
      for (uint32_t n = 0; n < 256; ++n) StoreBE(row + 4 * n, c);
    return true;
  }
  for (uint32_t n = 0; n < 256; ++n) StoreBE(row + 4 * n, ShapeOne(p, LoadBE(row + 4 * n)));
  return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// sub_82188C28: XAudio's 16-bit mono resampler (linear interpolation, a 32.32 fixed-point position) with a gain ramp,
// eight output samples a block. Sample n: pos = pos0 + n*step; s0, s1 the int16 at pos>>32 and the next (scaled 2^-15);
// f = (low 32 bits of pos >> 1) * 2^-31; g = g0 + n*gstep; out = (s1 - s0) * (f*g) + s0*g. The original builds each
// block's eight int16 one at a time with shifts of a vector register; here they are gathered and the arithmetic is four
// lanes wide. Inexact: the gain is g0 + n*gstep instead of the original's running sum (a block's increments added up).
// src: the host pointer of the first int16 (pos 0); out: n_out floats (a multiple of 8).
inline void Resample(const uint8_t* src, uint64_t pos0, uint64_t step, float g0, float gstep, uint8_t* out,
                     uint32_t n_out) {
  const simde_float32x4_t scale = simde_vdupq_n_f32(1.0f / 32768.0f), fscale = simde_vdupq_n_f32(1.0f / 2147483648.0f);
  const float lanes[4] = {0.0f, 1.0f, 2.0f, 3.0f};
  const simde_float32x4_t lane = simde_vld1q_f32(lanes), vg0 = simde_vdupq_n_f32(g0), vgs = simde_vdupq_n_f32(gstep);
  // U25 (the U24 console profile: this loop ~8 % of the mixer, the four positions kept in vector registers and moved to
  // the integer side for every address, eight 2-byte loads and six lane inserts): the positions in integer registers,
  // each lane's two neighbouring int16 in ONE 4-byte load, the bytes swapped and the pairs split with one vector
  // shuffle. The same integers, so the same output bits (tools/ultimate/test_audio_nx.cpp compares with the U22 form).
  const uint64_t step2 = step + step, step3 = step2 + step, step4 = step2 + step2;
  uint64_t pos = pos0;
  for (uint32_t n = 0; n < n_out; n += 4, pos += step4) {
    const uint64_t p1 = pos + step, p2 = pos + step2, p3 = pos + step3;
    uint32_t w[4];  // big-endian pairs: bytes s0hi s0lo s1hi s1lo
    std::memcpy(&w[0], src + 2 * (pos >> 32), 4);
    std::memcpy(&w[1], src + 2 * (p1 >> 32), 4);
    std::memcpy(&w[2], src + 2 * (p2 >> 32), 4);
    std::memcpy(&w[3], src + 2 * (p3 >> 32), 4);
    const uint32_t fr[4] = {uint32_t(pos) >> 1, uint32_t(p1) >> 1, uint32_t(p2) >> 1, uint32_t(p3) >> 1};
    // rev16 makes each int16 little-endian: lanes (s0, s1) of every pair; uzp splits the s0s from the s1s
    const simde_int16x8_t pairs = simde_vreinterpretq_s16_u8(simde_vrev16q_u8(simde_vld1q_u8(reinterpret_cast<const uint8_t*>(w))));
    const simde_int16x8x2_t split = simde_vuzpq_s16(pairs, pairs);
    const simde_int32x4_t a = simde_vmovl_s16(simde_vget_low_s16(split.val[0]));
    const simde_int32x4_t b = simde_vmovl_s16(simde_vget_low_s16(split.val[1]));
    const simde_float32x4_t s0 = simde_vmulq_f32(simde_vcvtq_f32_s32(a), scale);
    const simde_float32x4_t s1 = simde_vmulq_f32(simde_vcvtq_f32_s32(b), scale);
    const simde_float32x4_t f = simde_vmulq_f32(simde_vcvtq_f32_u32(simde_vld1q_u32(fr)), fscale);
    const simde_float32x4_t g = simde_vfmaq_f32(vg0, vgs, simde_vaddq_f32(lane, simde_vdupq_n_f32(float(n))));
    const simde_float32x4_t y = simde_vfmaq_f32(simde_vmulq_f32(s0, g), simde_vsubq_f32(s1, s0), simde_vmulq_f32(f, g));
    simde_vst1q_u8(out + 4 * n, simde_vrev32q_u8(simde_vreinterpretq_u8_f32(y)));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// U23: sub_828C2D28, GTA IV's voice filter: one 256-sample row in place through up to four transposed direct form II
// biquads in series, the low-pass pair (stages A, B: one set of coefficients) then the high-pass pair (C, D: another).
// Each stage as sub_828C7848's (and as the original orders it, read from its listing):
//   y = x*b0 + s1 (fmadds);  s1 = (x*b1 - round(y*a1)) + s2 (fmuls, fmsubs, fadds);  s2 = x*b2 - round(y*a2)
// The original runs the stages one after another for each sample: one long serial chain (~128 cycles a sample on the
// A57, U18's samples: 16 % of the mixer). Here the stages are a pipeline, one a NEON lane: at step t lane k runs its
// stage on sample t - k, whose input is lane k-1's output of step t-1 (lane 0 takes the row). Every lane does its own
// stage's operations in the original's order with the same single roundings (fused where the original fuses), so the
// result is the original's bit for bit: x*b1 - round(y*a1) is computed as x*b1 + round(y*(-a1)), one fused rounding as
// fmsubs's (simde's x86 vfmsq is not fused; vfmaq is, on both). Depth: 2 (one pair) or 4.
struct VfStage {
  float b0, b1, b2, a1, a2;
};
// st[k]: lane k's s1, s2 (in and out). Lanes at or past Depth are not used.
// U24 (Fast, gta4_anx_voice_fast): NOT bit-exact. U23's console profile put this loop at 11.7 % of the mixer's samples
// (VoiceFilterRow<2> 10.4 %, <4> 1.3 %); its step is one serial chain y -> fmul -> fma -> fadd -> s1 (on the A57 about
// 9 + 5 + 9 + 5 cycles). Fast sums the same terms in another order, so that s1's chain is two fused operations:
//   s1 = (x*b1 + s2) - y*a1  as fma(fma(s2, x, b1), y, -a1);   s2 = x*b2 - y*a2  as fma(x*b2, y, -a2)
// (x*b1 + s2 and x*b2 off the chain). Each state differs from the original's by its last bits (one rounding moved);
// tools/ultimate/test_audio_nx.cpp bounds the difference.
template <int Depth, bool Fast = false>
inline void VoiceFilterRow(uint8_t* row, const VfStage stage[4], float st[4][2]) {
  static_assert(Depth == 2 || Depth == 4, "one pair or two");
  constexpr uint32_t depth = Depth;
  float lane_b0[4], lane_b1[4], lane_b2[4], lane_a1[4], lane_a2[4], l1[4], l2[4];
  for (int k = 0; k < 4; ++k) {
    const VfStage& c = stage[uint32_t(k) < depth ? k : 0];
    lane_b0[k] = c.b0, lane_b1[k] = c.b1, lane_b2[k] = c.b2, lane_a1[k] = -c.a1, lane_a2[k] = -c.a2;
    l1[k] = uint32_t(k) < depth ? st[k][0] : 0.0f;
    l2[k] = uint32_t(k) < depth ? st[k][1] : 0.0f;
  }
  const simde_float32x4_t b0 = simde_vld1q_f32(lane_b0), b1 = simde_vld1q_f32(lane_b1), b2 = simde_vld1q_f32(lane_b2);
  const simde_float32x4_t na1 = simde_vld1q_f32(lane_a1), na2 = simde_vld1q_f32(lane_a2);  // -a1, -a2
  simde_float32x4_t s1 = simde_vld1q_f32(l1), s2 = simde_vld1q_f32(l2), y = simde_vdupq_n_f32(0.0f);
  float x[256 + 4], out[256 + 4];
  for (uint32_t n = 0; n < 256; ++n) x[n] = LoadBE(row + 4 * n);
  for (uint32_t n = 256; n < 260; ++n) x[n] = 0.0f;
  constexpr uint32_t last = 256 + depth - 1;  // steps 0 .. last-1
  for (uint32_t t = 0; t < last; ++t) {
    // lane 0 <- x[t], lane k <- lane k-1's y of the step before
    const simde_float32x4_t in = simde_vextq_f32(simde_vdupq_n_f32(x[t]), y, 3);
    const simde_float32x4_t yn = simde_vfmaq_f32(s1, in, b0);                                         // fmadds
    simde_float32x4_t s1n, s2n;
    if constexpr (Fast) {
      s1n = simde_vfmaq_f32(simde_vfmaq_f32(s2, in, b1), yn, na1);
      s2n = simde_vfmaq_f32(simde_vmulq_f32(in, b2), yn, na2);
    } else {
      s1n = simde_vaddq_f32(simde_vfmaq_f32(simde_vmulq_f32(yn, na1), in, b1), s2);  // fmuls fmsubs fadds
      s2n = simde_vfmaq_f32(simde_vmulq_f32(yn, na2), in, b2);                      // fmuls fmsubs
    }
    if (t + 1 >= depth && t < 256) [[likely]] {
      y = yn, s1 = s1n, s2 = s2n;  // every lane on a real sample
    } else {
      // the pipeline filling (lanes past t) or emptying (lanes whose sample is past 255): those keep their states
      uint32_t m[4];
      for (uint32_t k = 0; k < 4; ++k) m[k] = (k <= t && t - k < 256) ? 0xFFFFFFFFu : 0u;
      const simde_uint32x4_t live = simde_vld1q_u32(m);
      y = simde_vbslq_f32(live, yn, y);
      s1 = simde_vbslq_f32(live, s1n, s1);
      s2 = simde_vbslq_f32(live, s2n, s2);
    }
    if (t + 1 >= depth) out[t + 1 - depth] = simde_vgetq_lane_f32(y, Depth - 1);
  }
  for (uint32_t n = 0; n < 256; ++n) StoreBE(row + 4 * n, out[n]);
  simde_vst1q_f32(l1, s1);
  simde_vst1q_f32(l2, s2);
  for (uint32_t k = 0; k < depth; ++k) st[k][0] = l1[k], st[k][1] = l2[k];
}

// XAudio's helper sub_829939A0 (u64 -> double by its bits, truncating): the bits it leaves in r3 and the value in f1.
inline uint64_t U64ToDoubleBits(uint64_t v) {
  if (v == 0) return 0;
  const int lz = __builtin_clzll(v);
  const uint64_t m = v << lz;
  return ((m >> 11) & 0x000FFFFFFFFFFFFFull) | (uint64_t(1086 - lz) << 52);
}

}  // namespace theft4::anx
