// Theft4-NX (2026-11-19, U20): GTA IV's thread layout, set and changed while the game runs (gta4_threads.cpp).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "gta4_threads_rules.h"

namespace theft4::threads {

// Every registered thread again, with the t4_core_* / t4_prio_* keys as they are now (the debug menu calls it after a
// change). Cheap: a few system calls per thread, never per frame.
void ApplyLayout();

struct ThreadInfo {
  uint32_t handle = 0;
  Role role = Role::kOther;
  std::string label;
  uint32_t entry = 0;      // guest threads: the start address, or the RAGE function
  int32_t game_cpu = -1;   // guest threads: the Xenon hardware thread the game asked for
  int32_t base_prio = -1, base_pref = -1;
  uint64_t base_mask = 0;
  int32_t prio = -1, pref = -1;  // read back from the kernel now
  uint64_t mask = 0;
};
std::vector<ThreadInfo> Snapshot();

// The layout keys and what the kernel holds for each role now ("streamer=core 3 only [mask 0x8 x1]; ..."), for the
// benchmark's log: the options as applied, not only as asked.
std::string LayoutSummary();

}  // namespace theft4::threads
