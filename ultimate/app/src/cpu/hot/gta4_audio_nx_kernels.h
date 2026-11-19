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
  uint64_t pos = pos0;
  for (uint32_t n = 0; n < n_out; n += 4) {
    int32_t a[4], b[4];
    uint32_t fr[4];
    for (int k = 0; k < 4; ++k, pos += step) {
      const uint8_t* at = src + 2 * (pos >> 32);
      a[k] = LoadBE16(at);
      b[k] = LoadBE16(at + 2);
      fr[k] = uint32_t(pos) >> 1;
    }
    const simde_float32x4_t s0 = simde_vmulq_f32(simde_vcvtq_f32_s32(simde_vld1q_s32(a)), scale);
    const simde_float32x4_t s1 = simde_vmulq_f32(simde_vcvtq_f32_s32(simde_vld1q_s32(b)), scale);
    const simde_float32x4_t f = simde_vmulq_f32(simde_vcvtq_f32_u32(simde_vld1q_u32(fr)), fscale);
    const simde_float32x4_t g = simde_vfmaq_f32(vg0, vgs, simde_vaddq_f32(lane, simde_vdupq_n_f32(float(n))));
    const simde_float32x4_t y = simde_vfmaq_f32(simde_vmulq_f32(s0, g), simde_vsubq_f32(s1, s0), simde_vmulq_f32(f, g));
    simde_vst1q_u8(out + 4 * n, simde_vrev32q_u8(simde_vreinterpretq_u8_f32(y)));
  }
}

// XAudio's helper sub_829939A0 (u64 -> double by its bits, truncating): the bits it leaves in r3 and the value in f1.
inline uint64_t U64ToDoubleBits(uint64_t v) {
  if (v == 0) return 0;
  const int lz = __builtin_clzll(v);
  const uint64_t m = v << lz;
  return ((m >> 11) & 0x000FFFFFFFFFFFFFull) | (uint64_t(1086 - lz) << 52);
}

}  // namespace theft4::anx
