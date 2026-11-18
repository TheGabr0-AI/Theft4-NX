// Theft4-NX (U19, 2026-11-19; docs/switch-port/20-ultimate-base-migration.md section 2.29): host test of
// ultimate/app/src/renut_engine/gpu/render/clamp7e3_rule.h, the targets the 7e3 clamp (constant 990) is given with
// gta4_renut_clamp_7e3_skip_additive. The PC's D3D12 path never reaches SasrtSpecWordsOf's clamp, so this is its check.
//
//   "D:\Microsoft Visual Studio\VC\Tools\Llvm\x64\bin\clang++.exe" -O2 -std=c++20 -I ultimate/app/src
//       tools/ultimate/test_clamp7e3_rule.cpp -o <out>/test_clamp7e3_rule.exe
//
// Tests: (1) with the key off, or no blend words, ClampTarget is the expression it replaced in draw.cpp, on 4 M random
// RB_COLOR_INFO words and every format/bias; (2) the blend words of the console's variant logs (deko3d_variants.txt):
// 01010101 (ONE/ONE, the lamp's lights) additive; 07060706 (SRC_ALPHA/INV_SRC_ALPHA, glass), 00010001 (opaque),
// 01060106 (SRC_ALPHA/ONE), the subtract/min/max functions and an alpha-only ONE/ONE not; (3) each target reads its own
// blend word. Exit code 0 when every check passed.
#include <cstdint>
#include <cstdio>
#include <random>

#include "renut_engine/gpu/render/clamp7e3_rule.h"

using namespace renut::gpu::clamp7e3;

static int g_failed = 0;
#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::printf("FAILED line %d: %s\n", __LINE__, #cond);               \
      ++g_failed;                                                         \
    }                                                                     \
  } while (0)

// draw.cpp SasrtSpecWordsOf before U19, verbatim.
static bool OldRule(uint32_t w) {
  return (((w >> 16) & 0xFu) == 3u || ((w >> 16) & 0xFu) == 12u) && ((w >> 20) & 0x3Fu) == 0u;
}

int main() {
  // (1) the key off or no blend words: the old rule.
  std::mt19937 rng(19);
  const uint32_t additive[4] = {0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u};
  uint64_t clamped = 0;
  for (int n = 0; n < 4000000; ++n) {
    const uint32_t w = rng();
    for (uint32_t i = 0; i < 4; ++i) {
      CHECK(ClampTarget(w, additive, i, false) == OldRule(w));
      CHECK(ClampTarget(w, nullptr, i, true) == OldRule(w));
      CHECK(ClampTarget(w, nullptr, i, false) == OldRule(w));
    }
  }
  for (uint32_t format = 0; format < 16; ++format)
    for (uint32_t bias = 0; bias < 64; ++bias) {
      const uint32_t w = (format << 16) | (bias << 20) | 0x1234u;
      CHECK(Is7e3Bias0(w) == OldRule(w));
      clamped += Is7e3Bias0(w);
    }
  CHECK(clamped == 2);  // formats 3 and 12 with bias 0
  // (2) the blend words.
  CHECK(ColourAdditive(0x01010101u));
  CHECK(ColourAdditive(0x00000101u));   // colour ONE/ONE/ADD, alpha ZERO/ZERO
  CHECK(ColourAdditive(0x07060101u));   // colour ONE/ONE/ADD, alpha blended
  CHECK(!ColourAdditive(0x07060706u));  // SRC_ALPHA / INV_SRC_ALPHA: glass, particles
  CHECK(!ColourAdditive(0x00010001u));  // ONE / ZERO: opaque
  CHECK(!ColourAdditive(0x01060106u));  // SRC_ALPHA / ONE: kept clamped (not the lamp's lights)
  CHECK(!ColourAdditive(0x01010001u));  // alpha ONE/ONE only
  for (uint32_t fn = 1; fn < 8; ++fn) CHECK(!ColourAdditive(0x0101u | (fn << 5)));  // subtract, min, max...
  // (3) per target, the key on.
  const uint32_t w7e3 = 3u << 16, wbias = (3u << 16) | (63u << 20), wother = 6u << 16;
  const uint32_t blends[4] = {0x01010101u, 0x07060706u, 0x00010001u, 0x01010101u};
  CHECK(!ClampTarget(w7e3, blends, 0, true));
  CHECK(ClampTarget(w7e3, blends, 1, true));
  CHECK(ClampTarget(w7e3, blends, 2, true));
  CHECK(!ClampTarget(w7e3, blends, 3, true));
  CHECK(ClampTarget(w7e3, blends, 0, false));  // the key off: clamped as before
  CHECK(!ClampTarget(wbias, blends, 1, true));  // bias -1 (925 = 63): never clamped
  CHECK(!ClampTarget(wother, blends, 1, true));
  std::printf("test_clamp7e3_rule: %s (%d failed)\n", g_failed ? "FAILED" : "all passed", g_failed);
  return g_failed ? 1 : 0;
}
