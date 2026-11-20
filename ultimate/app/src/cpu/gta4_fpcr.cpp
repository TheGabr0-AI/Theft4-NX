// Theft4-NX (U23, 2026-11-20): CG-13's FPCR one mode at run time, by thread class (rex/ppc/context.h).
//
// Why. The generated code switches the host's flush-to-zero mode at every move between VMX code (flush on, as the
// Xenon's vector unit) and scalar FPU code (flush off): an `msr fpcr` of ~40 ns on the A57 each time (the profile
// report's FPCR line). U8's stack samples put 29 % of the XAudio router's samples on those writes; blur-nx's build-time
// form (BLUR_FPCR_ONE_MODE) gave +4.6 % fps; sa2-nx found 20-26 % of its game thread's samples after them. A build-time
// switch needs a second NRO for each A/B; this one is a live key, by class of thread:
//   1  the XAudio mixer (T4 Mixer);  2  the other audio threads too (RAGE audio engine, GTA audio update, XAudio's
//   helpers);  3  every guest thread (and on the PC, where threads are not classified, every thread).
// A thread in the level keeps the flush mode on: its switches off are skipped. NOT exact: scalar values below FLT_MIN /
// DBL_MIN become zero (in audio, below -750 dB; elsewhere the game's physics and maths, hence level 3 is a test).
#include "gta4_fpcr.h"

#include <mutex>

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_INT32(gta4_fpcr_one_mode, 0, "Theft4/CPU",
                     "The flush-to-zero mode kept on (no `msr fpcr` at each VMX/FPU switch) in: 0 no thread, 1 the XAudio "
                     "mixer, 2 every audio thread, 3 every game thread. Live. Not exact for scalar denormals (flushed)")
    .range(0, 3);

// The class and the level live in the SDK (sdk/src/system/xthread.cpp: every thread is class 3 until classified).
extern "C" void rex_fpcr_set_thread_class(unsigned char c) noexcept;
extern "C" void rex_fpcr_set_level(unsigned char level) noexcept;

namespace theft4::fpcr {
namespace {
void Refresh() {
  const int32_t key = REXCVAR_GET(gta4_fpcr_one_mode);
  const unsigned char level = static_cast<unsigned char>(key < 0 ? 0 : key > 3 ? 3 : key);
  rex_fpcr_set_level(level);
  REXLOG_INFO("[fpcr] gta4_fpcr_one_mode {}: the flush mode stays on in {}", int(level),
              level == 0   ? "no thread (every switch written, exact)"
              : level == 1 ? "the XAudio mixer"
              : level == 2 ? "the audio threads"
                           : "every game thread");
}
}  // namespace

void Init() {
  static std::once_flag once;
  std::call_once(once, [] {
    Refresh();
    rex::cvar::RegisterChangeCallback("gta4_fpcr_one_mode", [](std::string_view, std::string_view) { Refresh(); });
  });
}

void SetThreadClass(unsigned char c) { rex_fpcr_set_thread_class(c); }

}  // namespace theft4::fpcr
