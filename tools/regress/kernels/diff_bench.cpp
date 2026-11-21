// Theft4-NX regression: host differential test and micro-benchmark of the audio natives' pure kernels
// (ultimate/app/src/cpu/hot/gta4_audio_nx_kernels.h) against reference loops written in the PowerPC originals' order
// (copied from tools/ultimate/test_audio_nx.cpp: keep them in sync with it).
//
// Build (from the repository's root; -mfma makes simde's vfmaq_f32 a fused operation, as the A57's is):
//   g++ -std=c++20 -O2 -mfma -I ultimate/sdk/thirdparty/simde -I ultimate/app/src tools/regress/kernels/diff_bench.cpp
//       -o out/regress/diff_bench.exe
// Run: diff_bench.exe [--quick] [--no-bench] [--only NAME]. Exit code 1 when a kernel breaks its contract or a canary.
//
// Each kernel is run against its reference on three kinds of input:
//   random  full-scale noise (uniform -1..1, int16 full range), random small filter states;
//   edge    silence, -0.0, alternating zero signs, denormals (1e-38, 1e-40), 1e-30, huge (1e30, FLT_MAX), NaN, +-Inf,
//           impulses, full-scale squares; denormal / -0 states;
//   game    a log sine sweep 20 Hz - 20 kHz at 48 kHz, then Gaussian noise at -20 dBFS, the filter states carried from
//           row to row as in the game (200 rows).
// The difference of an output d = |kernel - reference| / max(1, |reference|) (absolute for audio-range values,
// relative above 1). Both NaN, or the same infinity, count as equal (the NaN's payload is not part of a contract: the
// A57's default NaN is positive, x86's negative). Every buffer the kernel writes sits between 64 canary bytes.
//
// CONTRACTS (the kernels' comments in gta4_audio_nx_kernels.h; the bounds are test_audio_nx.cpp's):
//   kernel                     contract  bound        why
//   McBiquad4 (1 and 2 stages) bound     1e-5         the listing's fused order per lane; test_audio_nx bounds 1e-5 rel
//   ShapeOne (waveshaper)      bound     1e-6         the original's fsel/frsp/fctiwz steps; test bound 1e-6 rel
//   ShapeRow skip_silent       value     0            a silent row's constant; only the sign of a zero may differ
//   Resample                   bound     2e-6         gain g0 + n*gstep instead of the running sum (inexact, U22)
//   Resample vs U22 kernel     exact     bytes        U25's one-load gather: "the same integers, so the same bits"
//   limiter::DivS              exact     bits         U25: double(fa / fb) == double(float(a / b)) for normal singles
//   VoiceFilterRow<2|4>        exact     bits         "the original's bit for bit" (U23), zero signs included
//   VoiceFilterRow<2|4, Fast>  bound     2.5e-4       against the ORIGINAL order (U24 gta4_anx_voice_fast, not bit-exact).
//     U25: half a 16-bit step held only for high-pass cutoffs >= ~480 Hz; with 96 Hz it is 8.3e-5 (poles near 1 amplify
//     any rounding difference). Against exact (double) arithmetic the Fast chain is as close as the original order
//     (tools/ultimate/test_audio_nx.cpp TestVoiceFastAccuracy: 96 Hz max 2.27e-5 both; 48 Hz 6.0e-5 vs 5.0e-5), so the
//     bound against the original is two roundings' noise; that test is the quality contract.
//   RowSilent                  exact     -            true iff every float is +0/-0
//   Flush                      exact     bits         a denormal or zero as +0
//   RampPeak                   bound     1e-6         the |gain| peak of a linear ramp at one of its ends
//   U64ToDoubleBits            exact     bits         XAudio's truncating u64 -> double
// "bound" kernels must also give no non-finite output where the reference is finite (and the reverse), except on
// edge inputs that overflow (huge / FLT_MAX / Inf rows): there a mismatch is counted and printed, not failed.
//
// ADD A KERNEL: write Run<Name>(Case, rng, Diff&) (and optionally Bench<Name>(Timing&)), add one line to kKernels at
// the bottom. Timings are PC x86 through simde's NEON emulation, NOT the Switch: only a trend between two builds.
#include <algorithm>
#include <array>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "cpu/hot/gta4_audio_nx_kernels.h"

// limiter::DivS lives in gta4_limiter_native.inc, which needs the whole hand-native context to compile: run_all.py
// copies the function out of it into out/regress/gen/limiter_divs.h (built with -I out/regress/gen), so the row tests
// the code as it is today. Without that header the DivS row is not built.
#if __has_include("limiter_divs.h")
#include "limiter_divs.h"
#define T4_HAVE_DIVS 1
#endif

using namespace theft4::anx;

// ---------------------------------------------------------------------------------------------------------------------
// The measure of a difference.
enum Case { kRandom, kEdge, kGame, kCaseCount };
static const char* const kCaseName[] = {"random", "edge", "game"};
enum class Contract { kExact, kValue, kBound };

static uint32_t Bits(float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return b;
}

struct Diff {
  uint64_t n = 0, bit_diff = 0, nonfinite_out = 0, nonfinite_mismatch = 0, excused = 0, canary_bad = 0;
  double max = 0, sum = 0, ovf_max = 0;
  uint64_t hist[6] = {};  // 0, <1e-7, <1/4 16-bit step, <1/2 step, <1 step, more
  bool overflow_row = false;  // set by a runner while it feeds a row that overflows on purpose (huge, FLT_MAX, Inf)

