// Theft4-NX (2026-11-19, U21): the benchmark plan's names (t4_bench_plan, t4_preset), pure: tools/ultimate's
// test_bench_plan.cpp tests it on the host.
#pragma once

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace theft4::bench {

// A preset's index (gta4_debug_options.h's order: Baseline 0, CPU 1, CPU+audio 2, GPU 3, Full 4) by name; case,
// spaces and signs are ignored ("CPUaudio", "cpu+audio", "CPU_AUDIO" are the same). -1: not a preset.
inline int PresetIndex(std::string_view name) {
  std::string k;
  for (char c : name)
    if (std::isalnum(static_cast<unsigned char>(c))) k += char(std::tolower(static_cast<unsigned char>(c)));
  // U22: AudioNX 5, CPUaudio+NX 6. U23: FPCRaudio 7, FPCRall 8, U22audio 9. U24: VoiceFast 10, Profile 11.
  // U25: U24base 12, U25audio 13, U25cpu 14, U25all 15. U27: U27jobs 16, U27anim 17. U28: U28resolve 18.
  // U33: U33mix3 19, U33mix3p 20. U34: U34mixR 21, U34fpcr3 22, U34cap10 23.
  // U35: U35base 24, U35safe 25, U35aggr 26, U35nohand 27. U36: U36base 28, U36 29, U36smaa 30.
  // U37: U37base 31, U37fast 32, U37risk 33, U37smaa 34. U38: U38base 35, U38fast 36, U38risk 37, U38stream 38.
  // U39: U39base 39, U39fast 40, U39aggressive 41, U39jobs 42, U39hr 43, U39prof 44.
  // U40: U40base 45 .. U40prof 48. U41: U41base 49, U41fast 50, U41aggressive 51, U41prof 52.
  // U42: U42base 53, U42fast 54, U42aggressive 55. U43: U43base 56, U43 57, U43old 58, U43nohelp 59. U44: U44ref 60, U44 61, U44prof 62.
  static const char* const kKeys[] = {"baseline", "cpu", "cpuaudio", "gpu", "full", "audionx", "cpuaudionx",
                                      "fpcraudio", "fpcrall", "u22audio", "voicefast", "profile",
                                      "u24base", "u25audio", "u25cpu", "u25all", "u27jobs", "u27anim", "u28resolve",
                                      "u33mix3", "u33mix3p", "u34mixr", "u34fpcr3", "u34cap10",
                                      "u35base", "u35safe", "u35aggr", "u35nohand", "u36base", "u36", "u36smaa",
                                      "u37base", "u37fast", "u37risk", "u37smaa",
                                      "u38base", "u38fast", "u38risk", "u38stream",
                                      "u39base", "u39fast", "u39aggressive", "u39jobs", "u39hr", "u39prof",
                                      "u40base", "u40fast", "u40aggressive", "u40prof",
                                      "u41base", "u41fast", "u41aggressive", "u41prof",
                                      "u42base", "u42fast", "u42aggressive", "u43base", "u43", "u43old", "u43nohelp", "u44ref", "u44", "u44prof"};
  for (int i = 0; i < int(sizeof(kKeys) / sizeof(kKeys[0])); ++i)
    if (k == kKeys[i]) return i;
  return -1;
}

// "Baseline,CPU,CPUaudio" -> {0, 1, 2}. Empty items are skipped; one unknown name makes the whole plan empty (no
// half plan runs) and is given back in *bad.
inline std::vector<int> ParsePlan(std::string_view text, std::string* bad = nullptr) {
  std::vector<int> steps;
  size_t start = 0;
  while (start <= text.size()) {
    size_t end = text.find(',', start);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view item = text.substr(start, end - start);
    bool blank = true;
    for (char c : item) blank = blank && std::isspace(static_cast<unsigned char>(c));
    if (!blank) {
      const int p = PresetIndex(item);
      if (p < 0) {
        if (bad) *bad = std::string(item);
        return {};
      }
      steps.push_back(p);
    }
    start = end + 1;
  }
  return steps;
}

}  // namespace theft4::bench
