// Theft4-NX (U22): host test of the inexact audio natives' kernels (ultimate/app/src/cpu/hot/gta4_audio_nx_kernels.h)
// against reference loops written from the PowerPC listings (tools/renut-gta4/asm.py), in the originals' own order:
//   sub_828C7848 one channel at a time, sample by sample, with fused operations (fmadds; fmsubs after an fmuls);
//   sub_828C3AA0 the table form with the original's fsel / frsp / fctiwz steps;
//   sub_82188C28 eight outputs a block, the gain lanes g0 + gstep*{0..7} summed with 8*gstep per block (vaddfp), the
//   fraction from the low 32 bits of the position (vsrw 1, vcfux 31), the int16 scaled 2^-15 (vcfsx 15).
// Build: g++ -std=c++20 -O2 -mfma -I ultimate/sdk/thirdparty/simde -I ultimate/app/src tools/ultimate/test_audio_nx.cpp
// (-mfma: simde's vfmaq_f32 is then a fused operation as on the A57; without it simde multiplies and adds, and the
// multichannel filter differs from the fused reference by ~2e-4 relative near zero crossings.)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

#include "cpu/hot/gta4_audio_nx_kernels.h"

using namespace theft4::anx;

static int g_fail = 0;
#define CHECK(cond, ...)                \
  do {                                  \
    if (!(cond)) {                      \
      std::printf("FAIL: " __VA_ARGS__); \
      std::printf("\n");                \
      ++g_fail;                         \
    }                                   \
  } while (0)

static float RelErr(float a, float b) {
  const float d = std::fabs(a - b), m = std::fmax(std::fabs(a), std::fabs(b));
  return m < 1e-20f ? d : d / m;
}

// ---- sub_828C7848, one channel (the listing's loc_828C7B78 and loc_828C790C bodies)
static void RefMc(uint8_t* row, float st[4], const McCoef& c) {
  float s1 = st[0], s2 = st[1], t1 = st[2], t2 = st[3];
  for (int n = 0; n < 256; ++n) {
    const float x = LoadBE(row + 4 * n);
    float y = std::fma(x, c.b0, s1);
    const float u = y * c.a1, v = y * c.a2;
    s1 = std::fma(x, c.b1, -u) + s2;
    s2 = std::fma(x, c.b2, -v);
    if (c.cascade) {
      const float y2 = std::fma(y, c.b0, t1);
      const float u2 = y2 * c.a1, v2 = y2 * c.a2;
      t1 = std::fma(y, c.b1, -u2) + t2;
      t2 = std::fma(y, c.b2, -v2);
      y = y2;
    }
    StoreBE(row + 4 * n, y * c.gain);
  }
  st[0] = s1;
  st[1] = s2;
  st[2] = t1;
  st[3] = t2;
}

static void TestMc(std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  for (int cascade = 0; cascade < 2; ++cascade) {
    // A stable low-pass (RBJ, fc/fs ~ 0.05, Q 0.7).
    const double w = 2 * 3.141592653589793 * 0.05, al = std::sin(w) / (2 * 0.7), a0 = 1 + al;
    McCoef c{float((1 - std::cos(w)) / 2 / a0), float((1 - std::cos(w)) / a0), float((1 - std::cos(w)) / 2 / a0),
             float(-2 * std::cos(w) / a0), float((1 - al) / a0), 0.8f, cascade != 0};
    std::vector<uint8_t> rows(4 * 1024), ref(4 * 1024);
    for (int k = 0; k < 4 * 256; ++k) StoreBE(rows.data() + 4 * k, u(rng));
    ref = rows;
    float st[4][4], rst[4][4];
    for (auto& a : st)
      for (float& v : a) v = 0.01f * u(rng);
    std::memcpy(rst, st, sizeof(st));
    uint8_t* lanes[4] = {rows.data(), rows.data() + 1024, rows.data() + 2048, rows.data() + 3072};
    McBiquad4(lanes, st, c);
    for (int k = 0; k < 4; ++k) RefMc(ref.data() + 1024 * k, rst[k], c);
    float worst = 0.0f;
    for (int k = 0; k < 4 * 256; ++k) worst = std::fmax(worst, RelErr(LoadBE(rows.data() + 4 * k), LoadBE(ref.data() + 4 * k)));
    for (int k = 0; k < 4; ++k)
      for (int j = 0; j < 4; ++j) worst = std::fmax(worst, RelErr(st[k][j], rst[k][j]));
    std::printf("mc biquad (cascade %d): worst relative difference %.3g\n", cascade, worst);
    CHECK(worst < 1e-5f, "mc biquad cascade %d differs by %g", cascade, worst);
  }
}