  void Add(float k, float r) {
    ++n;
    const bool knan = std::isnan(k), rnan = std::isnan(r);
    if (!std::isfinite(k)) ++nonfinite_out;
    if (Bits(k) != Bits(r) && !(knan && rnan)) ++bit_diff;
    if ((knan && rnan) || (std::isinf(k) && k == r)) {
      ++hist[0];
      return;
    }
    if (!std::isfinite(k) || !std::isfinite(r)) {
      ++hist[5];
      ++(overflow_row ? excused : nonfinite_mismatch);
      return;
    }
    const double d = std::fabs(double(k) - double(r)) / std::max(1.0, std::fabs(double(r)));
    // a row that overflows on purpose: its finite differences are printed (ovf max), not held to the bound (the
    // internal terms are ~1e30 while the output may be small: no meaningful relative measure)
    (overflow_row ? ovf_max : max) = std::max(overflow_row ? ovf_max : max, d);
    sum += d;
    const double step = 1.0 / 32768.0;  // 3.05e-5
    hist[d == 0 ? 0 : d < 1e-7 ? 1 : d < step / 4 ? 2 : d < step / 2 ? 3 : d < step ? 4 : 5]++;
  }
  void AddBits(uint64_t k, uint64_t r) {  // integers / bit patterns: equal or not
    ++n;
    if (k != r) ++bit_diff, ++hist[5], max = std::max(max, 1.0), sum += 1;
    else ++hist[0];
  }
};

// A buffer between canaries: kPad bytes of kCanary on each side, checked after the kernel ran.
struct Guard {
  static constexpr size_t kPad = 64;
  static constexpr uint8_t kCanary = 0xA5;
  std::vector<uint8_t> raw;
  explicit Guard(size_t n) : raw(n + 2 * kPad, kCanary) {}
  uint8_t* p() { return raw.data() + kPad; }
  float* f() { return reinterpret_cast<float*>(p()); }
  bool Intact() const {
    for (size_t i = 0; i < kPad; ++i)
      if (raw[i] != kCanary || raw[raw.size() - 1 - i] != kCanary) return false;
    return true;
  }
};
static void CheckGuard(const Guard& g, Diff& d) {
  if (!g.Intact()) ++d.canary_bad;
}

// ---------------------------------------------------------------------------------------------------------------------
// Inputs.
using Row = std::array<float, 256>;

static std::vector<Row> EdgeRows(std::mt19937& rng, std::vector<bool>* overflow) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  std::vector<Row> rows;
  auto add = [&](bool ov, auto fn) {
    Row r;
    for (int n = 0; n < 256; ++n) r[n] = fn(n);
    rows.push_back(r);
    overflow->push_back(ov);
  };
  const float nan = std::nanf(""), inf = INFINITY;
  add(false, [](int) { return 0.0f; });
  add(false, [](int) { return -0.0f; });
  add(false, [](int n) { return n & 1 ? -0.0f : 0.0f; });
  add(false, [&](int) { return u(rng) < 0 ? -1e-38f : 1e-38f; });
  add(false, [&](int) { return u(rng) < 0 ? -1e-40f : 1e-40f; });
  add(false, [&](int) { return u(rng) * 1e-30f; });
  add(false, [](int n) { return n == 0 ? 1.0f : 0.0f; });                   // impulse: the states decay to denormals
  add(false, [](int n) { return (n / 8) & 1 ? -1.0f : 1.0f; });             // full-scale square
  add(false, [&](int n) { return n > 64 ? 0.0f : u(rng); });                // noise then silence
  add(true, [&](int) { return u(rng) * 1e30f; });                           // huge
  add(true, [&](int n) { return n % 17 == 0 ? FLT_MAX : u(rng); });
  add(true, [&](int n) { return n == 100 ? nan : u(rng); });
  add(true, [&](int n) { return n == 50 ? inf : u(rng); });
  add(true, [&](int n) { return n == 50 ? -inf : u(rng); });
  return rows;
}

static std::vector<Row> GameRows(int count, std::mt19937& rng) {
  std::normal_distribution<float> g(0.0f, 0.1f);  // -20 dBFS RMS
  std::vector<Row> rows(count);
  double phase = 0;
  const int half = count / 2, total = half * 256;
  for (int r = 0; r < count; ++r)
    for (int n = 0; n < 256; ++n) {
      if (r < half) {
        const double t = double(r * 256 + n) / total, f = 20.0 * std::pow(1000.0, t);
        phase += 2 * 3.141592653589793 * f / 48000.0;
        rows[r][n] = float(0.9 * std::sin(phase));
      } else {
        rows[r][n] = std::clamp(g(rng), -1.0f, 1.0f);
      }
    }
  return rows;
}

// The rows of a case; *overflow[i] marks a row that overflows on purpose; states carried between rows in kGame.
static std::vector<Row> CaseRows(Case c, std::mt19937& rng, int n_random, std::vector<bool>* overflow) {
  overflow->clear();
  if (c == kEdge) return EdgeRows(rng, overflow);
  std::vector<Row> rows;
  if (c == kGame) {
    rows = GameRows(200, rng);
  } else {
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    rows.resize(n_random);
    for (Row& r : rows)
      for (float& v : r) v = u(rng);
  }
  overflow->assign(rows.size(), false);
  return rows;
}

