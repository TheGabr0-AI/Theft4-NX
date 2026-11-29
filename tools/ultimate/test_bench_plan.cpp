// Theft4-NX (U21): host test of ultimate/app/src/cpu/bench_plan.h (t4_bench_plan, t4_preset).
// clang++ -O2 -std=c++20 -Wall -I ultimate/app/src tools/ultimate/test_bench_plan.cpp -o out/u21/host-tests/test_bench_plan
#include "cpu/bench_plan.h"

#include <cstdio>
#include <vector>

static int g_failed = 0;
#define CHECK(x)                                                   \
  do {                                                             \
    if (!(x)) {                                                    \
      std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x);   \
      ++g_failed;                                                  \
    }                                                              \
  } while (0)

int main() {
  using namespace theft4::bench;
  CHECK(PresetIndex("Baseline") == 0);
  CHECK(PresetIndex("cpu") == 1);
  CHECK(PresetIndex("CPU+audio") == 2);
  CHECK(PresetIndex("CPUaudio") == 2);
  CHECK(PresetIndex(" cpu_AUDIO ") == 2);
  CHECK(PresetIndex("GPU") == 3);
  CHECK(PresetIndex("Full") == 4);
  CHECK(PresetIndex("AudioNX") == 5);  // U22
  CHECK(PresetIndex("audio-nx") == 5);
  CHECK(PresetIndex("CPUaudio+NX") == 6);
  CHECK(PresetIndex("FPCRaudio") == 7);  // U23
  CHECK(PresetIndex("fpcr-all") == 8);
  CHECK((ParsePlan("CPUaudio,FPCRaudio,FPCRall") == std::vector<int>{2, 7, 8}));
  CHECK(PresetIndex("U22audio") == 9);
  CHECK(PresetIndex("VoiceFast") == 10);  // U24
  CHECK(PresetIndex("profile") == 11);
  CHECK(PresetIndex("Profile2") == -1);
  CHECK(ParsePlan("CPUaudio,Profile,VoiceFast").size() == 3);
  CHECK(PresetIndex("U24base") == 12);  // U25
  CHECK(PresetIndex("U25audio") == 13);
  CHECK(PresetIndex("u25cpu") == 14);
  CHECK(PresetIndex("U25all") == 15);
  CHECK(PresetIndex("U27jobs") == 16);  // U27
  CHECK(PresetIndex("u27anim") == 17);
  CHECK((ParsePlan("U25audio,U27jobs,U25audio,U27jobs,U27anim") == std::vector<int>{13, 16, 13, 16, 17}));
  CHECK(PresetIndex("U28resolve") == 18);
  CHECK((ParsePlan("U25audio,U28resolve,U25audio,U28resolve") == std::vector<int>{13, 18, 13, 18}));
  CHECK(PresetIndex("U33mix3") == 19);  // U33
  CHECK(PresetIndex("u33mix3p") == 20);
  CHECK(PresetIndex("U33mix") == -1);
  CHECK((ParsePlan("U25audio,U33mix3,U33mix3p,U25audio") == std::vector<int>{13, 19, 20, 13}));
  CHECK(PresetIndex("U34mixR") == 21);  // U34
  CHECK(PresetIndex("u34fpcr3") == 22);
  CHECK(PresetIndex("U34cap10") == 23);
  CHECK((ParsePlan("U25audio,U34mixR,U34fpcr3,U25audio") == std::vector<int>{13, 21, 22, 13}));
  CHECK(PresetIndex("U35base") == 24);  // U35
  CHECK(PresetIndex("u35safe") == 25);
  CHECK(PresetIndex("U35aggr") == 26);
  CHECK(PresetIndex("U35 nohand") == 27);
  CHECK((ParsePlan("U35base,U35safe,U35aggr,U35safe,U35nohand") == std::vector<int>{24, 25, 26, 25, 27}));
  CHECK(PresetIndex("U36base") == 28);  // U36
  CHECK(PresetIndex("u36") == 29);
  CHECK(PresetIndex("U36smaa") == 30);
  CHECK((ParsePlan("U36base,U36,U36smaa,U36,U36base") == std::vector<int>{28, 29, 30, 29, 28}));
  CHECK(PresetIndex("U37base") == 31);  // U37
  CHECK(PresetIndex("u37fast") == 32);
  CHECK(PresetIndex("U37risk") == 33);
  CHECK(PresetIndex("U37smaa") == 34);
  CHECK((ParsePlan("U37risk,U37base,U37fast,U37base,U37risk,U37smaa") == std::vector<int>{33, 31, 32, 31, 33, 34}));
  CHECK(PresetIndex("U38base") == 35);  // U38
  CHECK(PresetIndex("u38fast") == 36);
  CHECK(PresetIndex("U38risk") == 37);
  CHECK(PresetIndex("U38 stream") == 38);
  CHECK((ParsePlan("U38risk,U38base,U38fast,U38stream,U38fast,U38base,U38risk") ==
         std::vector<int>{37, 35, 36, 38, 36, 35, 37}));
  CHECK(PresetIndex("U39base") == 39);  // U39
  CHECK(PresetIndex("u39fast") == 40);
  CHECK(PresetIndex("U39aggressive") == 41);
  CHECK(PresetIndex("U39jobs") == 42);
  CHECK(PresetIndex("U39hr") == 43);
  CHECK(PresetIndex("U39prof") == 44);
  CHECK((ParsePlan("U39aggressive,U39base,U39fast,U39jobs,U39hr,U39fast,U39base,U39aggressive") ==
         std::vector<int>{41, 39, 40, 42, 43, 40, 39, 41}));
  CHECK(PresetIndex("U40base") == 45);  // U40
  CHECK(PresetIndex("u40fast") == 46);
  CHECK(PresetIndex("U40aggressive") == 47);
  CHECK(PresetIndex("U40prof") == 48);
  CHECK((ParsePlan("U40aggressive,U40base,U40fast,U40aggressive,U40fast,U40base,U40aggressive,U40prof") ==
         std::vector<int>{47, 45, 46, 47, 46, 45, 47, 48}));
  CHECK(PresetIndex("U41base") == 49);  // U41
  CHECK(PresetIndex("u41fast") == 50);
  CHECK(PresetIndex("U41aggressive") == 51);
  CHECK(PresetIndex("U41prof") == 52);
  CHECK((ParsePlan("U41aggressive,U41base,U41fast,U41aggressive,U41fast,U41base,U41aggressive,U41prof") ==
         std::vector<int>{51, 49, 50, 51, 50, 49, 51, 52}));
  CHECK(PresetIndex("U42base") == 53);  // U42
  CHECK(PresetIndex("u42fast") == 54);
  CHECK(PresetIndex("U42aggressive") == 55);
  CHECK((ParsePlan("U42aggressive,U42base,U42fast,U42aggressive,U42fast,U42base,U42aggressive") ==
         std::vector<int>{55, 53, 54, 55, 54, 53, 55}));
  CHECK((ParsePlan("Baseline,AudioNX,Baseline,AudioNX") == std::vector<int>{0, 5, 0, 5}));
  CHECK(PresetIndex("") == -1);
  CHECK(PresetIndex("CPU2") == -1);

  CHECK((ParsePlan("Baseline,CPU,CPUaudio,Baseline,CPU,CPUaudio") == std::vector<int>{0, 1, 2, 0, 1, 2}));
  CHECK((ParsePlan(" Full , gpu ") == std::vector<int>{4, 3}));
  CHECK((ParsePlan("CPU,,Baseline,") == std::vector<int>{1, 0}));  // empty items skipped
  CHECK(ParsePlan("").empty());
  CHECK(ParsePlan(" , ").empty());
  std::string bad;
  CHECK(ParsePlan("Baseline,Fast,CPU", &bad).empty());  // one unknown name: no plan at all
  CHECK(bad == "Fast");
  bad.clear();
  CHECK(ParsePlan("CPU", &bad).size() == 1 && bad.empty());

  if (g_failed) {
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
  }
  std::printf("test_bench_plan: all checks passed\n");
  return 0;
}
