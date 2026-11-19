// Theft4-NX (2026-11-19, U20, docs/switch-port/21-u20-cpu-layout.md): the debug menu's options, one table: each a
// key the code really reads, its category, its choices, its default (the NRO's own: the code's or
// gta4_switch_defaults.toml's), whether the running game takes it at once or at the next start, and its value in each
// preset. game_menu.cpp draws it (the Debug tab); t4_bench.cpp writes it into every segment.
#pragma once

#include <string>
#include <vector>

namespace theft4::debug {

enum Preset { kBaseline = 0, kCpu, kCpuAudio, kGpu, kFull, kPresetCount };
const char* PresetName(int preset);

struct Choice {
  const char* label;
  const char* raw;   // as the key takes it (SetFlagByName) and as gta4.toml writes it (strings are quoted there)
};

struct Option {
  const char* key;       // empty: a category's header row
  const char* category;
  const char* label;
  std::vector<Choice> choices;
  int default_choice;
  bool restart;          // read at start: written for the next start
  const char* help;
  const char* preset[kPresetCount];  // the raw value in each preset (nullptr: the default)
};

const std::vector<Option>& Options();

// Every option with the value the running game holds ("t4_core_streamer=2 gta4_hand_biquad=true* ..."; * = read at
// start), for the benchmark's segments.
std::string DescribeOptions();

}  // namespace theft4::debug