// A row's starting filter state for a case (kGame: zero once, then carried by the caller).
static float StartState(Case c, int row, std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  if (c == kEdge) {
    switch (row % 4) {
      case 0: return 0.0f;
      case 1: return -0.0f;
      case 2: return 1e-40f;
      default: return 0.01f * u(rng);
    }
  }
  return c == kGame ? 0.0f : 0.01f * u(rng);
}

static void PutRow(uint8_t* p, const Row& r) {
  for (int n = 0; n < 256; ++n) StoreBE(p + 4 * n, r[n]);
}

// RBJ biquads (normalised by a0), as test_audio_nx.cpp builds them.
struct Rbj {
  double b0, b1, b2, a1, a2;
};
static Rbj MakeRbj(double fc, double q, bool high) {
  const double w = 2 * 3.141592653589793 * fc, al = std::sin(w) / (2 * q), a0 = 1 + al, c = std::cos(w);
  const double b0 = high ? (1 + c) / 2 : (1 - c) / 2, b1 = high ? -(1 + c) : 1 - c;
  return {b0 / a0, b1 / a0, b0 / a0, -2 * c / a0, (1 - al) / a0};
}

// ---------------------------------------------------------------------------------------------------------------------
// References (tools/ultimate/test_audio_nx.cpp).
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
  st[0] = s1, st[1] = s2, st[2] = t1, st[3] = t2;
}

static float RefStage(float x, const VfStage& c, float& s1, float& s2) {
  const float y = std::fma(x, c.b0, s1);
  const float u = y * c.a1, v = y * c.a2;
  s1 = std::fma(x, c.b1, -u) + s2;
  s2 = std::fma(x, c.b2, -v);
  return y;
}

static float RefShape(const Shaper& p, float in) {
  const float f31 = p.gain * in;
  const float d = f31 - p.lo;
  const double f13 = d >= 0.0f ? double(f31) : p.lo_to;
  const double e = f13 - p.hi;
  const double r = e >= 0.0 ? p.hi : f13;
  const float x = float(r);
  const float v = (x + p.bias) * p.scale;
  const int i = int(std::trunc(v));
  const float t0 = LoadBE(p.table + 4 * i), t1 = LoadBE(p.table + 4 * (i + 1));
  const float y = std::fma(t1 - t0, v - float(double(i)), t0);
  return std::fma(y - x, p.mix, x) * p.out_gain;
}

static void RefResample(const uint8_t* src, uint64_t pos, uint64_t step, float g0, float gstep, uint8_t* out,
                        int count) {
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
    for (int k = 0; k < 4; ++k) glo[k] += ginc, ghi[k] += ginc;
    out += 32;
    left -= 8;
  } while (left > 0);
}

static bool RefRowSilent(const uint8_t* p, uint32_t n) {
  for (uint32_t i = 0; i < n; i += 4)
    if (Bits(LoadBE(p + i)) & 0x7FFFFFFFu) return false;
  return true;
}

static float RefFlush(float f) {
  const int c = std::fpclassify(f);
  return c == FP_ZERO || c == FP_SUBNORMAL ? 0.0f : f;
}

static float RefRampPeak(const float g0[4], const float sv[4]) {
  float peak = 0.0f;
  for (int k = 0; k < 64; ++k)
    for (int l = 0; l < 4; ++l) peak = std::fmax(peak, std::fabs(g0[l] + float(k) * sv[l]));
  return peak;
}

// U22's resampler kernel as it was before U25's one-load gather (test_audio_nx.cpp's ResampleU22, frozen here): U25's
// form must give the same bytes.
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

// The limiter's gain divide's original statement (gta4_limiter_native.inc: double(float(a / b))).
[[maybe_unused]] static double RefDivS(double a, double b) { return double(float(a / b)); }

static uint64_t RefU64ToDoubleBits(uint64_t v) {  // truncating: the bits below the 53 kept are dropped
  if (!v) return 0;
  int e = 63;
  while (!(v >> e)) --e;
  const uint64_t m = e >= 52 ? v >> (e - 52) : v << (52 - e);
  return (m & ((1ull << 52) - 1)) | (uint64_t(e + 1023) << 52);
}

// ---------------------------------------------------------------------------------------------------------------------
// Runners: one per kernel, reference against kernel over one case's inputs.
static bool g_quick = false;
static int Count(int n) { return g_quick ? std::max(1, n / 8) : n; }