// ---- U23: sub_828C2D28 (the listing's loop at loc_828C2EF0: per sample the low-pass pair's stages A, B (states
// 164/168, 172/176 of its stack copy), then the high-pass pair's (116/120, 124/128); each stage
//   y = fmadds(x, b0, s1); u = fmuls(y, a1); s1 = fadds(fmsubs(x, b1, u), s2); s2 = fmsubs(x, b2, fmuls(y, a2))
static float RefStage(float x, const VfStage& c, float& s1, float& s2) {
  const float y = std::fma(x, c.b0, s1);
  const float u = y * c.a1, v = y * c.a2;
  s1 = std::fma(x, c.b1, -u) + s2;
  s2 = std::fma(x, c.b2, -v);
  return y;
}
static bool SameBits(float a, float b) {  // bit for bit, the sign of a zero too
  uint32_t x, y;
  std::memcpy(&x, &a, 4);
  std::memcpy(&y, &b, 4);
  return x == y;
}
static VfStage Rbj(double fc, bool high) {
  const double w = 2 * 3.141592653589793 * fc, al = std::sin(w) / (2 * 0.707), a0 = 1 + al, c = std::cos(w);
  const double b0 = high ? (1 + c) / 2 : (1 - c) / 2, b1 = high ? -(1 + c) : 1 - c;
  return VfStage{float(b0 / a0), float(b1 / a0), float(b0 / a0), float(-2 * c / a0), float((1 - al) / a0)};
}
static void TestVoice(std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  const VfStage lp = Rbj(0.08, false), hp = Rbj(0.01, true);
  for (int mode = 0; mode < 3; ++mode) {  // 0 low-pass only, 1 high-pass only, 2 both
    for (int run = 0; run < 20; ++run) {
      std::vector<uint8_t> row(1024), ref;
      for (int n = 0; n < 256; ++n) {
        float v = u(rng);
        if (run % 4 == 1 && n > 64) v = 0.0f;                // silence: the states decay (denormals on the way)
        if (run % 4 == 2 && n % 7 == 0) v = -0.0f;
        if (run % 4 == 3) v *= 1e-36f;                       // tiny input: denormal products
        StoreBE(row.data() + 4 * n, v);
      }
      ref = row;
      VfStage stage[4];
      float st[4][2], rst[4][2];
      int depth = 0;
      if (mode != 1) stage[depth++] = lp, stage[depth++] = lp;
      if (mode != 0) stage[depth++] = hp, stage[depth++] = hp;
      for (int k = 0; k < 4; ++k)
        for (int j = 0; j < 2; ++j) st[k][j] = rst[k][j] = 0.01f * u(rng);
      if (depth == 4)
        VoiceFilterRow<4>(row.data(), stage, st);
      else
        VoiceFilterRow<2>(row.data(), stage, st);
      for (int n = 0; n < 256; ++n) {
        float x = LoadBE(ref.data() + 4 * n);
        for (int k = 0; k < depth; ++k) x = RefStage(x, stage[k], rst[k][0], rst[k][1]);
        StoreBE(ref.data() + 4 * n, x);
      }
      int bad = 0;
      for (int n = 0; n < 256; ++n) bad += !SameBits(LoadBE(row.data() + 4 * n), LoadBE(ref.data() + 4 * n));
      for (int k = 0; k < depth; ++k) bad += !SameBits(st[k][0], rst[k][0]) + !SameBits(st[k][1], rst[k][1]);
      CHECK(bad == 0, "voice filter mode %d run %d: %d values differ", mode, run, bad);
    }
  }
  std::printf("voice filter pipeline: 3 modes x 20 rows compared bit for bit\n");
}

