// Theft4-NX (U23): host test of gta4_fpcr_one_mode's switches in ultimate/sdk/include/rex/ppc/context.h and of
// gta4_threads_rules.h's FpcrClass. On x86 the flush mode is MXCSR's FTZ/DAZ: the test reads the host register back.
// g++ -O2 -std=c++20 -I ultimate/sdk/include -I ultimate/app/src tools/ultimate/test_fpcr_one_mode.cpp -o out/u23/host-tests/test_fpcr_one_mode
#include <cstdio>
#include <thread>

#include <rex/ppc/context.h>

#include "cpu/gta4_threads_rules.h"

namespace rex::syscount {  // the SDK's census counters (not under test)
void CensusSite(unsigned int) {}
void Census(unsigned int, unsigned long long) {}
}  // namespace rex::syscount

// as sdk/src/system/xthread.cpp defines them
static thread_local unsigned char rex_fpcr_one_class = 3;
static volatile unsigned char g_rex_fpcr_one_level = 0;
extern "C" void rex_fpcr_set_thread_class(unsigned char c) noexcept { rex_fpcr_one_class = c; }
extern "C" void rex_fpcr_set_level(unsigned char level) noexcept { g_rex_fpcr_one_level = level; }
#if defined(_WIN32)
extern "C" bool rex_fpcr_one_mode_thread(void) noexcept {
  const unsigned c = rex_fpcr_one_class;
  return c != 0 && c <= g_rex_fpcr_one_level;
}
#endif

static int g_failed = 0;
#define CHECK(x)                                                 \
  do {                                                           \
    if (!(x)) {                                                  \
      std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); \
      ++g_failed;                                                \
    }                                                            \
  } while (0)

using rex::ppc::FPSCRRegister;
static bool HostOn(FPSCRRegister& f) { return (f.getcsr() & FPSCRRegister::FlushMask) == FPSCRRegister::FlushMask; }

static void Run(unsigned char cls, unsigned char level, bool expect_one) {
  rex_fpcr_one_class = cls;
  g_rex_fpcr_one_level = level;
  FPSCRRegister f{};
  f.InitHost();
  f.disableFlushModeUnconditional();
  CHECK(!HostOn(f) || expect_one);
  f.enableFlushMode();
  CHECK(HostOn(f) && f.flushModeIsOn());
  f.disableFlushMode();
  CHECK(HostOn(f) == expect_one);         // the one mode keeps it on
  CHECK(f.flushModeIsOn() == expect_one);  // the cached word says what the host has
  CHECK(f.flushModeIsOff());               // a proven-off site sees no mismatch either way
  f.disableFlushModeUnconditional();
  CHECK(HostOn(f) == expect_one);
  f.restoreGuestBits(0);  // a saved word with the flush mode off
  CHECK(HostOn(f) == expect_one);
  // the level lowered while on: the next switch off is written again
  g_rex_fpcr_one_level = 0;
  f.enableFlushMode();
  f.disableFlushMode();
  CHECK(!HostOn(f));
}

int main() {
  using theft4::threads::FpcrClass;
  using theft4::threads::Role;
  CHECK(FpcrClass(Role::kMixer) == 1);
  CHECK(FpcrClass(Role::kRageAudio) == 2 && FpcrClass(Role::kAudioUpdate) == 2 && FpcrClass(Role::kXAudioPeon) == 2);
  CHECK(FpcrClass(Role::kMain) == 3 && FpcrClass(Role::kRender) == 3 && FpcrClass(Role::kGuestMisc) == 3);

  // each case on a thread of its own (the class is per thread)
  struct Case { unsigned char cls, level; bool one; };
  const Case cases[] = {{1, 0, false}, {1, 1, true}, {1, 3, true}, {2, 1, false}, {2, 2, true},
                        {3, 2, false}, {3, 3, true}, {0, 3, false}};
  for (const Case& c : cases) std::thread([&] { Run(c.cls, c.level, c.one); }).join();
  // another thread's class does not leak into this one
  rex_fpcr_one_class = 3;
  std::thread([] { rex_fpcr_one_class = 1; }).join();
  CHECK(rex_fpcr_one_class == 3);

  if (g_failed) {
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
  }
  std::printf("test_fpcr_one_mode: all checks passed\n");
  return 0;
}