static void RunMc(Case c, std::mt19937& rng, Diff& d, bool cascade) {
  const Rbj sets[] = {MakeRbj(0.05, 0.7, false), MakeRbj(0.01, 0.707, true), MakeRbj(0.2, 1.5, false)};
  const float gains[] = {0.8f, 1.0f, 0.5f};
  std::vector<bool> ov;
  for (int s = 0; s < 3; ++s) {
    const Rbj& f = sets[s];
    const McCoef cf{float(f.b0), float(f.b1), float(f.b2), float(f.a1), float(f.a2), gains[s], cascade};
    const std::vector<Row> rows = CaseRows(c, rng, Count(80), &ov);
    float st[4][4] = {}, rst[4][4] = {};
    for (size_t i = 0; i < rows.size(); i += 4) {
      Guard lane[4] = {Guard(1024), Guard(1024), Guard(1024), Guard(1024)}, gst(sizeof(st));
      std::vector<uint8_t> ref(4 * 1024);
      d.overflow_row = false;
      for (int k = 0; k < 4; ++k) {
        const size_t r = (i + k) % rows.size();
        d.overflow_row = d.overflow_row || ov[r];
        PutRow(lane[k].p(), rows[r]);
        std::memcpy(ref.data() + 1024 * k, lane[k].p(), 1024);
        if (c != kGame)
          for (int j = 0; j < 4; ++j) st[k][j] = rst[k][j] = StartState(c, int(i) + k + j, rng);
      }
      std::memcpy(gst.p(), st, sizeof(st));
      uint8_t* const ptr[4] = {lane[0].p(), lane[1].p(), lane[2].p(), lane[3].p()};
      McBiquad4(ptr, reinterpret_cast<float(*)[4]>(gst.p()), cf);
      std::memcpy(st, gst.p(), sizeof(st));
      for (int k = 0; k < 4; ++k) RefMc(ref.data() + 1024 * k, rst[k], cf);
      for (int k = 0; k < 4; ++k) {
        CheckGuard(lane[k], d);
        for (int n = 0; n < 256; ++n) d.Add(LoadBE(lane[k].p() + 4 * n), LoadBE(ref.data() + 1024 * k + 4 * n));
        for (int j = 0; j < 4; ++j) d.Add(st[k][j], rst[k][j]);
      }
      CheckGuard(gst, d);
    }
  }
  d.overflow_row = false;
}
static void RunMc1(Case c, std::mt19937& rng, Diff& d) { RunMc(c, rng, d, false); }
static void RunMc2(Case c, std::mt19937& rng, Diff& d) { RunMc(c, rng, d, true); }

// The waveshaper's table: 201 points of tanh and the last one again (the reference reads table[i + 1] at the top).
static std::vector<uint8_t> ShaperTable() {
  std::vector<uint8_t> t(202 * 4);
  for (int k = 0; k <= 201; ++k) StoreBE(t.data() + 4 * k, std::tanh((std::min(k, 200) - 100) / 50.0f));
  return t;
}
static std::vector<Shaper> ShaperParams(const uint8_t* table) {
  return {Shaper{1.3f, 0.7f, 0.9f, -1.0f, 1.0f, 100.0f, -1.0, 1.0, table, 200},
          Shaper{2.5f, 1.0f, 0.5f, -1.0f, 1.0f, 100.0f, -0.25, 0.75, table, 200},
          Shaper{0.7f, 0.3f, 1.2f, -1.0f, 1.0f, 100.0f, -1.0, 1.0, table, 200}};
}

static void RunShapeOne(Case c, std::mt19937& rng, Diff& d) {
  const std::vector<uint8_t> table = ShaperTable();
  std::vector<bool> ov;
  for (const Shaper& p : ShaperParams(table.data()))
    for (const Row& r : CaseRows(c, rng, Count(400), &ov))
      for (float x : r) d.Add(ShapeOne(p, c == kRandom ? x * 1.5f : x), RefShape(p, c == kRandom ? x * 1.5f : x));
}

static void RunShapeRow(Case c, std::mt19937& rng, Diff& d) {
  const std::vector<uint8_t> table = ShaperTable();
  std::vector<bool> ov;
  std::vector<Row> rows = CaseRows(c, rng, Count(40), &ov);
  rows.push_back(Row{});  // a silent row in every case
  for (const Shaper& p : ShaperParams(table.data()))
    for (const Row& r : rows) {
      Guard g(1024);
      PutRow(g.p(), r);
      ShapeRow(p, g.p(), true);
      CheckGuard(g, d);
      for (int n = 0; n < 256; ++n) d.Add(LoadBE(g.p() + 4 * n), RefShape(p, r[n]));
    }
}

template <bool kVsU22>  // false: against the PowerPC order (bound); true: against U22's kernel, byte for byte
static void RunResampleT(Case c, std::mt19937& rng, Diff& d) {
  std::uniform_int_distribution<int> s16(-32768, 32767);
  std::uniform_real_distribution<float> u(0.0f, 1.0f);
  struct Setup {
    double ratio;
    uint64_t pos;
    float g0, gstep;
    int fill;  // 0 random, 1 silence, 2 +max, 3 -max, 4 alternating max/min, 5 sweep
  };
  std::vector<Setup> setups;
  const int count = 256;
  if (c == kRandom) {
    for (int i = 0; i < Count(60); ++i)
      setups.push_back({0.25 + 3.75 * u(rng), uint64_t(u(rng) * 4294967295.0), u(rng), (u(rng) - 0.5f) / count, 0});
  } else if (c == kEdge) {
    const float g = 0.3f, gs = 0.6f / count;
    setups = {{1.0, 0, g, gs, 1},           {1.0, 0, g, gs, 2},           {1.0, 0, g, gs, 3},
              {0.5, 0, 1.0f, 0.0f, 4},      {0.0, 0xFFFFFFFFu, g, gs, 0}, {1.0, 0xFFFFFFFFu, g, gs, 4},
              {4.0, 0x80000000u, g, gs, 0}, {1.25, 0, 0.0f, 0.0f, 0},     {1.25, 0, -0.0f, 0.0f, 0},
              {1.25, 0, 0.5f, 1e-40f, 0},   {0.7347, 0, 1e20f, 1e17f, 0}, {0.7347, 0, std::nanf(""), 0.0f, 0},
              {2.0, 0x7AB31234u, 1.0f, -1.0f / count, 4}};
  } else {
    for (int i = 0; i < Count(64); ++i) setups.push_back({0.7347, uint64_t(i) * 0x9E3779B9u, 0.3f, 0.6f / count, 5});
  }
  for (const Setup& s : setups) {
    const uint64_t step = uint64_t(s.ratio * 4294967296.0);
    const uint64_t last = ((s.pos + uint64_t(count - 1) * step) >> 32) + 1;  // the last int16 read
    Guard src(2 * (last + 1)), out(4 * count);
    for (uint64_t k = 0; k <= last; ++k) {
      int v = s.fill == 0 ? s16(rng) : s.fill == 1 ? 0 : s.fill == 2 ? 32767 : s.fill == 3 ? -32768
              : s.fill == 4 ? (k & 1 ? -32768 : 32767) : int(29000 * std::sin(0.001 * double(k * k) / 50.0));
      const uint16_t be = __builtin_bswap16(uint16_t(int16_t(v)));
      std::memcpy(src.p() + 2 * k, &be, 2);
    }
    std::vector<uint8_t> ref(4 * count);
    Resample(src.p(), s.pos, step, s.g0, s.gstep, out.p(), count);
    if (kVsU22) {
      ResampleU22(src.p(), s.pos, step, s.g0, s.gstep, ref.data(), count);
      for (int n = 0; n < count; ++n) {
        uint32_t a, b;
        std::memcpy(&a, out.p() + 4 * n, 4);
        std::memcpy(&b, ref.data() + 4 * n, 4);
        d.AddBits(a, b);
      }
      CheckGuard(src, d);
      CheckGuard(out, d);
      continue;
    }
    RefResample(src.p(), s.pos, step, s.g0, s.gstep, ref.data(), count);
    d.overflow_row = c == kEdge && (std::isnan(s.g0) || s.g0 > 1e10f);
    for (int n = 0; n < count; ++n) d.Add(LoadBE(out.p() + 4 * n), LoadBE(ref.data() + 4 * n));
    CheckGuard(src, d);
    CheckGuard(out, d);
  }
  d.overflow_row = false;
}