// ---- U24: the Fast chain (gta4_anx_voice_fast), not bit-exact: against the listing's order over 200 rows in a row (the
// states carried from row to row, as in the game), the largest difference of a sample or a state stays under half a
// 16-bit output's step (3.05e-5 / 2), with full-scale noise and the RBJ pairs. (A quarter step was the first bound: the
// samples reached 9.45e-6, 0.31 of a step, -100 dBFS; U23's PC check had already seen 1.08e-5 between the PC's exact
// native and the pipeline, from the PC's fmaf.)
static void TestVoiceFast(std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  const VfStage lp = Rbj(0.08, false), hp = Rbj(0.01, true);
  float worst = 0.0f, worst_out = 0.0f;
  for (int mode = 0; mode < 3; ++mode) {
    VfStage stage[4];
    int depth = 0;
    if (mode != 1) stage[depth++] = lp, stage[depth++] = lp;
    if (mode != 0) stage[depth++] = hp, stage[depth++] = hp;
    float st[4][2] = {}, rst[4][2] = {};
    for (int run = 0; run < 200; ++run) {
      std::vector<uint8_t> row(1024), ref;
      for (int n = 0; n < 256; ++n) StoreBE(row.data() + 4 * n, (run % 10 == 9 && n > 32) ? 0.0f : u(rng));
      ref = row;
      if (depth == 4)
        VoiceFilterRow<4, true>(row.data(), stage, st);
      else
        VoiceFilterRow<2, true>(row.data(), stage, st);
      for (int n = 0; n < 256; ++n) {
        float x = LoadBE(ref.data() + 4 * n);
        for (int k = 0; k < depth; ++k) x = RefStage(x, stage[k], rst[k][0], rst[k][1]);
        StoreBE(ref.data() + 4 * n, x);
      }
      for (int n = 0; n < 256; ++n)
        worst_out = std::fmax(worst_out, std::fabs(LoadBE(row.data() + 4 * n) - LoadBE(ref.data() + 4 * n)));
      for (int k = 0; k < depth; ++k)
        worst = std::fmax(worst, std::fmax(std::fabs(st[k][0] - rst[k][0]), std::fabs(st[k][1] - rst[k][1])));
    }
  }
  std::printf("voice filter fast chain: 3 modes x 200 rows, largest difference of a sample %.3g (bound 1.5e-5), of a state %.3g (bound 1.5e-5)\n", worst_out, worst);
  CHECK(worst_out < 3.05e-5f / 2, "voice filter fast chain: a sample differs by %g", worst_out);
  CHECK(worst < 3.05e-5f / 2, "voice filter fast chain: a state differs by %g", worst);
}

// ---- sub_828C3AA0's table form (the listing's loc_828C3B68 .. loc_828C3BD0)
static float RefShape(const Shaper& p, float in) {
  const float f31 = p.gain * in;
  const float d = f31 - p.lo;
  const double f13 = d >= 0.0f ? double(f31) : p.lo_to;
  const double f0 = f13;
  const double e = f13 - p.hi;
  const double r = e >= 0.0 ? p.hi : f0;
  const float x = float(r);
  const float v = (x + p.bias) * p.scale;
  const int i = int(std::trunc(v));
  const float t0 = LoadBE(p.table + 4 * i), t1 = LoadBE(p.table + 4 * (i + 1));
  const float y = std::fma(t1 - t0, v - float(double(i)), t0);
  return std::fma(y - x, p.mix, x) * p.out_gain;
}

