// Theft4-NX (U20, 2026-11-19; docs/switch-port/21-u20-cpu-layout.md): host test of
// ultimate/app/src/cpu/gta4_threads_rules.h (the thread roles and the layout's core masks) and
// ultimate/app/src/cpu/bench_stats.h (the benchmark's frame-time statistics).
//
//   "D:\Microsoft Visual Studio\VC\Tools\Llvm\x64\bin\clang++.exe" -O2 -std=c++20 -I ultimate/app/src
//       tools/ultimate/test_gta4_threads_rules.cpp -o <out>/test_gta4_threads_rules.exe
//
// Tests: (1) every RAGE thread function read from the image (sysIpcCreateThread's callers) gets its role, any other
// function and entry the misc role, XAudio's entries and the main thread theirs; (2) host names; (3) every core mode
// against the process masks 0x7 (applet: core 3 never asked) and 0xF, and that no choice ever asks a core outside the
// process; (4) percentiles and the 1 % low on known series. Exit code 0 when every check passed.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "cpu/bench_stats.h"
#include "cpu/gta4_threads_rules.h"

using namespace theft4::threads;
using theft4::bench::ComputeFrameStats;

static int g_fail = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    if (!(c)) {                                                     \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);      \
      ++g_fail;                                                     \
    }                                                               \
  } while (0)

int main() {
  // (1) guest roles
  struct {
    uint32_t func;
    Role role;
  } rage[] = {{0x82193B80, Role::kRender},     {0x828935C0, Role::kRageAudio},  {0x8221D838, Role::kAudioUpdate},
              {0x827DE808, Role::kStreamer},   {0x827DB8B0, Role::kDiskCache},  {0x827EE518, Role::kTaskWorker},
              {0x8272A710, Role::kAnimWorker}, {0x822A0720, Role::kPathServer}, {0x821966D0, Role::kParticles},
              {0x82972EF0, Role::kGuestMisc},  {0x82207EE0, Role::kGuestMisc},  {0x826261C0, Role::kGuestMisc},
              {0x825F5BD8, Role::kGuestMisc},  {0x8298E6B0, Role::kGuestMisc}};
  for (auto& r : rage) CHECK(GuestRole(kRageTrampoline, r.func, "XThreadE8F741E0 (F8000040)") == r.role);
  // A RAGE function seen through another entry is not a RAGE thread.
  CHECK(GuestRole(0x82A074F0, 0x82193B80, "XThread") == Role::kGuestMisc);
  CHECK(GuestRole(kXAudioSupervisor, 0, "XThreadE8ECD9C0") == Role::kMixer);
  CHECK(GuestRole(kXAudioPeon, 0, "XThreadE8ECD9C0") == Role::kXAudioPeon);
  CHECK(GuestRole(0x82A074F0, 0, "Main XThread (F8000048)") == Role::kMain);
  CHECK(GuestRole(kRageTrampoline, 0x82193B80, "Main XThread") == Role::kMain);  // the name wins (never both)
  CHECK(GuestRole(0x829DDC40, 0, nullptr) == Role::kGuestMisc);
  // Labels survive the host's 15-character names.
  for (int r = 0; r < int(Role::kCount); ++r)
    if (const char* l = RoleLabel(Role(r))) CHECK(std::strlen(l) <= 15 && IsGuestName(l));
  CHECK(IsGuestName("G 82972EF0") && IsGuestName("Main XThread (F") && IsGuestName("XThreadE8F741E0"));
  CHECK(std::strlen("G 82972EF0") <= 15);

  // (2) host roles
  CHECK(HostRole("XMA Decoder (F8000034)") == Role::kHostXma);
  CHECK(HostRole("uam compile") == Role::kHostUam);
  CHECK(HostRole("rnbg ring cleaner") == Role::kHostBackground);
  CHECK(HostRole("rnbg spare") == Role::kHostBackground);
  CHECK(HostRole("Log writer") == Role::kHostLog);
  CHECK(HostRole("renut render") == Role::kHostRender);
  CHECK(HostRole("Audio Worker (F") == Role::kOther);
  CHECK(HostRole("T4 bench") == Role::kOther);
  CHECK(HostRole(nullptr) == Role::kOther);
  CHECK(!IsGuestName("XMA Decoder") && !IsGuestName("uam compile") && !IsGuestName("rnbg spare"));

  // (3) core modes
  for (uint32_t process : {0x7u, 0xFu, 0x3u, 0xBu}) {
    for (int mode = -1; mode <= 6; ++mode) {
      const CoreChoice c = CoreModeMask(mode, process);
      if (!c.change) continue;
      CHECK(c.mask != 0 && (c.mask & ~process) == 0);                    // never a core the process lacks
      CHECK(c.preferred == -1 || (c.mask & (1u << c.preferred)) != 0);  // the preferred core is in the mask
    }
  }
  CHECK(!CoreModeMask(0, 0xF).change);
  CHECK(!CoreModeMask(5, 0xF).change);
  {
    auto c = CoreModeMask(1, 0xF);
    CHECK(c.change && c.mask == 0x7 && c.preferred == -1);
  }
  {
    auto c = CoreModeMask(2, 0xF);
    CHECK(c.change && c.mask == 0x8 && c.preferred == 3);
  }
  {
    auto c = CoreModeMask(3, 0xF);
    CHECK(c.change && c.mask == 0xF && c.preferred == 3);
  }
  {
    auto c = CoreModeMask(4, 0xF);
    CHECK(c.change && c.mask == 0xF && c.preferred == -1);
  }
  for (int mode = 2; mode <= 4; ++mode) CHECK(!CoreModeMask(mode, 0x7).change);  // an applet launch: no core 3
  CHECK(CoreModeMask(1, 0x7).change && CoreModeMask(1, 0x7).mask == 0x7);

  // (4) frame statistics
  {
    std::vector<double> ms(100, 33.0);
    ms[99] = 200.0;  // one hitch
    const auto s = ComputeFrameStats(ms);
    CHECK(s.frames == 100);
    CHECK(s.p50_ms == 33.0 && s.p95_ms == 33.0 && s.p99_ms == 33.0 && s.max_ms == 200.0);
    CHECK(s.over_50ms == 1 && s.over_100ms == 1);
    CHECK(std::fabs(s.low1_fps - 5.0) < 1e-9);  // the slowest 1 % = the 200 ms frame
    CHECK(std::fabs(s.mean_ms - (99 * 33.0 + 200.0) / 100.0) < 1e-9);
    CHECK(std::fabs(s.fps - 100.0 / ((99 * 33.0 + 200.0) / 1000.0)) < 1e-9);
  }
  {
    std::vector<double> ms;
    for (int i = 1; i <= 1000; ++i) ms.push_back(double(i));
    const auto s = ComputeFrameStats(ms);
    CHECK(s.p50_ms == 500.0 && s.p95_ms == 950.0 && s.p99_ms == 990.0 && s.max_ms == 1000.0);
    CHECK(std::fabs(s.low1_fps - 1000.0 / 995.5) < 1e-9);  // the mean of 991..1000
  }
  {
    const auto s = ComputeFrameStats({});
    CHECK(s.frames == 0 && s.fps == 0);
    const auto z = ComputeFrameStats({0.0, -1.0, 16.0});  // non-positive times dropped
    CHECK(z.frames == 1 && z.p99_ms == 16.0);
  }
  std::printf("%s (%d failed)\n", g_fail ? "FAILED" : "all checks passed", g_fail);
  return g_fail ? 1 : 0;
}