template <int Depth, bool Fast>
static void RunVoice(Case c, std::mt19937& rng, Diff& d) {
  const Rbj pairs[][2] = {{MakeRbj(0.08, 0.707, false), MakeRbj(0.01, 0.707, true)},
                          {MakeRbj(0.25, 0.707, false), MakeRbj(0.002, 0.707, true)}};
  constexpr float kUnused = 12345.0f;  // lanes past Depth: never read nor written
  std::vector<bool> ov;
  for (const auto& pr : pairs)
    for (int mode = 0; mode < (Depth == 4 ? 1 : 2); ++mode) {  // Depth 2: the low-pass pair or the high-pass pair
      VfStage stage[4];
      for (int k = 0; k < 4; ++k) {
        const Rbj& f = Depth == 4 ? pr[k / 2] : pr[mode];
        stage[k] = VfStage{float(f.b0), float(f.b1), float(f.b2), float(f.a1), float(f.a2)};
      }
      const std::vector<Row> rows = CaseRows(c, rng, Count(60), &ov);
      float st[4][2], rst[4][2];
      for (int k = 0; k < 4; ++k)
        for (int j = 0; j < 2; ++j) st[k][j] = rst[k][j] = k < Depth ? 0.0f : kUnused;
      for (size_t i = 0; i < rows.size(); ++i) {
        if (c != kGame)
          for (int k = 0; k < Depth; ++k)
            for (int j = 0; j < 2; ++j) st[k][j] = rst[k][j] = StartState(c, int(i) + k + j, rng);
        Guard row(1024), gst(sizeof(st));
        PutRow(row.p(), rows[i]);
        std::memcpy(gst.p(), st, sizeof(st));
        VoiceFilterRow<Depth, Fast>(row.p(), stage, reinterpret_cast<float(*)[2]>(gst.p()));
        std::memcpy(st, gst.p(), sizeof(st));
        d.overflow_row = ov[i];
        for (int n = 0; n < 256; ++n) {
          float x = rows[i][n];
          for (int k = 0; k < Depth; ++k) x = RefStage(x, stage[k], rst[k][0], rst[k][1]);
          d.Add(LoadBE(row.p() + 4 * n), x);
        }
        for (int k = 0; k < Depth; ++k) d.Add(st[k][0], rst[k][0]), d.Add(st[k][1], rst[k][1]);
        for (int k = Depth; k < 4; ++k)
          if (Bits(st[k][0]) != Bits(kUnused) || Bits(st[k][1]) != Bits(kUnused)) ++d.canary_bad;
        CheckGuard(row, d);
        CheckGuard(gst, d);  // kGame: st and rst carry on to the next row, each its own
      }
    }
  d.overflow_row = false;
}

static void RunRowSilent(Case c, std::mt19937& rng, Diff& d) {
  std::uniform_int_distribution<int> pos(0, 255), kind(0, 7);
  const float specials[] = {1e-40f, 1e-30f, std::nanf(""), 1.0f, -1.0f, INFINITY, 1.4e-45f /* bits 0x1 */, -1e-40f};
  for (int t = 0; t < Count(c == kRandom ? 4000 : 400); ++t) {
    const uint32_t n = c == kEdge ? 64u * (1 + t % 16) : 1024u;
    Guard g(n);
    for (uint32_t i = 0; i < n; i += 4) StoreBE(g.p() + i, (c == kEdge && i % 8) ? -0.0f : 0.0f);
    if (c == kRandom ? (t & 1) : (t % 3 == 0)) {  // one value that is not a zero, anywhere
      const int at = pos(rng) % int(n / 4);
      StoreBE(g.p() + 4 * at, c == kGame ? 1e-3f : specials[kind(rng)]);
    }
    if (c == kEdge && t % 5 == 0) StoreBE(g.p() + n - 4, -0.0f);  // the last float a -0
    d.AddBits(RowSilent(g.p(), n), RefRowSilent(g.p(), n));
    CheckGuard(g, d);
  }
}