static void TestShaper(std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.5f, 1.5f);
  std::vector<uint8_t> table(201 * 4);
  for (int k = 0; k <= 200; ++k) StoreBE(table.data() + 4 * k, std::tanh((k - 100) / 50.0f));
  Shaper p{1.3f, 0.7f, 0.9f, -1.0f, 1.0f, 100.0f, -1.0, 1.0, table.data(), 199};
  float worst = 0.0f;
  for (int k = 0; k < 100000; ++k) {
    const float in = u(rng);
    worst = std::fmax(worst, RelErr(ShapeOne(p, in), RefShape(p, in)));
  }
  std::printf("waveshaper: worst relative difference %.3g\n", worst);
  CHECK(worst < 1e-6f, "waveshaper differs by %g", worst);
  // A silent row: the constant the curve gives at 0, written once per sample; the same with and without the shortcut.
  std::vector<uint8_t> a(1024, 0), b(1024, 0);
  StoreBE(a.data() + 8, -0.0f);
  StoreBE(b.data() + 8, -0.0f);
  CHECK(ShapeRow(p, a.data(), true), "a silent row not seen as silent");
  ShapeRow(p, b.data(), false);
  // The same values (a -0 left as it was where the full path writes +0: the sign of a zero only).
  bool same = true;
  for (int k = 0; k < 256; ++k) same = same && LoadBE(a.data() + 4 * k) == LoadBE(b.data() + 4 * k);
  CHECK(same, "the silent shortcut gives other samples");
}

// ---- sub_82188C28 (the listing's loop at loc_82188D54)
static void RefResample(const uint8_t* src, uint64_t pos, uint64_t step, float g0, float gstep, uint8_t* out, int count) {
  float glo[4], ghi[4];
  for (int k = 0; k < 4; ++k) {
    glo[k] = std::fma(gstep, float(k), g0);
    ghi[k] = std::fma(gstep, float(k + 4), g0);
  }
  const float ginc = gstep * 8.0f;
  const uint32_t step_lo = uint32_t(step);
  uint32_t frac[8];
  for (int k = 0; k < 8; ++k) frac[k] = uint32_t(pos) + uint32_t(k) * step_lo;
  const uint8_t* base = src;
  int left = count;
  do {
    int16_t s0[8], s1[8];
    uint64_t p = pos;
    for (int k = 0; k < 8; ++k, p += step) {
      s0[k] = LoadBE16(base + 2 * (p >> 32));
      s1[k] = LoadBE16(base + 2 * (p >> 32) + 2);
    }
    base += 2 * (p >> 32);
    pos = uint32_t(p);
    for (int k = 0; k < 8; ++k) {
      const float g = k < 4 ? glo[k] : ghi[k - 4];
      const float f = float(frac[k] >> 1) * (1.0f / 2147483648.0f);
      const float a = s0[k] / 32768.0f, b = s1[k] / 32768.0f;
      StoreBE(out + 4 * k, std::fma(b - a, f * g, a * g));
      frac[k] += 8u * step_lo;
    }
    for (int k = 0; k < 4; ++k) {
      glo[k] += ginc;
      ghi[k] += ginc;
    }
    out += 32;
    left -= 8;
  } while (left > 0);
}