static void RunFlush(Case c, std::mt19937& rng, Diff& d) {
  std::uniform_int_distribution<uint32_t> bits;
  const float edge[] = {0.0f, -0.0f, 1e-40f, -1e-40f, 1.4e-45f, FLT_MIN, -FLT_MIN, 1e-38f, FLT_MAX, INFINITY,
                        -INFINITY, std::nanf(""), 1.0f};
  if (c == kEdge) {
    for (float f : edge) d.AddBits(Bits(Flush(f)), Bits(RefFlush(f)));
    return;
  }
  for (int i = 0; i < Count(100000); ++i) {
    uint32_t b = bits(rng);
    if (c == kGame) b &= 0x807FFFFFu | (uint32_t(i % 3) << 23);  // denormals, and the two smallest exponents
    float f;
    std::memcpy(&f, &b, 4);
    d.AddBits(Bits(Flush(f)), Bits(RefFlush(f)));
  }
}

static void RunRampPeak(Case c, std::mt19937& rng, Diff& d) {
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  for (int i = 0; i < Count(c == kEdge ? 64 : 20000); ++i) {
    float g0[4], sv[4];
    for (int k = 0; k < 4; ++k) {
      g0[k] = 2.0f * u(rng), sv[k] = 0.05f * u(rng);
      if (c == kGame) g0[k] = 0.5f + 0.5f * u(rng), sv[k] = 1e-3f * u(rng);  // fades
      if (c == kEdge) {
        const float e[] = {0.0f, -0.0f, 1e-40f, 1e30f, std::nanf(""), -1.0f, 1.0f, 1e-38f};
        g0[k] = e[(i + k) % 8], sv[k] = (i & 1) ? -e[(i / 2 + k) % 8] * 1e-2f : 0.0f;
      }
    }
    d.overflow_row = c == kEdge;  // 1e30 * 63 and NaN lanes
    d.Add(RampPeak(g0, sv), RefRampPeak(g0, sv));
  }
  d.overflow_row = false;
}

static void RunU64(Case c, std::mt19937& rng, Diff& d) {
  std::uniform_int_distribution<uint64_t> u;
  std::uniform_int_distribution<int> sh(0, 63);
  std::vector<uint64_t> vals;
  if (c == kEdge) {
    vals = {0, 1, 2, 3, ~0ull, 1ull << 63, (1ull << 53) - 1, 1ull << 53, (1ull << 53) + 1, 0xFFFFFFFFull,
            0x80000000ull, 0x7AB31234ull};
    for (int k = 0; k < 64; ++k) vals.push_back(1ull << k), vals.push_back((1ull << k) - 1);
  } else {
    for (int i = 0; i < Count(100000); ++i) vals.push_back(c == kGame ? u(rng) >> 20 : u(rng) >> sh(rng));
  }
  for (uint64_t v : vals) {
    d.AddBits(U64ToDoubleBits(v), RefU64ToDoubleBits(v));
    if (v < (1ull << 53)) {  // exactly representable: also the compiler's own conversion
      const double x = double(v);
      uint64_t b;
      std::memcpy(&b, &x, 8);
      d.AddBits(U64ToDoubleBits(v), b);
    }
  }
}

static void RunResample(Case c, std::mt19937& rng, Diff& d) { RunResampleT<false>(c, rng, d); }
static void RunResampleU22(Case c, std::mt19937& rng, Diff& d) { RunResampleT<true>(c, rng, d); }

#ifdef T4_HAVE_DIVS
static void RunDivS(Case c, std::mt19937& rng, Diff& d) {
  auto one = [&](double a, double b) {
    const double k = limiter::DivS(a, b), r = RefDivS(a, b);
    uint64_t kb, rb;
    std::memcpy(&kb, &k, 8);
    std::memcpy(&rb, &r, 8);
    d.AddBits(std::isnan(k) && std::isnan(r) ? 0 : kb, std::isnan(k) && std::isnan(r) ? 0 : rb);
  };
  if (c == kEdge) {
    const double e[] = {0.0, -0.0, 1e-40, -1e-40, double(FLT_MIN), double(FLT_MAX), 1e300, 1.0 / 3.0, 1.0, -1.0,
                        INFINITY, -INFINITY, std::nan(""), 3.4e38, 1e-45, 0.1f, 4.0};
    for (double a : e)
      for (double b : e) one(a, b);
    return;
  }
  std::uniform_int_distribution<uint32_t> bits(0x00800000u, 0x7F7FFFFFu);  // positive normal singles
  std::uniform_real_distribution<float> gain(1e-4f, 4.0f);
  for (int k = 0; k < Count(1000000); ++k) {
    float a, b;
    if (c == kGame) {
      a = gain(rng), b = gain(rng);
    } else {
      const uint32_t ua = bits(rng), ub = bits(rng);
      std::memcpy(&a, &ua, 4);
      std::memcpy(&b, &ub, 4);
      if (k % 3 == 0) a = -a;
    }
    one(a, b);
  }
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Timing: ns a sample, the median of kReps repetitions (PC x86 via simde, NOT Switch).
struct Timing {
  double kernel_ns = 0, ref_ns = 0;
};
template <typename F>
static double NsPerSample(F&& f, int samples_per_call) {
  using clk = std::chrono::steady_clock;
  const int reps = g_quick ? 5 : 21, calls = g_quick ? 200 : 2000;
  std::vector<double> t;
  for (int r = 0; r < reps; ++r) {
    const auto a = clk::now();
    for (int i = 0; i < calls; ++i) f();
    t.push_back(std::chrono::duration<double, std::nano>(clk::now() - a).count() / (double(calls) * samples_per_call));
  }
  std::nth_element(t.begin(), t.begin() + reps / 2, t.end());
  return t[reps / 2];
}
static volatile float g_sink;

static Row NoiseRow() {
  std::mt19937 rng(7);
  return GameRows(4, rng)[3];
}

static void BenchMc(Timing& t, bool cascade) {
  const Rbj f = MakeRbj(0.05, 0.7, false);
  const McCoef cf{float(f.b0), float(f.b1), float(f.b2), float(f.a1), float(f.a2), 0.8f, cascade};
  std::vector<uint8_t> src(4 * 1024), work(4 * 1024);
  const Row r = NoiseRow();
  for (int k = 0; k < 4; ++k) PutRow(src.data() + 1024 * k, r);
  float st[4][4] = {};
  uint8_t* const rows[4] = {work.data(), work.data() + 1024, work.data() + 2048, work.data() + 3072};
  t.kernel_ns = NsPerSample([&] { std::memcpy(work.data(), src.data(), 4096); McBiquad4(rows, st, cf); g_sink = st[0][0]; }, 1024);
  t.ref_ns = NsPerSample([&] {
    std::memcpy(work.data(), src.data(), 4096);
    for (int k = 0; k < 4; ++k) RefMc(rows[k], st[k], cf);
    g_sink = st[0][0];
  }, 1024);
}
static void BenchMc1(Timing& t) { BenchMc(t, false); }
static void BenchMc2(Timing& t) { BenchMc(t, true); }

static void BenchShapeRow(Timing& t) {
  const std::vector<uint8_t> table = ShaperTable();
  const Shaper p = ShaperParams(table.data())[0];
  std::vector<uint8_t> src(1024), work(1024);
  PutRow(src.data(), NoiseRow());
  t.kernel_ns = NsPerSample([&] { std::memcpy(work.data(), src.data(), 1024); ShapeRow(p, work.data(), true); g_sink = LoadBE(work.data()); }, 256);
  t.ref_ns = NsPerSample([&] {
    std::memcpy(work.data(), src.data(), 1024);
    for (int n = 0; n < 256; ++n) StoreBE(work.data() + 4 * n, RefShape(p, LoadBE(work.data() + 4 * n)));
    g_sink = LoadBE(work.data());
  }, 256);
}

static void BenchResample(Timing& t) {
  std::vector<uint8_t> src(2 * 1024), out(4 * 256);
  for (int k = 0; k < 1024; ++k) {
    const uint16_t be = __builtin_bswap16(uint16_t(int16_t(20000 * std::sin(k * 0.05))));
    std::memcpy(src.data() + 2 * k, &be, 2);
  }
  const uint64_t step = uint64_t(0.7347 * 4294967296.0);
  t.kernel_ns = NsPerSample([&] { Resample(src.data(), 0x1234, step, 0.3f, 0.002f, out.data(), 256); g_sink = LoadBE(out.data()); }, 256);
  t.ref_ns = NsPerSample([&] { RefResample(src.data(), 0x1234, step, 0.3f, 0.002f, out.data(), 256); g_sink = LoadBE(out.data()); }, 256);
}

template <int Depth, bool Fast>
static void BenchVoice(Timing& t) {
  const Rbj lp = MakeRbj(0.08, 0.707, false), hp = MakeRbj(0.01, 0.707, true);
  VfStage stage[4];
  for (int k = 0; k < 4; ++k) {
    const Rbj& f = (Depth == 4 && k >= 2) ? hp : lp;
    stage[k] = VfStage{float(f.b0), float(f.b1), float(f.b2), float(f.a1), float(f.a2)};
  }
  std::vector<uint8_t> src(1024), work(1024);
  PutRow(src.data(), NoiseRow());
  float st[4][2] = {};
  t.kernel_ns = NsPerSample([&] { std::memcpy(work.data(), src.data(), 1024); VoiceFilterRow<Depth, Fast>(work.data(), stage, st); g_sink = st[0][0]; }, 256);
  t.ref_ns = NsPerSample([&] {
    std::memcpy(work.data(), src.data(), 1024);
    for (int n = 0; n < 256; ++n) {
      float x = LoadBE(work.data() + 4 * n);
      for (int k = 0; k < Depth; ++k) x = RefStage(x, stage[k], st[k][0], st[k][1]);
      StoreBE(work.data() + 4 * n, x);
    }
    g_sink = st[0][0];
  }, 256);
}

static void BenchRowSilent(Timing& t) {
  std::vector<uint8_t> row(1024, 0);
  t.kernel_ns = NsPerSample([&] { g_sink = RowSilent(row.data(), 1024); }, 256);
  t.ref_ns = NsPerSample([&] { g_sink = RefRowSilent(row.data(), 1024); }, 256);
}

// ---------------------------------------------------------------------------------------------------------------------
// THE REGISTRY: one line a kernel. bound: the largest d allowed (Contract::kBound); kExact compares bits, kValue
// values (+0 == -0).
struct Kernel {
  const char* name;
  Contract contract;
  double bound;
  void (*run)(Case, std::mt19937&, Diff&);
  void (*bench)(Timing&);  // nullptr: not timed
};
static const Kernel kKernels[] = {
    {"McBiquad4 (1 stage)", Contract::kBound, 1e-5, RunMc1, BenchMc1},
    {"McBiquad4 (2 stages)", Contract::kBound, 1e-5, RunMc2, BenchMc2},
    {"ShapeOne", Contract::kBound, 1e-6, RunShapeOne, nullptr},
    {"ShapeRow (skip_silent)", Contract::kValue, 0.0, RunShapeRow, BenchShapeRow},
    {"Resample", Contract::kBound, 2e-6, RunResample, BenchResample},
    {"Resample vs U22 kernel", Contract::kExact, 0.0, RunResampleU22, nullptr},
    {"VoiceFilterRow<2>", Contract::kExact, 0.0, RunVoice<2, false>, BenchVoice<2, false>},
    {"VoiceFilterRow<4>", Contract::kExact, 0.0, RunVoice<4, false>, BenchVoice<4, false>},
    {"VoiceFilterRow<2,Fast>", Contract::kBound, 2.5e-4, RunVoice<2, true>, BenchVoice<2, true>},
    {"VoiceFilterRow<4,Fast>", Contract::kBound, 2.5e-4, RunVoice<4, true>, BenchVoice<4, true>},
    {"RowSilent", Contract::kExact, 0.0, RunRowSilent, BenchRowSilent},
    {"Flush", Contract::kExact, 0.0, RunFlush, nullptr},
    {"RampPeak", Contract::kBound, 1e-6, RunRampPeak, nullptr},
    {"U64ToDoubleBits", Contract::kExact, 0.0, RunU64, nullptr},
#ifdef T4_HAVE_DIVS
    {"limiter::DivS", Contract::kExact, 0.0, RunDivS, nullptr},
#endif
};

static bool Passes(const Kernel& k, const Diff& d) {
  if (d.canary_bad || d.nonfinite_mismatch) return false;
  switch (k.contract) {
    case Contract::kExact: return d.bit_diff == 0;
    case Contract::kValue: return d.max == 0 && d.hist[5] == d.excused;
    case Contract::kBound: return d.max <= k.bound;
  }
  return false;
}

int main(int argc, char** argv) {
  bool bench = true;
  std::string only;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--quick") g_quick = true;
    else if (a == "--no-bench") bench = false;
    else if (a == "--only" && i + 1 < argc) only = argv[++i];
    else {
      std::printf("usage: diff_bench [--quick] [--no-bench] [--only NAME]\n");
      return 2;
    }
  }
  static const char* const kContract[] = {"exact", "value", "bound"};
  int failed = 0;
  std::printf("%-24s %-6s %-11s %9s %10s %10s  %-44s %6s %6s %9s %s\n", "kernel", "case", "contract", "values",
              "max d", "mean d", "hist: 0 | <1e-7 | <1/4 | <1/2 | <1 step | more", "nonfin", "excus", "ovf max",
              "result");
  for (const Kernel& k : kKernels) {
    if (!only.empty() && only != k.name) continue;
    for (int c = 0; c < kCaseCount; ++c) {
      std::mt19937 rng(2400 + c);
      Diff d;
      k.run(Case(c), rng, d);
      const bool ok = Passes(k, d);
      failed += !ok;
      char contract[32];
      std::snprintf(contract, sizeof contract, k.contract == Contract::kBound ? "%s %.3g" : "%s", kContract[int(k.contract)], k.bound);
      char hist[96];
      std::snprintf(hist, sizeof hist, "%llu|%llu|%llu|%llu|%llu|%llu", (unsigned long long)d.hist[0],
                    (unsigned long long)d.hist[1], (unsigned long long)d.hist[2], (unsigned long long)d.hist[3],
                    (unsigned long long)d.hist[4], (unsigned long long)d.hist[5]);
      std::printf("%-24s %-6s %-11s %9llu %10.3g %10.3g  %-44s %6llu %6llu %9.3g %s%s%s%s\n", k.name, kCaseName[c],
                  contract, (unsigned long long)d.n, d.max, d.n ? d.sum / d.n : 0.0, hist,
                  (unsigned long long)d.nonfinite_out, (unsigned long long)d.excused, d.ovf_max, ok ? "PASS" : "FAIL",
                  d.bit_diff && k.contract == Contract::kExact ? " (bits differ)" : "",
                  d.canary_bad ? " (CANARY OVERWRITTEN)" : "", d.nonfinite_mismatch ? " (non-finite mismatch)" : "");
    }
  }
  if (bench) {
    std::printf("\ntiming: ns a sample, median of %d runs; PC x86 via simde, NOT Switch (a trend between builds only)\n",
                g_quick ? 5 : 21);
    for (const Kernel& k : kKernels) {
      if (!k.bench || (!only.empty() && only != k.name)) continue;
      Timing t;
      k.bench(t);
      std::printf("  %-24s kernel %7.2f ns  reference %7.2f ns  (x%.2f)\n", k.name, t.kernel_ns, t.ref_ns,
                  t.kernel_ns > 0 ? t.ref_ns / t.kernel_ns : 0.0);
    }
  }
  std::printf("\ndiff_bench: %s (%d kernel/case rows failed)\n", failed ? "FAIL" : "PASS", failed);
  return failed ? 1 : 0;
}