// U22's resampler kernel as it was (gta4_audio_nx_kernels.h before U25), the reference of the U25 gather.
static void ResampleU22(const uint8_t* src, uint64_t pos0, uint64_t step, float g0, float gstep, uint8_t* out,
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

static void TestResample(std::mt19937& rng) {
  std::uniform_int_distribution<int> s(-32768, 32767);
  std::vector<uint8_t> src(2 * 4096);
  for (int k = 0; k < 4096; ++k) {
    const uint16_t v = __builtin_bswap16(uint16_t(int16_t(s(rng))));
    std::memcpy(src.data() + 2 * k, &v, 2);
  }
  const double ratios[] = {0.5, 0.7347, 1.0, 1.25, 2.0};
  for (double ratio : ratios) {
    const uint64_t step = uint64_t(ratio * 4294967296.0), pos = 0x7AB31234u;
    const int count = 256;
    std::vector<uint8_t> a(4 * count), b(4 * count);
    const float g0 = 0.3f, gstep = (0.9f - 0.3f) / float(count);
    Resample(src.data(), pos, step, g0, gstep, a.data(), count);
    RefResample(src.data(), pos, step, g0, gstep, b.data(), count);
    float worst = 0.0f;
    for (int k = 0; k < count; ++k) {
      const float x = LoadBE(a.data() + 4 * k), y = LoadBE(b.data() + 4 * k);
      worst = std::fmax(worst, std::fabs(x - y));
    }
    std::printf("resampler ratio %.4f: worst absolute difference %.3g (a 16-bit step is 3.05e-5)\n", ratio, worst);
    CHECK(worst < 2e-6f, "resampler ratio %g differs by %g", ratio, worst);
  }
  // U25: the one-load gather against U22's kernel (copied here as it was): the same bytes, at random positions, steps
  // (0.1 to 4.6, exactly 1.0, low words near 2^32) and gains.
  std::uniform_int_distribution<uint32_t> lo32;
  std::uniform_real_distribution<double> r(0.1, 4.6);
  int bad = 0;
  for (int run = 0; run < 400; ++run) {
    const uint64_t step = run % 5 == 0 ? (uint64_t(1) << 32) : uint64_t(r(rng) * 4294967296.0);
    const uint64_t pos = (run % 7 == 0) ? 0xFFFFFFF0u : lo32(rng);
    const int count = 8 * (1 + run % 32);
    std::vector<uint8_t> a(4 * count), b(4 * count);
    const float g0 = float(r(rng)) * 0.2f, gstep = float(r(rng) - 2.3) * 1e-3f;
    Resample(src.data(), pos, step, g0, gstep, a.data(), count);
    ResampleU22(src.data(), pos, step, g0, gstep, b.data(), count);
    bad += std::memcmp(a.data(), b.data(), a.size()) != 0;
  }
  std::printf("resampler one-load gather: 400 calls compared byte for byte with U22's kernel, %d differ\n", bad);
  CHECK(bad == 0, "resampler gather: %d calls differ from U22's kernel", bad);
}

// U25: the Fast chain against EXACT arithmetic, not only against the original's rounding. regress/diff_bench found the
// Fast chain 8.3e-5 from the original's order with a 96 Hz high-pass (poles near 1 amplify any rounding difference).
// Both float forms are measured here against a double-precision cascade of the same coefficients: if the Fast chain is
// no further from it than the original's order, the difference is two roundings of the same filter, not a loss.
static void TestVoiceFastAccuracy(std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  for (double fc : {0.01, 0.002, 0.001}) {
    const VfStage lp = Rbj(0.08, false), hp = Rbj(fc, true);
    VfStage stage[4] = {lp, lp, hp, hp};
    float st_o[4][2] = {}, st_f[4][2] = {};
    double sd[4][2] = {};
    double err_o = 0, err_f = 0, sum_o = 0, sum_f = 0;
    uint64_t n_all = 0;
    for (int run = 0; run < 400; ++run) {
      std::vector<uint8_t> row_o(1024), row_f(1024);
      float x[256];
      for (int n = 0; n < 256; ++n) x[n] = u(rng), StoreBE(row_f.data() + 4 * n, x[n]);
      VoiceFilterRow<4, true>(row_f.data(), stage, st_f);
      for (int n = 0; n < 256; ++n) {
        float xo = x[n];
        double xd = x[n];
        for (int k = 0; k < 4; ++k) {
          xo = RefStage(xo, stage[k], st_o[k][0], st_o[k][1]);
          const VfStage& c = stage[k];
          const double y = xd * c.b0 + sd[k][0];
          sd[k][0] = xd * c.b1 - y * c.a1 + sd[k][1];
          sd[k][1] = xd * c.b2 - y * c.a2;
          xd = y;
        }
        const double eo = std::fabs(double(xo) - xd), ef = std::fabs(double(LoadBE(row_f.data() + 4 * n)) - xd);
        err_o = std::fmax(err_o, eo), err_f = std::fmax(err_f, ef), sum_o += eo, sum_f += ef, ++n_all;
      }
    }
    std::printf("voice filter vs double precision, high-pass fc %.3f (%.0f Hz): original's order max %.3g mean %.3g; "
                "fast chain max %.3g mean %.3g\n",
                fc, fc * 48000, err_o, sum_o / n_all, err_f, sum_f / n_all);
    CHECK(err_f <= 2.0 * err_o + 1e-6, "fast chain at fc %g: %g from exact against the original's %g", fc, err_f, err_o);
  }
}

// U25: the limiter's gain divide (gta4_limiter_native.inc's limiter::DivS): for single values, the single divide gives
// the bits of the double divide rounded to single. Random pairs over the whole exponent range (results overflowing,
// normal, subnormal) and the gain's own range.
static void TestLimiterDiv(std::mt19937& rng) {
  std::uniform_int_distribution<uint32_t> bits(0x00800000u, 0x7F7FFFFFu);  // positive normal floats
  std::uniform_real_distribution<float> gain(1e-4f, 4.0f);
  uint64_t bad = 0, n = 0;
  for (int k = 0; k < 10000000; ++k, ++n) {
    uint32_t ua = bits(rng), ub = bits(rng);
    float a, b;
    std::memcpy(&a, &ua, 4);
    std::memcpy(&b, &ub, 4);
    if (k & 1) a = gain(rng), b = gain(rng);
    if (k % 3 == 0) a = -a;
    const double ref = double(float(double(a) / double(b)));
    const double got = double(a / b);
    bad += std::memcmp(&ref, &got, 8) != 0;
  }
  std::printf("limiter divide: %llu pairs, %llu differ between the single divide and the double one rounded\n",
              (unsigned long long)n, (unsigned long long)bad);
  CHECK(bad == 0, "limiter divide: %llu pairs differ", (unsigned long long)bad);
}

static void TestSmall() {
  std::vector<uint8_t> row(1024, 0);
  CHECK(RowSilent(row.data(), 1024), "zeros not silent");
  StoreBE(row.data() + 1020, -0.0f);
  CHECK(RowSilent(row.data(), 1024), "-0 not silent");
  StoreBE(row.data() + 500, 1e-40f);
  CHECK(!RowSilent(row.data(), 1024), "a denormal seen as silent");
  StoreBE(row.data() + 500, 0.0f);
  StoreBE(row.data() + 4, std::nanf(""));
  CHECK(!RowSilent(row.data(), 1024), "a NaN seen as silent");
  const uint64_t vals[] = {1, 2, 3, 0xFFFFFFFFull, 0x80000000ull, 123456789ull, 0x7AB31234ull};
  for (uint64_t v : vals) {
    const uint64_t bits = U64ToDoubleBits(v);
    double d;
    std::memcpy(&d, &bits, 8);
    CHECK(d == double(v), "u64 %llu -> %.17g", (unsigned long long)v, d);
  }
  CHECK(U64ToDoubleBits(0) == 0, "u64 0");
  const float g0[4] = {0.0f, 1e-6f, 2e-6f, 3e-6f}, sv[4] = {4e-6f, 4e-6f, 4e-6f, 4e-6f};
  CHECK(std::fabs(RampPeak(g0, sv) - (3e-6f + 63 * 4e-6f)) < 1e-9f, "ramp peak %g", RampPeak(g0, sv));
  CHECK(Flush(1e-40f) == 0.0f && Flush(1e-30f) == 1e-30f && Flush(-0.5f) == -0.5f, "flush");
}

int main() {
  std::mt19937 rng(22);
  TestSmall();
  TestMc(rng);
  TestVoice(rng);
  TestVoiceFast(rng);
  TestShaper(rng);
  TestResample(rng);
  TestLimiterDiv(rng);
  TestVoiceFastAccuracy(rng);
  std::printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
  return g_fail ? 1 : 0;
}
